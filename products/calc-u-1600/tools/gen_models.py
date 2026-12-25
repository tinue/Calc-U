#!/usr/bin/env python3
"""Writes every list of models that cannot read the C++ catalogue, from models.json.

  tools/gen_models.py           rewrite them
  tools/gen_models.py --check   exit 1 if one differs or a model lacks an entry by hand

The ROM files of the SC61860 models are listed by hand in roms/fetch_roms.sh, whose dumps have their own names, and the
names of their listings in sc61860/tools/read_trace.py: either way this checks that none is missing or has another MD5.

models.json is the catalogue's own (tests/models_json_tests.cpp writes and checks it). A file of nothing else is
written whole; in the others only the lines between `generated: models` and `end generated` are.
"""

import importlib.util
import json
import re
import sys
import textwrap
from pathlib import Path

PRODUCT = Path(__file__).resolve().parents[1]
QT = "frontends/qt6/resources"
BY = "tools/gen_models.py from models.json"
MODELS = json.loads((PRODUCT / "models.json").read_text(encoding="utf-8"))["models"]
SC61860 = [m for m in MODELS if m["family"] == "SC61860"]


def unique(items):
    return list(dict.fromkeys(items))


def each(form, models=MODELS):
    return [form.format(**m) for m in models]


def qrc():
    pictures = unique(p for m in MODELS for p in m["pictures"])
    return [f'    <file alias="{p}">faceplates/{p}</file>' for p in pictures]


def web():
    return (f"// Written by {BY}; do not edit.\n"
            "// The art of each model and its width / height, known before the session is\n"
            "// (layout and prerender need it).\n"
            "const FACE_ART = {\n" + "".join(f'  "{m["id"]}": "{m["pictures"][0]}",\n' for m in MODELS) + "};\n"
            "const FACE_ASPECT = {\n" + "".join(each('  "{id}": {width} / {height},\n')) + "};\n")


def cmake():
    lists = "".join(f"set({name}\n" + "".join(f"  {m['extension']}\n" for m in models) + ")\n" for name, models in (
        ("CALCU1600_PC1500_EXTENSIONS", [m for m in MODELS if m not in SC61860]),
        ("CALCU1600_SC61860_EXTENSIONS", SC61860)))
    return (f"# Written by {BY}; do not edit.\n# The preset extensions of each family's models.\n" + lists +
            "set(CALCU1600_EXTENSIONS ${CALCU1600_PC1500_EXTENSIONS} ${CALCU1600_SC61860_EXTENSIONS})\n")


def trace_models():
    return ["MODELS = {"] + each('    {trace}: "{id}",', sorted(SC61860, key=lambda m: m["trace"])) + [
        "}", "# Those without ROM banks: no bank to name.",
        "BANKLESS = {" + ", ".join(str(m["trace"]) for m in SC61860 if not m["banks"]) + "}"]


# ── The help ──

def ordered(models):
    return sorted(models, key=lambda m: m["id"])


def paragraph(items):
    """`items` as a sentence's list, wrapped, between the blank lines the marks need around them."""
    text = ", ".join(items[:-1]) + " and " + items[-1] + "."
    return [""] + textwrap.wrap(text, 80, break_on_hyphens=False) + [""]


def display(m):
    if "characters" not in m:
        return "{} × {} dots".format(*m["dots"])
    columns, lines = m["characters"]
    return f"{columns} characters" if lines == 1 else f"{lines} lines of {columns} characters"


def cards(m):
    if not m["cardSlots"]:
        return "—"
    sizes = [str(s) for s in m["cardSizes"]]
    return f"{('one slot', 'two slots')[m['cardSlots'] - 1]}, {', '.join(sizes[:-1])} or {sizes[-1]} KB"


def help_table():
    rows = ["", "| Model | Memory of its own | RAM cards | Display | ROM versions | Disk drive port | Asks |",
            "|---|---|---|---|---|---|---|"]
    for m in ordered(SC61860):
        rows.append("| " + " | ".join((
            m["id"], f"{m['ownRam'] // 1024} KB" if m["ownRam"] else "none", cards(m), display(m),
            ", ".join(m["romVersions"]) or "one", "yes" if m["diskDrive"] else "—",
            "yes" if m["asksAtColdStart"] else "—")) + " |")
    return rows + [""]


def preset_keys():
    """The settings key of each group's startup preset."""
    rows = [""]
    for group in sorted(unique(m["group"] for m in MODELS)):
        names = [m["id"] for m in ordered(MODELS) if m["group"] == group]
        rows.append(f"- `[preset] {group}`: for the {' and '.join(names)}; empty: none.")
    return rows + [""]


def help_names(old):
    """The manifest's `names:` line with these models, the other names as they are."""
    names = re.search(r"^names: \[(.*)\]$", old, re.M)[1].split(", ")
    models = [m["id"] for m in MODELS]
    first = next(i for i, n in enumerate(names) if n in models)
    others = [n for n in names if not re.fullmatch(r"PC-\d+[A-Z]*", n)]
    return ["names: [" + ", ".join(others[:first] + models + others[first:]) + "]"]


# ── The ROMs ──

def fetched():
    """{file: (MD5, the dump in the repository)} of what fetch_roms.sh fetches from PC-1403-ROM."""
    text = (PRODUCT / "roms/fetch_roms.sh").read_text(encoding="utf-8")
    folders = dict(re.findall(r'^(PC\w+_BASE)="\$PC1403_REPO/(.*)"$', text, re.M))
    lines = re.findall(r'^fetch_if_needed "\$ROMS_DIR/(\S+)" +(\w+) "\$(\w+)/(\S+)"$', text, re.M)
    return {file: (md5, f"{folders[base]}/{dump}") for file, md5, base, dump in lines if base in folders}


def missing():
    """What a model still lacks in the lists kept by hand."""
    found = fetched()
    for m in SC61860:
        for file, md5 in m["roms"].items():
            if file not in found:
                yield f"roms/fetch_roms.sh does not fetch {file} of the {m['id']}"
            elif found[file][0] != md5:
                yield f"roms/fetch_roms.sh has the MD5 {found[file][0]} for {file}, the {m['id']}'s row {md5}"
    spec = importlib.util.spec_from_file_location("read_trace", PRODUCT / "sc61860/tools/read_trace.py")
    trace = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(trace)
    for m in SC61860:
        if m["id"] not in trace.IMAGES:
            yield f"IMAGES in sc61860/tools/read_trace.py lacks the {m['id']}"


def rom_table():
    rows = ["", "| File | Models | Dump |", "|---|---|---|"]
    found = fetched()
    for file in unique(f for m in SC61860 for f in m["roms"]):
        models = ", ".join(m["id"] for m in SC61860 if file in m["roms"])
        rows.append(f"| `{file}` | {models} | `{found[file][1] if file in found else '?'}` |")
    return rows + [""]


WHOLE = {"models.cmake": cmake, "frontends/web/src/models.js": web}
REGIONS = {
    f"{QT}/calc-u-1600.qrc": qrc,
    f"{QT}/linux/calc-u-1600.xml": lambda: each('    <glob pattern="*.{extension}"/>'),
    f"{QT}/macos/Info.plist.in": lambda: each("\t\t\t\t\t<string>{extension}</string>"),
    f"{QT}/windows/calc-u-1600.iss": lambda: [
        f'Root: HKA; Subkey: "Software\\Classes\\.{m["extension"]}"; ValueType: string; '
        'ValueData: "{#AppProgId}"; Flags: uninsdeletevalue' for m in MODELS],
    "sc61860/tools/read_trace.py": trace_models,
    "roms/README.md": rom_table,
    "help/01-introduction.md": lambda: paragraph(each("**{id}**", ordered(SC61860))),
    "help/06-presets.md": lambda: paragraph(each("`.{extension}`", ordered(MODELS))),
    "help/08-settings.md": preset_keys,
    "help/09-models.md": help_table,
    "help/help.yaml": help_names,
}
REGION = re.compile(r"(^[^\n]*generated: models[^\n]*\n)(.*?)(^[^\n]*end generated[^\n]*$)", re.S | re.M)


def region(old, lines, name):
    new, n = REGION.subn(lambda m: m[1] + "\n".join(lines) + "\n" + m[3], old)
    if n != 1:
        sys.exit(f"{name}: {n} places marked `generated: models`, not one")
    return new


def main():
    args = sys.argv[1:]
    if args not in ([], ["--check"]):
        sys.exit(__doc__)
    stale = []
    for name in [*WHOLE, *REGIONS]:
        path = PRODUCT / name
        old = path.read_bytes().decode("utf-8") if path.exists() else ""
        if name in WHOLE:
            new = WHOLE[name]()
        else:
            write = REGIONS[name]
            new = region(old, write(old) if write is help_names else write(), name)
        if new == old:
            continue
        stale.append(name)
        if not args:
            path.write_bytes(new.encode("utf-8"))
            print(f"updated {name}")
    lacking = list(missing())
    for problem in lacking:
        print(problem)
    if args and stale:
        print("not as tools/gen_models.py writes them: " + ", ".join(stale))
    return 1 if lacking or (args and stale) else 0


if __name__ == "__main__":
    sys.exit(main())
