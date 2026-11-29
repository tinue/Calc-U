#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools"]
# ///
"""Write app/Faceplate1403Layout.cpp from the faceplate generator (build_svg.py).

The table is the PC-1403H faceplate's layout as build_svg.build() gives it, without rendering:
the image size, the LCD rectangle, the key wells (svg ids = the core's key ids), the dot grid,
the status segment boxes (the core's indicator names), the power switch and the lit-LCD palette.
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
MODEL = "1403h"


def num(v):
    return f"{round(float(v), 3):g}"


def rect(name, r):
    return f'{{"{name}", {num(r["x"])}, {num(r["y"])}, {num(r["w"])}, {num(r["h"])}}}'


def rgba(colour, opacity=1.0):
    c = colour.lstrip("#")
    r, g, b = (int(c[i:i + 2], 16) for i in (0, 2, 4))
    return f"{{0x{r:02x}, 0x{g:02x}, 0x{b:02x}, {round(opacity * 255)}}}"


def table():
    _, lay = build_svg.build(MODEL)
    w, h = lay["size"]
    lcd, pal = lay["lcd"], lay["palette"]
    keys = "\n".join(f"    {rect(n, r)}," for n, r in lay["keys"].items())
    segs = "\n".join(f"    {rect(n, r)}," for n, r in lay["segments"].items())
    stops = "\n".join(f"    {{{num(o)}, {rgba(c)}}}," for o, c in pal["background"])
    inverted = ", ".join(f'"{n}"' for n in pal["inverted"])
    return f"""// Written by faceplate/keys.py from faceplate/build_svg.py; do not edit
// (the CTest CalcU1403FaceplateKeys compares it with the generator).
#include "Faceplate1403Layout.hpp"

#include <iterator>

namespace c1403::faceplate {{

namespace {{

constexpr Rect kKeys[] = {{
{keys}
}};

constexpr Rect kSegments[] = {{
{segs}
}};

constexpr GradientStop kBackground[] = {{
{stops}
}};

constexpr const char* kInverted[] = {{{inverted}}};

constexpr Layout kLayout{{
    {num(w)},
    {num(h)},
    {rect("lcd", lcd)},
    kKeys,
    std::size(kKeys),
    DotGrid{{{num(lcd["text_x0"])}, {num(lcd["text_y0"])}, {num(lcd["dot_pitch_x"])}, {num(lcd["dot_pitch_y"])}, \
{num(lcd["dot_w"])}, {num(lcd["dot_h"])}, {lcd["chars"]}, {lcd["cell_columns"]}, {lcd["cell_rows"]}, {lcd["cell_stride"]}}},
    kSegments,
    std::size(kSegments),
    {rect("power", lay["power_switch"])},
    LcdPalette{{{rgba(pal["ink"], pal["dot_opacity"])}, {rgba(pal["ghost"], pal["ghost_opacity"])},
               {rgba(pal["ink"], pal["segment_opacity"])}, {rgba(pal["inverted_text"])},
               kBackground, std::size(kBackground), kInverted, std::size(kInverted)}},
}};

}} // namespace

const Layout& pc1403hLayout() {{ return kLayout; }}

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
