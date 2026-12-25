#!/usr/bin/env python3
"""Writes every list of models that cannot read the C++ catalogue, from models.json.

  tools/gen_models.py           rewrite them
  tools/gen_models.py --check   exit 1 if one differs

models.json is the catalogue's own (tests/models_json_tests.cpp writes and checks it). A file of nothing else is
written whole; in the others only the lines between `generated: models` and `end generated` are.
"""

import json
import re
import sys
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
    return ["MODELS = {"] + each('    {trace}: "{id}",', sorted(SC61860, key=lambda m: m["trace"])) + ["}"]


WHOLE = {"models.cmake": cmake, "frontends/web/src/models.js": web}
REGIONS = {
    f"{QT}/calc-u-1600.qrc": qrc,
    f"{QT}/linux/calc-u-1600.xml": lambda: each('    <glob pattern="*.{extension}"/>'),
    f"{QT}/macos/Info.plist.in": lambda: each("\t\t\t\t\t<string>{extension}</string>"),
    f"{QT}/windows/calc-u-1600.iss": lambda: [
        f'Root: HKA; Subkey: "Software\\Classes\\.{m["extension"]}"; ValueType: string; '
        'ValueData: "{#AppProgId}"; Flags: uninsdeletevalue' for m in MODELS],
    "sc61860/tools/read_trace.py": trace_models,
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
        new = WHOLE[name]() if name in WHOLE else region(old, REGIONS[name](), name)
        if new == old:
            continue
        stale.append(name)
        if not args:
            path.write_bytes(new.encode("utf-8"))
            print(f"updated {name}")
    if args and stale:
        print("not as tools/gen_models.py writes them: " + ", ".join(stale))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
