#!/usr/bin/env python3
"""Writes every list of models that cannot read the C++ catalogue, from models.json, and the tables of examples/README.md.

  tools/gen_models.py           rewrite them
  tools/gen_models.py --check   exit 1 if one differs or a model lacks an entry by hand

The ROM files of the SC61860 models are listed by hand in roms/fetch_roms.sh, whose dumps have their own names, and the
names of their listings in sc61860/tools/read_trace.py: either way this checks that none is missing or has another MD5.

models.json is the catalogue's own (tests/models_json_tests.cpp writes and checks it). A file of nothing else is
written whole; in the others only the lines between `generated: models` and `end generated` are.

In examples/README.md a table per folder (`generated: examples <folder>`) comes from the presets' own headers, and a
new folder gets its section. The text around the tables is written by hand; it has to name the BASIC, assembly and
shell files that no preset loads, as those have no header. A folder with a README.md of its own is described there.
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
            "const FACE_ASPECT = {\n" + "".join(each('  "{id}": {width} / {height},\n')) + "};\n"
            "// The models with the function keys F1 to F6.\n"
            "const FUNCTION_KEY_MODELS = [" + ", ".join(f'"{m["id"]}"' for m in MODELS if m not in SC61860) + "];\n")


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


def listed(items):
    return " and ".join(filter(None, (", ".join(items[:-1]), items[-1])))


def paragraph(items):
    """`items` as a sentence's list, wrapped, between the blank lines the marks need around them."""
    text = listed(items) + "."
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


def bank_table():
    """The numbers of each model's ROM banks, a row for all with the same."""
    rows = ["", "| Models | `bank` |", "|---|---|"]
    numbers = {}
    for m in ordered(SC61860):
        first, count = m["firstBank"], m["banks"]
        text = f"`0x{first:02x}` to `0x{first + count - 1:02x}`" if count else "none: no ROM banks"
        numbers.setdefault(text, []).append(m["id"])
    for text in sorted(numbers, key=lambda t: (t.startswith("none"), numbers[t])):
        rows.append(f"| {', '.join(numbers[text])} | {text} |")
    return rows + [""]


def preset_keys():
    """The settings key of each group's startup preset."""
    rows = [""]
    for group in sorted(unique(m["group"] for m in MODELS)):
        names = [m["id"] for m in ordered(MODELS) if m["group"] == group]
        rows.append(f"- `[preset] {group}`: for the {listed(names)}; empty: none.")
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


# ── The examples' README ──

EXAMPLES = PRODUCT / "examples"
GROUPS = {g.lower().replace("-", ""): sorted(m["id"] for m in MODELS if m["group"] == g)
          for g in unique(m["group"] for m in MODELS)}   # {folder: its models}


def header(text, key):
    """The value of a preset's or a module definition's top-level `key:`, "" without it."""
    found = re.search(rf"^{key}: *(.*?) *$", text, re.M)
    return found[1].strip('"') if found else ""


def machine(preset, text, models):
    """The Machine column: the models the preset runs on and what it puts on them."""
    parts = [header(text, "model") or (models[0] if len(models) == 1 else "both" if len(models) == 2 else "all")]
    printer = header(text, "printer")
    if printer == "CE-1600P" and re.search(r"^ *- floppy:", text, re.M):
        printer += "/F"   # the CE-1600F is the drive in the CE-1600P
    parts += [printer, header(text, "interface")]
    for slot in ("slot-1", "slot-2"):
        fitted = re.fullmatch(r"\{ *(name|file): *(.*?) *\}", header(text, slot))
        if fitted and fitted[1] == "file":
            parts.append(header((preset.parent / fitted[2]).read_text(encoding="utf-8"), "module-name"))
        elif fitted:
            parts.append(fitted[2])
    if header(text, "host-drive"):
        parts.append("host drive")
    return " + ".join(p for p in parts if p)


def example_presets():
    """{folder: {its folder ("printer"): [(preset, its text)]}}, the startup presets under "startup"."""
    suffixes = {"." + m["extension"] for m in MODELS}
    found = {folder: {} for folder in GROUPS}
    for preset in sorted(EXAMPLES.rglob("*"), key=lambda p: p.as_posix().lower()):
        parts = preset.relative_to(EXAMPLES).parts
        if preset.suffix not in suffixes or len(parts) < 3 or (EXAMPLES / parts[0] / parts[1] / "README.md").exists():
            continue
        if parts[0] not in GROUPS:
            sys.exit(f"examples/{'/'.join(parts)}: {parts[0]}/ is no group of models")
        found[parts[0]].setdefault(parts[1], []).append((preset, preset.read_text(encoding="utf-8")))
    return found


def examples_readme(old):
    found = example_presets()
    title = {folder: f"{folder}/ — {listed(models)}" for folder, models in GROUPS.items()}
    tables = {"": ["", "| Folder | Models | Startup preset |", "|---|---|---|"]}
    for folder, models in GROUPS.items():
        anchor = re.sub(r"[^\w -]", "", title[folder].lower()).replace(" ", "-")
        startup = [header(text, "description") for _, text in found[folder].get("startup", [])]
        tables[""].append(f"| [{folder}/](#{anchor}) | {', '.join(models)} | {'; '.join(startup) or '—'} |")
        for sub, presets in found[folder].items():
            if sub != "startup":
                tables[f"{folder}/{sub}"] = ["", "| File | Machine | What it does |", "|---|---|---|"] + [
                    f"| `{p.relative_to(EXAMPLES / folder / sub).as_posix()}` | {machine(p, text, models)} "
                    f"| {header(text, 'description')} |" for p, text in presets]

    # The sections: of each group of models one, in it one per folder.
    sections = re.split(r"^(?=## )", old, flags=re.M)
    for folder in GROUPS:
        at = next((i for i, s in enumerate(sections) if s.startswith(f"## {folder}/")), len(sections))
        if at == len(sections):
            sections[-1] = sections[-1].rstrip("\n") + "\n\n"
            sections.append("\n")
        body = sections[at].partition("\n")[2]
        for name in tables:
            if name.startswith(folder + "/") and f"generated: examples {name} " not in body:
                body = ((body.rstrip("\n") + "\n" if body.strip() else "") + f"\n### {name.partition('/')[2]}/\n\n"
                        f"<!-- generated: examples {name} (tools/gen_models.py) -->\n<!-- end generated -->\n\n")
        sections[at] = f"## {title[folder]}\n" + ("" if body.startswith("\n") else "\n") + body
    text = "".join(sections).rstrip("\n") + "\n"

    def fill(match):
        if match[2] not in tables:
            sys.exit(f"examples/README.md: no preset in {match[2]}/, remove its section")
        return match[1] + "\n".join(tables[match[2]] + [""]) + "\n" + match[4]
    return re.sub(r"(^<!-- generated: examples ?(\S*) \([^\n]*\n)(.*?)(^<!-- end generated)", fill, text, flags=re.S | re.M)


def undescribed():
    """The files of the examples that no preset loads and examples/README.md does not name."""
    readme = (EXAMPLES / "README.md").read_text(encoding="utf-8")
    loaded = {(preset.parent / file).resolve() for folders in example_presets().values()
              for presets in folders.values() for preset, text in presets
              for file in re.findall(r"^ *file: *(.*?) *$", text, re.M)}
    for path in sorted(EXAMPLES.rglob("*")):
        own = any((up / "README.md").exists() for up in path.parents if EXAMPLES in up.parents)
        if path.suffix in (".bas", ".asm", ".sh") and not own and path.resolve() not in loaded \
                and f"`{path.name}`" not in readme:
            yield f"examples/README.md does not name {path.relative_to(EXAMPLES).as_posix()}, which no preset loads"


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
    "help/07-debugger.md": bank_table,
    "help/08-settings.md": preset_keys,
    "help/09-models.md": help_table,
}
REGION = re.compile(r"(^[^\n]*generated: models[^\n]*\n)(.*?)(^[^\n]*end generated[^\n]*$)", re.S | re.M)


def region(old, lines, name):
    new, n = REGION.subn(lambda m: m[1] + "\n".join(lines) + "\n" + m[3], old)
    if n != 1:
        sys.exit(f"{name}: {n} places marked `generated: models`, not one")
    return new


# What each file becomes, from what it holds now.
WRITERS = {
    "models.cmake": lambda old: cmake(),
    "frontends/web/src/models.js": lambda old: web(),
    **{name: lambda old, name=name, lines=lines: region(old, lines(), name) for name, lines in REGIONS.items()},
    "help/help.yaml": lambda old: region(old, help_names(old), "help/help.yaml"),
    "examples/README.md": examples_readme,
}


def main():
    args = sys.argv[1:]
    if args not in ([], ["--check"]):
        sys.exit(__doc__)
    stale = []
    for name, write in WRITERS.items():
        path = PRODUCT / name
        old = path.read_bytes().decode("utf-8") if path.exists() else ""
        new = write(old)
        if new == old:
            continue
        stale.append(name)
        if not args:
            path.write_bytes(new.encode("utf-8"))
            print(f"updated {name}")
    lacking = [*missing(), *undescribed()]
    for problem in lacking:
        print(problem)
    if args and stale:
        print("not as tools/gen_models.py writes them: " + ", ".join(stale))
    return 1 if lacking or (args and stale) else 0


if __name__ == "__main__":
    sys.exit(main())
