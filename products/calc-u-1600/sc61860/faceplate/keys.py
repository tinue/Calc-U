#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools"]
# ///
"""Write app/Faceplate1403Layout.cpp from the faceplate generators (build_svg.py, build_svg_1450.py, build_svg_1360.py,
build_svg_1261.py).

One table per layout group, the layout of the group's first model as build_svg.build() gives it,
without rendering; the group's other models differ only in their print, so the one table serves
them all (checked here): the PC-1403H and the PC-1403, the PC-1401 and the PC-1402; the PC-1421 has one of its own. The PC-1460 has a table from
build_svg_1450.py's layout (tools/faceplate/platekit.py). The PC-1360, the PC-1350 and
the PC-1350J have a table each from build_svg_1360.build(): both SHIFT wells under `shift`, the LCD
one grid of 150 x 32 dots (one cell); the PC-1350J's glass has the indicator KANA too. The PC-1261 has a table
from build_svg_1261.build(): two lines of cells, and its slide switch (the core's control `slide`; the art shows it at RUN). A table holds
the image size, the LCD rectangle, the key wells (svg ids = the core's key ids), the dot grid,
the indicator boxes (the core's indicator names) with their captions, the segments' art, the POWER switch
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
sys.path[:0] = [str(HERE), str(HERE.parents[3] / "tools" / "faceplate")]
import build_svg  # noqa: E402
import build_svg_1261  # noqa: E402
import build_svg_1360  # noqa: E402
import build_svg_1450  # noqa: E402
import platekit  # noqa: E402
import svgkit  # noqa: E402

svgkit.font_faces = lambda *args, **kw: ""   # only the layouts are read: no fonts to cut for the SVG

TABLE = HERE.parent / "app" / "Faceplate1403Layout.cpp"
# (table name, model, the models it serves as well, the POWER switch's overlay: build.sh writes it
# next to the faceplates, every model of the group takes it)
GROUPS = (("pc1403", "1403h", ("1403",), "pc1403h-power-off.webp"),
          ("pc1401", "1401", ("1402",), "pc1401-power-off.webp"),
          ("pc1421", "1421", (), "pc1421-power-off.webp"))
# (table name, model of build_svg_1360, the POWER switch's overlay)
DOT_GLASSES = (("pc1360", "1360", "pc1360-power-off.webp"),
               ("pc1350", "1350", "pc1350-power-off.webp"),
               ("pc1350j", "1350jp", "pc1350jp-power-off.webp"))

# (table name, the generator on platekit, its model, the POWER switch's overlay, the segments' art)
PLATES = (("pc1460", build_svg_1450, "1460", "pc1460-power-off.webp", "pc1460-segments.webp"),)

# The PC-1261's slide switch, from OFF up: its positions and their overlays (none: the art shows it so)
SLIDE = (("off", "pc1261-off.webp"), ("run", None), ("pro", "pc1261-pro.webp"), ("rsv", "pc1261-rsv.webp"))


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
    return tables(name, lay, list(lay["keys"].items()), overlay)


def dots(lcd, **own):
    """The dot grid of a layout in the names of build_svg's; `own`: the values of its own."""
    pitch, dot = lcd.get("dot_pitch"), lcd.get("dot")
    return {"dot_pitch_x": pitch, "dot_pitch_y": pitch, "dot_w": dot, "dot_h": dot, **lcd,
            "text_x0": lcd["dots_x0"], "text_y0": lcd["dots_y0"], **own}


def dot_glass(name, model, overlay):
    """The tables of a model of build_svg_1360: its layout in the shape of the groups'."""
    _, lay = build_svg_1360.build(model=model)
    lcd = lay["lcd"]
    lay = dict(lay, lcd=dots(lcd, chars=1, cell_columns=lcd["columns"], cell_rows=lcd["rows"], cell_stride=lcd["columns"]))
    keys = [("shift" if n == "shift-panel" else n, r) for n, r in lay["keys"].items()]
    return tables(name, lay, keys, overlay)


def plate(name, generator, model, overlay, art):
    """The tables of a model drawn with platekit: its layout in the shape of the groups'."""
    _, _, lay = platekit.build(model, generator.draw, platekit.State())
    lcd = lay["lcd"]
    lay = dict(lay, power_switch=lay["switches"]["power"], segments_art=dict(lay["segments_art"], file=art),
               lcd=dots(lcd, cell_stride=lcd["cell_x"] / lcd["dot_pitch_x"]))
    return tables(name, lay, list(lay["keys"].items()), overlay)


def slide_plate(name):
    """The tables of the PC-1261: two lines of cells, and the slide switch `slide` with SLIDE's positions."""
    _, lay = build_svg_1261.build()
    lcd = lay["lcd"]
    if dict(SLIDE)[lay["power_switch"]["position"]]:
        sys.exit("the art shows the slide switch in a position that has an overlay")
    lay = dict(lay, lcd=dots(lcd, cell_stride=lcd["cell_x"] / lcd["dot_pitch"], line_stride=lcd["cell_y"] / lcd["dot_pitch"]))
    return tables(name, lay, list(lay["keys"].items()), None)


def tables(name, lay, key_rects, overlay):
    """The tables of one layout, in a namespace of its name; `key_rects` the wells as (name, rect);
    `overlay` the POWER switch's at OFF, None: the slide switch."""
    w, h = lay["size"]
    lcd, pal, art = lay["lcd"], lay["palette"], lay["segments_art"]
    keys = "\n".join(f"    {rect(n, r)}," for n, r in key_rects)
    indicators = "\n".join(f"    {indicator(n, r)}," for n, r in lay["segments"].items())
    power = lay["power_switch"]
    if overlay and power["position"] != "on":
        sys.exit("the art shows the POWER switch OFF")
    switch, positions = ("power", (("on", None), ("off", overlay))) if overlay else ("slide", SLIDE)
    pictures = "\n".join(f'    {{"{p}", {cstr(o) if o else "nullptr"}}},' for p, o in positions)
    return f"""namespace {name} {{

constexpr KeyRect kKeys[] = {{
{keys}
}};

constexpr SwitchPicture kPositions[] = {{
{pictures}
}};

constexpr FaceplateSwitch kSwitches[] = {{
    {{"{switch}", {num(power["x"])}, {num(power["y"])}, {num(power["w"])}, {num(power["h"])}, kPositions, std::size(kPositions)}},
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
    DotGrid{{{num(lcd["text_x0"])}, {num(lcd["text_y0"])}, {num(lcd["dot_pitch_x"])}, {num(lcd["dot_pitch_y"])}, \
{num(lcd["dot_w"])}, {num(lcd["dot_h"])}, {lcd["chars"]}, {lcd["cell_columns"]}, {lcd["cell_rows"]}, {num(lcd["cell_stride"])}, \
{lcd.get("lines", 1)}, {num(lcd.get("line_stride", 0))}}},
    kIndicators,
    std::size(kIndicators),
    SegmentsArt{{"{art["file"]}", {num(art["scale"])}}},
    LcdPalette{{{rgba(pal["ink"], pal["dot_opacity"])}}},
}};

}} // namespace {name}

"""


def table():
    groups = "".join(group(*g) for g in GROUPS) + "".join(plate(*p) for p in PLATES) + "".join(dot_glass(*g) for g in DOT_GLASSES) + slide_plate("pc1261")
    accessors = "".join(f"const FaceplateLayout& {n}Layout() {{ return {n}::kLayout; }}\nconst Lcd& {n}Lcd() {{ return {n}::kLcd; }}\n"
                        for n in [*(g[0] for g in (*GROUPS, *PLATES, *DOT_GLASSES)), "pc1261"])
    return f"""// Written by faceplate/keys.py from faceplate/build_svg.py, build_svg_1450.py, build_svg_1360.py
// and build_svg_1261.py; do not edit
// (the CTest CalcU1600Sc61860FaceplateKeys compares it with the generator).
#include "Faceplate1403Layout.hpp"

#include <iterator>

namespace c1403::faceplate {{

namespace {{

using calcu::shell::FaceplateLayout;
using calcu::shell::FaceplateSwitch;
using calcu::shell::KeyRect;
using calcu::shell::SwitchPicture;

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
