#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools"]
# ///
"""Write app/Faceplate1403Layout.cpp from the faceplate generator (build_svg.py).

One table per layout group, the layout of the group's first model as build_svg.build() gives it,
without rendering; the group's other models differ only in their print, so the one table serves
them all (checked here): the PC-1403H and the PC-1403, the PC-1401 and the PC-1402. A table holds
the image size, the LCD rectangle, the key wells (svg ids = the core's key ids), the dot grid,
the indicator boxes (the core's indicator names) with their captions and font, the POWER switch
(the core's control `power`; the art shows it ON, the group's overlay at OFF, overlay.py) and the
lit-LCD palette.
Numbers are in the art's units, rounded to 1/1000.

Usage: keys.py [--check]   (build.sh runs it)
  --check  exit 1 if the table differs from the generator instead of rewriting it.
"""

import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import build_svg  # noqa: E402

TABLE = HERE.parent / "app" / "Faceplate1403Layout.cpp"
# (table name, model, the models it serves as well, the POWER switch's overlay: build.sh writes it
# next to the faceplates, every model of the group takes it)
GROUPS = (("pc1403", "1403h", ("1403",), "pc1403h-power-off.png"),
          ("pc1401", "1401", ("1402",), "pc1401-power-off.png"))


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


def group(name, model, same, overlay):
    """The tables of one group, in a namespace of its name."""
    _, lay = build_svg.build(model)
    for other in same:
        if build_svg.build(other)[1] != lay:
            sys.exit(f"the PC-{other.upper()}'s layout differs from the PC-{model.upper()}'s: it needs a table of its own")
    w, h = lay["size"]
    lcd, pal, font = lay["lcd"], lay["palette"], lay["segment_font"]
    keys = "\n".join(f"    {rect(n, r)}," for n, r in lay["keys"].items())
    indicators = "\n".join(f"    {indicator(n, r)}," for n, r in lay["segments"].items())
    stops = "\n".join(f"    {{{num(o)}, {rgba(c)}}}," for o, c in pal["background"])
    inverted = ", ".join(f'"{n}"' for n in pal["inverted"])
    fit = {"width": "IndicatorFit::Width", "box": "IndicatorFit::Box"}[font["fit"]]
    power = lay["power_switch"]
    art_on = "true" if power["position"] == "on" else "false"
    return f"""namespace {name} {{

constexpr KeyRect kKeys[] = {{
{keys}
}};

constexpr FaceplateSwitch kSwitches[] = {{
    {{"power", {num(power["x"])}, {num(power["y"])}, {num(power["w"])}, {num(power["h"])}, {art_on}, "{overlay}"}},
}};

constexpr Indicator kIndicators[] = {{
{indicators}
}};

constexpr GradientStop kBackground[] = {{
{stops}
}};

constexpr const char* kInverted[] = {{{inverted}}};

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
    DotGrid{{{num(lcd["text_x0"])}, {num(lcd["text_y0"])}, {num(lcd["dot_pitch_x"])}, {num(lcd["dot_pitch_y"])}, \
{num(lcd["dot_w"])}, {num(lcd["dot_h"])}, {lcd["chars"]}, {lcd["cell_columns"]}, {lcd["cell_rows"]}, {num(lcd["cell_stride"])}}},
    kIndicators,
    std::size(kIndicators),
    IndicatorFont{{{num(font["size"])}, {font["weight"]}, {fit}, {num(font["inset"][0])}, {num(font["inset"][1])}}},
    LcdPalette{{{rgba(pal["ink"], pal["dot_opacity"])}, {rgba(pal["ink"], pal["segment_opacity"])},
               {rgba(pal["inverted_text"])},
               kBackground, std::size(kBackground), kInverted, std::size(kInverted)}},
}};

}} // namespace {name}

"""


def table():
    groups = "".join(group(*g) for g in GROUPS)
    accessors = "".join(f"const FaceplateLayout& {n}Layout() {{ return {n}::kLayout; }}\nconst Lcd& {n}Lcd() {{ return {n}::kLcd; }}\n"
                        for n, *_ in GROUPS)
    return f"""// Written by faceplate/keys.py from faceplate/build_svg.py; do not edit
// (the CTest CalcU1403FaceplateKeys compares it with the generator).
#include "Faceplate1403Layout.hpp"

#include <iterator>

namespace c1403::faceplate {{

namespace {{

using calcu::shell::FaceplateLayout;
using calcu::shell::FaceplateSwitch;
using calcu::shell::KeyRect;

{groups}}} // namespace

{accessors}
}} // namespace c1403::faceplate
"""


def main():
    args = sys.argv[1:]
    if args not in ([], ["--check"]):
        sys.exit(__doc__)
    new = table()
    old = TABLE.read_text() if TABLE.exists() else ""
    if old == new:
        return 0
    if args:
        print(f"{TABLE.relative_to(HERE.parent)} differs from the generator (run faceplate/keys.py)")
        return 1
    TABLE.write_text(new)
    print(f"updated {TABLE.relative_to(HERE.parent)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
