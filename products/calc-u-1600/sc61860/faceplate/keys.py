#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools"]
# ///
"""Write app/Faceplate1403Layout.cpp from faceplates.json and the faceplate generators it names.

faceplates.json has one entry per layout group:
  table      the table's name in the C++ file
  generator  the generator beside this script
  models     {model: the generator's name for it}; a model's art is pc<that name>.webp. The models of a group differ only
             in their print (checked here), so the first one's layout serves them all
  segments   the segments' art
  colours    the LCD's colour names in the chrome: lcd-<this> and lcd-<this>-ink; two tables may share them
  switch     the switch's name in the core, the generator's option that moves it (the position is appended) and its
             positions with their overlays; null: the art shows it there
  keys       the wells whose name is not the core's key id: {the generator's: the core's}

The layouts are the generators' own (svgkit.layout), read without rendering. Numbers are in the art's units, rounded to
1/1000.

Usage: keys.py [--check | --jobs [MODEL...]]   (build.sh runs it)
  --check  exit 1 if the table differs from the generators instead of rewriting it.
  --jobs   print what build.sh renders, a line per model: the generator, its name for the model, the group's first model,
           the switch's option, the overlays as position=file with commas, the segments' art; of the MODELs' groups
           only, if any is named.
"""

import importlib
import json
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parents[3] / "tools" / "faceplate")]
import platekit  # noqa: E402
import svgkit  # noqa: E402

svgkit.font_faces = lambda *args, **kw: ""   # only the layouts are read: no fonts to cut for the SVG

TABLE = HERE.parent / "app" / "Faceplate1403Layout.cpp"
PLATES = json.loads((HERE / "faceplates.json").read_text(encoding="utf-8"))


def num(v):
    return f"{round(float(v), 3):g}"


def rect(name, r):
    return f'{{"{name}", {num(r["x"])}, {num(r["y"])}, {num(r["w"])}, {num(r["h"])}}}'


def cstr(text):
    """A C++ string literal; non-ASCII characters as universal character names."""
    return '"' + "".join(c if ord(c) < 0x80 else f"\\u{ord(c):04x}" for c in text) + '"'


def indicator(name, r):
    return f'{{"{name}", {cstr(r["caption"])}, {num(r["x"])}, {num(r["y"])}, {num(r["w"])}, {num(r["h"])}}}'


def rgba(colour, opacity=1.0):
    c = colour.lstrip("#")
    r, g, b = (int(c[i:i + 2], 16) for i in (0, 2, 4))
    return f"{{0x{r:02x}, 0x{g:02x}, 0x{b:02x}, {round(opacity * 255)}}}"


def layout(plate, model):
    """The layout of one model, as its generator gives it."""
    generator = importlib.import_module(Path(plate["generator"]).stem)
    if hasattr(generator, "draw"):   # a generator on platekit
        return platekit.build(model, generator.draw, platekit.State())[2]
    return generator.build(model=model)[1]


def tables(plate):
    """The tables of one layout group, in a namespace of its name."""
    first, *others = plate["models"].items()
    lay = layout(plate, first[1])
    for other, drawn in others:
        if layout(plate, drawn) != lay:
            sys.exit(f"the {other}'s layout differs from the {first[0]}'s: it needs a table of its own")
    w, h = lay["size"]
    lcd, pal, switch = lay["lcd"], lay["palette"], plate["switch"]
    if list(lay["switches"]) != [switch["name"]]:
        sys.exit(f"{first[0]}: the art has the switches {list(lay['switches'])}, not {switch['name']}")
    frame = lay["switches"][switch["name"]]
    if set(switch["positions"]) != set(frame["positions"]) or switch["positions"][frame["position"]]:
        sys.exit(f"{first[0]}: the switch's positions are not the art's, which shows it at {frame['position']}")
    names = plate.get("keys", {})
    keys = "\n".join(f"    {rect(names.get(n, n), r)}," for n, r in lay["keys"].items())
    indicators = "\n".join(f"    {indicator(n, r)}," for n, r in lay["segments"].items())
    pictures = "\n".join(f'    {{"{p}", {cstr(o) if o else "nullptr"}}},' for p, o in switch["positions"].items())
    # A full dot matrix is one cell to the GUIs.
    cells = ((1, lcd["columns"], lcd["rows"], lcd["columns"], 1, 0) if "columns" in lcd else
             tuple(lcd[k] for k in ("chars", "cell_columns", "cell_rows", "cell_stride", "lines", "line_stride")))
    grid = [lcd[k] for k in ("dots_x0", "dots_y0", "dot_pitch_x", "dot_pitch_y", "dot_w", "dot_h")]
    return f"""namespace {plate["table"]} {{

constexpr KeyRect kKeys[] = {{
{keys}
}};

constexpr SwitchPicture kPositions[] = {{
{pictures}
}};

constexpr FaceplateSwitch kSwitches[] = {{
    {{"{switch["name"]}", {num(frame["x"])}, {num(frame["y"])}, {num(frame["w"])}, {num(frame["h"])}, kPositions, std::size(kPositions)}},
}};

constexpr Indicator kIndicators[] = {{
{indicators}
}};

constexpr FaceplateLayout kLayout{{
    {num(w)},
    {num(h)},
    {rect("lcd", lcd)},
    kKeys,
    std::size(kKeys),
    kSwitches,
    std::size(kSwitches),
}};

constexpr Lcd kLcd{{
    DotGrid{{{", ".join(num(v) for v in (*grid, *cells))}}},
    kIndicators,
    std::size(kIndicators),
    SegmentsArt{{"{plate["segments"]}", {num(lay["segments_art"]["scale"])}}},
    LcdPalette{{{rgba(pal["ink"], pal["dot_opacity"])}}},
}};

}} // namespace {plate["table"]}

"""


def table():
    groups = "".join(tables(p) for p in PLATES)
    plates = "".join(f'    {{{p["table"]}::kLayout, {p["table"]}::kLcd, "lcd-{p["colours"]}", "lcd-{p["colours"]}-ink"}},\n'
                     for p in PLATES)
    models = "".join(f'    {{"{model}", "pc{drawn}.webp", {i}}},\n'
                     for i, p in enumerate(PLATES) for model, drawn in p["models"].items())
    return f"""// Written by faceplate/keys.py from faceplate/faceplates.json and the generators it names; do not edit
// (the CTest CalcU1600Sc61860FaceplateKeys compares it with them).
#include "Faceplate1403Layout.hpp"

#include <iterator>

namespace c1403::faceplate {{

namespace {{

using calcu::shell::FaceplateLayout;
using calcu::shell::FaceplateSwitch;
using calcu::shell::KeyRect;
using calcu::shell::SwitchPicture;

{groups}constexpr Plate kPlates[] = {{
{plates}}};

constexpr ModelPlate kModels[] = {{
{models}}};

}} // namespace

std::span<const Plate> plates() {{ return kPlates; }}
std::span<const ModelPlate> modelPlates() {{ return kModels; }}

}} // namespace c1403::faceplate
"""


def jobs(models):
    known = [m for p in PLATES for m in p["models"]]
    if unknown := [m for m in models if m not in known]:
        sys.exit(f"faceplates.json has no {', '.join(unknown)}; it has {', '.join(known)}")
    for p in PLATES:
        if models and not set(models) & set(p["models"]):
            continue
        first = next(iter(p["models"].values()))
        overlays = ",".join(f"{position}={file}" for position, file in p["switch"]["positions"].items() if file)
        for drawn in p["models"].values():
            print(p["generator"], drawn, first, p["switch"]["option"], overlays, p["segments"])


def main():
    args = sys.argv[1:]
    if args[:1] == ["--jobs"]:
        jobs(args[1:])
        return 0
    if args not in ([], ["--check"]):
        sys.exit(__doc__)
    new = table()
    old = TABLE.read_text(encoding="utf-8") if TABLE.exists() else ""
    if old == new:
        return 0
    if args:
        print(f"{TABLE.relative_to(HERE.parent)} differs from the generators (run faceplate/keys.py)")
        return 1
    TABLE.write_text(new, encoding="utf-8")
    print(f"updated {TABLE.relative_to(HERE.parent)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
