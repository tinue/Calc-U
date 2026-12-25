#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1200, PC-1201, PC-1300 and PC-1300S faceplates.

Two upright bodies with green fluorescent displays. The PC-1200 and PC-1201 are programmable calculators with 14 cells
of seven slanted segments and a point: one cell for the sign and symbols, ten for the mantissa, one for the exponent's
sign, two for the exponent. The PC-1201 is the PC-1200 with a header, captions at its switches and other colours.
The PC-1300 and PC-1300S are calculators with a printer, a magnetic card reader and one line of 16 dot matrix
characters. The PC-1300 is drawn as the PC-1300S without its sound: no chime switch and no note above the right
arrow. Their display is drawn without indicators: none is known.

Geometry: canvas units. The PC-1201's keys lie on grids fitted to a flat scan, the PC-1300S's on grids fitted to
photos of the front; the PC-1200's photo shows the PC-1201's grids (no picture is in the repository).

The seven segment digits are the generator's own (#lcd-digits, a path beside platekit's empty #lcd-on); in the layout
file the glass is 14 cells of 5 x 7 "dots" that fill a digit's box. In --text a point belongs to the cell before it;
the first cell shows - (negative), E (error) or u (the halt symbol). There are no indicators beside the cells. A text
that starts with a minus is given as --text='-1.5'.

Layers (bottom to top):
  case, body, print-areas, lighting    platekit.plate, the bright rim and the plate
  printer       the paper's compartment under its dark cover, tear bar and feed wheel (1300)
  window        the opening with the holder of the magnetic card and the display, the card slot (1300)
  frame         the display's chrome frame and black panel (1200)
  print-text, print-shift    printed labels
  display       the tube and its digits (off unless lit)
  keys          key wells, caps and legends; data-x/y/w/h = the well
  switch-*      the slide switches: mode, angle, chime (1300S)

Usage: build_svg_1200.py [--model 1201|1200|1300s|1300] [--text LINE] [--cursor 0,COL]
                         [--switch mode=run|pro|cap] [--switch angle=deg|rad|grad] [--switch chime=n|on]
                         [--segments-art] [--list] [--keep-svg] [--no-png] -o out.svg
The PC-1300's modes are aut, def, cap and pro. Writes the SVG to -o, the PNG next to it and <name>-layout.json
(platekit.run).
"""
import sys
from dataclasses import replace
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from build_svg_5100 import COMMA, TO, X, YY, ital, parts, power, root, row, text, to  # noqa: E402
from build_svg_g850 import pi  # noqa: E402
from svgkit import emit  # noqa: E402

PRINT = "#1d1a1c"
MODELS = {
    "1201": dict(body="1201", name="Calc-U-1201", header=True, plate="#b9bcb9", red="#7c2c2a", blue="#3a4a9c",
                 caps={"dark": "plum", "light": "rose", "memory": "rose-blue", "orange": "orange"}),
    "1200": dict(body="1201", name="Calc-U-1200", header=False, plate="#bbb7b6", red="#7a2b22", blue="#3560a8",
                 caps={"dark": "slate", "light": "ivory", "memory": "ivory-blue", "orange": "amber"}),
    "1300s": dict(body="1300", name="Calc-U-1300S", sound=True),
    "1300": dict(body="1300", name="Calc-U-1300", sound=False),
}
CAPS = {
    #             face       light edge side       legend
    "plum":      ("#3f3641", "#655a68", "#2a232b", "#f3f0ee"),
    "rose":      ("#d8c8bf", "#f5ebe4", "#a8968d", "#1d1719"),
    "rose-blue": ("#d8c8bf", "#f5ebe4", "#a8968d", "#2f4aa8"),
    "orange":    ("#cc7422", "#e89a4c", "#8d4c12", "#2c1608"),
    "slate":     ("#58595d", "#7f8084", "#3c3c40", "#e6e4d8"),
    "ivory":     ("#e4e0d5", "#fbf9f1", "#a9a497", "#201d1d"),
    "ivory-blue": ("#e4e0d5", "#fbf9f1", "#a9a497", "#2a82cc"),
    "amber":     ("#e39a16", "#f3bb4e", "#9c6608", "#4b2c06"),
    "red":       ("#b0181b", "#d44a47", "#74100f", "#f7ece8"),
    "grey":      ("#5f6057", "#85857b", "#40403a", "#e6e5da"),
    "blue":      ("#22568f", "#4a80b8", "#14365c", "#e8eef3"),
    "cream":     ("#ddd5bd", "#f6f1e0", "#aaa28a", "#2b2622"),
}


def key(ident, box, inset, radius, scheme, legend, shift=(0, 0)):
    """A cap that lies deep in a round black well, lit from the lower left."""
    x, y, w, h = (round(v, 1) for v in box)
    left, top, right, bottom = inset
    face, edge, side, ink = CAPS[scheme]
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    kit.rect((x - 2, y - 2, x + w + 3, y + h + 5), rx=radius + 2, fill="#ffffff", opacity="0.35", filter="url(#soft2)")
    kit.rect((x, y, x + w, y + h), rx=radius, fill="#17110f")
    c = (x + left, y + top, x + w - right, y + h - bottom)
    kit.rect(c, rx=radius * 0.6, fill=side)
    kit.rect((c[0], c[1], c[2] - 2, c[3]), rx=radius * 0.6, fill=edge)
    kit.rect((c[0] + 3, c[1], c[2] - 4, c[3] - 4), rx=radius * 0.5, fill=face)
    kit.rect((c[0] + 3, c[1], c[2] - 4, c[3] - 4), rx=radius * 0.5, fill="url(#capGrad)")
    legend((c[0] + c[2]) / 2 + shift[0], (c[1] + c[3]) / 2 + shift[1], ink)
    emit("</g>")


def drawn(d, width, fill="none"):
    return lambda x, y, ink: kit.path(d, ink, width, fill=ink if fill == "ink" else fill, at=(x, y))


CAP_SHADE = kit.gradient("capGrad", ("#00000030", "#00000000", "#ffffff18"))

# ================================================================ PC-1200, PC-1201
W, H = 1300, 2419
KX, KP, KY, KW, KH = 64, 211.5, (1057, 1218, 1378, 1548, 1711, 1871, 2034, 2198), 152, 87
LX, LY = (144, 354, 567, 780, 993), (1026, 1188, 1349, 1518, 1680, 1841, 2000, 2164)      # the shift labels' middles
TUBE = (177, 669, 1100, 831)
CELL0, CELL_PITCH, DIGIT = 275, 59.4, (33, 75)             # the first digit's middle, cell to cell, a digit's size
DIGIT_Y, SLANT, SEGMENT = 748.5, 0.15, 7.5
GREEN = "#3fe653"
MODE_1201 = kit.Switch("mode", (1198, 1216, 80, 402), ("run", "pro", "cap"))
ANGLE_1201 = kit.Switch("angle", (1198, 1758, 80, 366), ("deg", "rad", "grad"))
LINES = {"cap": 1349, "pro": 1447, "run": 1494, "deg": 1893, "rad": 1939, "grad": 1987}

# The lit segments; the 7 has its upper left one.
SEVEN = {"0": "abcdef", "1": "bc", "2": "abdeg", "3": "abcdg", "4": "bcfg", "5": "acdfg", "6": "acdefg", "7": "abcf",
         "8": "abcdefg", "9": "abcdfg", "-": "g", "E": "adefg", "u": "cde", " ": ""}


def segments(names, cx, point=False):
    """The corners of a digit's lit segments, slanted around its middle."""
    w, h, t = DIGIT[0] / 2, DIGIT[1] / 2, SEGMENT / 2
    a, b, g = w - t, h - t, 1.2

    def flat(y):
        return [(-a + g, y), (-a + g + t, y - t), (a - g - t, y - t), (a - g, y), (a - g - t, y + t), (-a + g + t, y + t)]

    def tall(x, y0, y1):
        return [(x, y0 + g), (x + t, y0 + g + t), (x + t, y1 - g - t), (x, y1 - g), (x - t, y1 - g - t), (x - t, y0 + g + t)]

    shapes = {"a": flat(-b), "g": flat(0), "d": flat(b), "f": tall(-a, -b, 0), "e": tall(-a, 0, b), "b": tall(a, -b, 0),
              "c": tall(a, 0, b)}
    polygons = [shapes[n] for n in names]
    if point:
        polygons.append([(w + 5, b - t), (w + 12, b - t), (w + 12, b + t), (w + 5, b + t)])
    return [[(cx + x - y * SLANT, DIGIT_Y + y) for x, y in p] for p in polygons]


def outline(polygons):
    return "".join("M" + "L".join(f"{x:.1f},{y:.1f}" for x, y in p) + "Z" for p in polygons)


def glass_1201():
    dot = (DIGIT[0] / 5, DIGIT[1] / 7)
    return kit.Glass(TUBE, (CELL0 - DIGIT[0] / 2, DIGIT_Y - DIGIT[1] / 2), dot, dot, 14, cell_pitch=(CELL_PITCH, 0),
                     colours=("#10291e", "#143226", "#1b4535"), ink=GREEN, radius=14)


def seven_segment_line(line):
    """The digits of `line`, a point in the cell of the digit before it."""
    cells = []
    for ch in line:
        if ch == "." and cells and not cells[-1][1]:
            cells[-1][1] = True
        else:
            cells.append([" " if ch == "." else ch, ch == "."])
    d = "".join(outline(segments(SEVEN.get(c, "g"), CELL0 + CELL_PITCH * i, p)) for i, (c, p) in enumerate(cells[:14]))
    kit.path(d, GREEN, 7, fill=GREEN, opacity="0.35", filter="url(#soft2)")
    kit.path(d, fill=GREEN, id="lcd-digits")


def display_1201(m, g, state):
    kit.layer("frame")
    kit.rect((58, 334, 1215, 985), rx=26, fill="#120d10")
    kit.rect((61, 338, 1211, 981), rx=22, fill="url(#chromeGrad)", stroke="#8f8c90", stroke_width="1.5")
    kit.rect((78, 354, 1193, 963), rx=11, fill="#2a262b")
    kit.rect((81, 357, 1190, 960), rx=9, fill="#0a090b")
    kit.rect((117, 607, 1151, 904), rx=8, fill="#060708", stroke="#1d181d", stroke_width="3")
    if not realname.draw(PRINT, panel="#e9e8e3") and not m["header"]:
        kit.label(150, 460, m["name"], 46, "#e9e8e3", "geo", anchor="start", stretch=1.08)
    kit.end()
    kit.layer("display")
    x0, y0, x1, y1 = g.box
    kit.rect((x0 + 2, y0 + 2, x1 - 2, y1 - 2), rx=g.radius, fill="#173c2d")
    kit.glass(g, replace(state, text=[], cursor=None), shadow=0)
    # The tube's grid lies over the glass, under the digits' light.
    kit.rect(g.box, rx=g.radius, fill="url(#tubeGrad)")
    for i in range(14):
        a = CELL0 - CELL_PITCH / 2 + CELL_PITCH * i
        kit.path(f"M{a + 3:.1f},701 h{CELL_PITCH - 6:.1f} M{a + 3:.1f},798 h{CELL_PITCH - 6:.1f}", "#3a6652", 5, opacity="0.7")
        kit.path(f"M{a:.1f},704 V796", "#2d5644", 1.5, opacity="0.6")
        kit.path(outline(segments("abcdefg", CELL0 + CELL_PITCH * i)), fill="#2f7a58", opacity="0.16")
    seven_segment_line(state.text[0] if state.text else "")
    kit.end()


SHIFT_1201 = {
    0: (None, ["HLT"], ["LBL"], ["GTS"], None),
    1: ([TO, "D.MS"], power("sin", ("−1", {})), power("cos", ("−1", {})), power("tan", ("−1", {})), ["DEL"]),
    2: (root(("3", {})), power("10", X), ["log"], [ital("x", bar=True, cap=1.2), "S"], ["C.DATA"]),
    3: ("pi", root(("3", {}))[1:], ["1", "/", X], power(X, ("2", {})), ["CAM"]),
    4: (None, None, None, [ital("n", cap=1.2), "!"], [X, "≠0"]),
    5: (None, None, None, [TO, ital("r", cap=1.2), "θ"], [X, "<0"]),
    6: (None, None, None, [TO, X, YY], [X, "=t"]),
    7: (None, ["abs"], ["frac"], ["int"], [X, "<t"]),
}


def keys_1201(m):
    # The 0 is as round as an O.
    fig = lambda t: text("O" if t == "0" else t, 34, weight=700, stretch=1.05 if t == "0" else 1.35)  # noqa: E731
    word = lambda t, cap=34, **kw: text(t, cap, weight=400, stroke=2.4, **kw)  # noqa: E731
    bold = dict(weight=700)
    slash = "M-30,-13 h22 M-19,-24 v22 M-16,22 L14,-24 M8,17 h27"
    swap = "M0,-24 L-12,-7 H-5 V7 H-12 L0,24 L12,7 H5 V-7 H12 Z"
    rows = [
        [("f", text("F", 34, stretch=1.15, **bold), "orange"), ("fst", word("FST")), ("bst", word("BST")), ("gto", word("GTO")),
         ("ca", word("CA"), "red")],
        [("todeg", to("DEG", 108)), ("sin", word("sin", 36)), ("cos", word("cos", 36)), ("tan", word("tan", 36)),
         ("ins", word("INS"))],
        [("yx", parts(*power(YY, X), cap=38)), ("ex", parts(*power(ital("e", cap=1.25), X), cap=38)), ("ln", word("ln", 36)),
         ("nsum", parts(ital("n", cap=1.2), "Σ", cap=36)), ("cce", word("C·CE", 35, width=106), "light")],
        [("exp", text("EXP", 32, width=84, **bold), "light"), ("lpar", text("(", 36, **bold), "light"),
         ("rpar", text(")", 36, **bold), "light"), ("div", kit.sign_legend("div", 46), "light"),
         ("swap", drawn(swap, 0, "ink"), "light")],
        [(c, fig(c), "light") for c in "789"] + [("mul", kit.sign_legend("times", 46), "light"),
                                                 ("xm", parts(X, TO, "M", cap=32, width=88), "memory")],
        [(c, fig(c), "light") for c in "456"] + [("minus", kit.sign_legend("minus", 46), "light"),
                                                 ("rm", text("RM", 32, **bold), "memory")],
        [(c, fig(c), "light") for c in "123"] + [("plus", kit.sign_legend("plus", 46), "light"),
                                                 ("mplus", text("M+", 32, **bold), "memory")],
        [("0", fig("0"), "light"), ("sign", drawn(slash, 6), "light"), ("dot", kit.sign_legend("dot", 62), "light"),
         ("eq", kit.sign_legend("eq", 46), "light"), ("se", text("S/E", 33, width=82, **bold), "light")],
    ]
    kit.layer("keys")
    for r, line in enumerate(rows):
        for c, (ident, legend, *scheme) in enumerate(line):
            name = scheme[0] if scheme else "dark"
            key(ident, (KX + KP * c, KY[r], KW, KH), (4, 14, 14, 6), 18, m["caps"].get(name, name), legend, (-3, 1))
    kit.end()


def print_1201(m):
    kit.layer("print-text")
    for r, labels in SHIFT_1201.items():
        for c, label in enumerate(labels):
            if label == "pi":
                pi(LX[c], LY[r], m["red"], 0.95)
            elif label:
                row(LX[c], LY[r], label, 33, m["red"], gap=0.45 if "!" in label else 0.1)
    if m["header"]:
        if realname.wanted is None:
            kit.label(1131, 122, m["name"], 44, PRINT, "geo", anchor="end", stretch=1.12)
        for name, y in LINES.items():
            kit.label(1179, y, name.upper(), 25, PRINT, weight=700, anchor="end")
    for x0, x1, t in ((288, 421, "s"), (500, 631, "t")):
        kit.path(f"M{x0},2294 V2318 H{x0 + 45} M{x1 - 38},2318 H{x1} V2294", m["blue"], 3.5)
        kit.label((x0 + x1) / 2 + 2, 2316, t, 34, m["blue"], weight=700)
    # The recess along the right edge, where the switches slide.
    kit.path("M1264,1212 H1212 q-8,0 -8,10 V2118 q0,14 14,14 H1264", "#6c6167", 5)
    kit.rect((1206, 1217, 1252, 2126), rx=8, fill="#d9dcdb")
    kit.rect((1205, 1218, 1217, 2126), rx=4, fill="#82767c")
    kit.rect((1252, 1213, 1280, 2130), fill="#3b3237")
    kit.end()


def black_switch(name, position, above):
    """A flat black slider with fine ribs, its middle line at the position's height, and the slot that shows `above` it."""
    line, x0, x1 = LINES[position], 1202, 1273
    top, bottom = line - 127, line + 119
    kit.layer(f"switch-{name}")
    kit.rect((1231, top - above, 1256, top + 8), fill="#171216")
    kit.rect((x0, top, x1, bottom), rx=4, fill="#1c171c")
    for i in range(1, 25):
        kit.path(f"M{x0 + 2},{top + 10 * i} H{x1 - 2}", "#2c262d", 2)
    kit.path(f"M{x0},{line} H{x1}", "#050406", 5)
    kit.path(f"M{x0},{line + 4} H{x1}", "#4a424b", 2)
    kit.end()


def draw_1201(m, state):
    g = glass_1201()
    kit.defs(g, extra=kit.gradient("chromeGrad", ("#ffffff", "#e8e8ea", "#ffffff")) +
             kit.gradient("tubeGrad", ("#00000077", "#00000044", "#2f8a6422", "#2f8a6433", "#00000055")) + CAP_SHADE)
    kit.plate((4, 4, 1296, 2414), "#2d282e", 34, [], brushed=False, edge="#0d0b0d", foot=0)
    kit.layer("body-plate")
    kit.rect((14, 18, 1285, 2400), rx=24, fill="none", stroke="#a59ea3", stroke_width="8")
    kit.rect((25, 48, 1252, 2378), rx=10, fill=m["plate"])
    kit.rect((25, 48, 1252, 2378), rx=10, fill="url(#aluLight)", stroke="#eceeed", stroke_width="3")
    kit.end()
    print_1201(m)
    display_1201(m, g, state)
    keys_1201(m)
    # The slots' ends stand still, so less of a slot shows the higher its slider is.
    mode, angle = MODE_1201.at(state), ANGLE_1201.at(state)
    black_switch("mode", mode, max(0, LINES[mode] - 127 - 1318))
    black_switch("angle", angle, max(0, LINES[angle] - 127 - 1850))
    return kit.Plate((W, H), g, [MODE_1201, ANGLE_1201])


# ================================================================ PC-1300, PC-1300S
W2, H2 = 1300, 2402
BROWN_PRINT = "#6d5a4d"
LEFT_X, RIGHT_X = (97, 228.5, 359, 489.5, 620.5), (784, 914.5)
SMALL_Y, BIG_Y = tuple(1450.5 + 109.8 * i for i in range(8)), (1791, 1922.5, 2055, 2187)
SMALL, BIG = (103, 58), (101, 79)
CHIME = kit.Switch("chime", (1113, 1480, 64, 101), ("on", "n"), "n")
MODE_1300 = kit.Switch("mode", (1113, 1787, 64, 188), ("cap", "pro", "aut", "def"), "aut")
ANGLE_1300 = kit.Switch("angle", (1113, 2137, 64, 146), ("deg", "rad", "grad"))
SLOTS = ((CHIME, 0.5), (MODE_1300, 0.25), (ANGLE_1300, 0.33))   # and the slider's share of the slot


def note(x, y, ink, size=1.0):
    kit.path("M-2,8 a7,5.5 -20 1 1 -3,-4 V-17 h4 q1,8 8,11 q4,4 0,11 q1,-7 -7,-10 V7 Z", fill=ink, at=(x, y), scale=size)


def case_1300():
    kit.layer("case")
    kit.rect((2, 2, 1298, 2400), rx=46, fill="#3d3937")
    kit.rect((2, 2, 1298, 2400), rx=46, fill="url(#caseGrad)", stroke="#151211", stroke_width="3")
    kit.rect((14, 706, 1286, 2386), rx=26, fill="none", stroke="#5b5452", stroke_width="3", opacity="0.7")
    kit.path("M4,690 H1296", "#0f0c0b", 8)
    kit.path("M6,699 H1294", "#645c5a", 3)
    kit.end()
    kit.layer("body")
    plate = "M36,727 H1172 V1003 H1258 V1492 H1227 V1738 H1258 V2338 q0,14 -14,14 H60 q-14,0 -14,-14 Z"
    kit.path(plate, "#17110f", 12, fill="#17110f")
    emit('<g filter="url(#brushed)">')
    kit.path(plate, fill="#c0c0ba")
    emit("</g>")
    kit.path(plate, "#e9e9e2", 2.5, fill="url(#aluLight)")
    kit.path("M37,1357 H1258", "#4a4644", 5)
    kit.path("M37,1361 H1258", "#f2f2ec", 2)
    kit.end()


def printer():
    """The printer without paper, as the machine lies there: its cover of dark clear plastic, the tear bar, the wheel."""
    kit.layer("printer")
    for box in ((28, 62, 290, 668), (920, 58, 1286, 672)):
        kit.rect((box[0] - 8, box[1] - 8, box[2] + 8, box[3] + 8), rx=16, fill="#524b49")
        kit.rect(box, rx=10, fill="url(#panelGrad)", stroke="#17171a", stroke_width="3")
    kit.rect((306, 46, 918, 402), fill="#352e2c", stroke="#141110", stroke_width="4")
    kit.rect((306, 398, 918, 404), fill="#8a807b")
    kit.rect((419, 40, 881, 300), rx=4, fill="#211a19")
    kit.rect((458, 42, 848, 298), fill="url(#coverGrad)")
    kit.rect((419, 192, 881, 210), fill="#f2ece9", opacity="0.75", filter="url(#soft2)")
    kit.rect((419, 297, 881, 302), fill="#b7aeaa")
    kit.rect((317, 318, 535, 398), rx=4, fill="#2a2321")
    for i in range(7):
        kit.path(f"M322,{328 + 10 * i} H530", "#463c39", 3)
    kit.rect((350, 330, 412, 388), rx=3, fill="#4b413e", stroke="#5f5450", stroke_width="2")
    kit.rect((385, 421, 891, 551), fill="#100d0c")
    kit.rect((396, 440, 460, 551), rx=6, fill="#8d7a48")
    kit.rect((852, 440, 872, 508), rx=6, fill="#8d7a48")
    kit.rect((620, 505, 700, 551), rx=4, fill="#857b60")
    kit.rect((416, 455, 873, 509), rx=3, fill="#4c4735")
    kit.rect((416, 455, 460, 509), rx=3, fill="#a8a28c")
    kit.rect((848, 455, 873, 509), rx=3, fill="#b9b6a6")
    kit.rect((460, 459, 848, 464), fill="#7d7558")
    kit.rect((1018, 170, 1190, 632), rx=8, fill="#151313")
    kit.rect((1034, 192, 1170, 616), rx=6, fill="#4c4a4b")
    kit.rect((1058, 275, 1117, 545), rx=4, fill="#080707")
    kit.rect((1068, 288, 1106, 534), rx=8, fill="#242426")
    for i in range(20):
        kit.rect((1068, 296 + 12 * i, 1106, 301 + 12 * i), rx=1, fill="#3f4042")
    kit.end()


def window():
    """One opening holds the magnetic card, empty here, and the display."""
    kit.layer("window")
    outer = "M101,795 H1106 q14,0 14,14 V1055 H1192 q14,0 14,14 V1304 q0,14 -14,14 H101 q-14,0 -14,-14 V809 q0,-14 14,-14 Z"
    kit.path(outer, "#f0f0ea", 4, fill="#1d1a1a")
    kit.rect((90, 798, 1117, 1011), rx=10, fill="url(#holderGrad)")
    kit.rect((90, 1011, 1119, 1056), fill="#2b2524")
    kit.rect((206, 858, 1096, 978), rx=2, fill="#17181b")
    kit.rect((212, 864, 1090, 974), rx=2, fill="#4d4a47")
    kit.path("M212,938 H1090", "#35332f", 4)
    for i, x in enumerate((211, 311, 410, 508.5, 607, 706)):
        kit.rect((x - 3.5, 799, x + 3.5, 846), fill="#d5d5d0")
        if i < 5:
            kit.label(x + 49, 823, "ABCXY"[i], 27, "#d5d5d0", stroke=1.2)
    # The holder's end with its thumb notch, and the slot where the card goes in to be read.
    kit.rect((1180, 850, 1298, 1000), rx=4, fill="#282423", stroke="#100d0c", stroke_width="4")
    kit.path("M1298,846 a76,76 0 0 0 0,152 Z", "#100d0c", 3, fill="#3f3a38")
    kit.rect((1230, 1495, 1297, 1735), rx=4, fill="#23201f", stroke="#100d0c", stroke_width="4")
    kit.rect((1263, 1500, 1297, 1730), fill="#4a4442")
    kit.end()


def glass_1300():
    """A fluorescent tube of 16 dot matrix characters."""
    return kit.Glass((90, 1058, 1203, 1315), (262.5, 1146), (7.4, 7.8), (6.4, 6.8), 16, cell_pitch=(49.4, 0),
                     colours=("#0a2317", "#0a1a12", "#0a2317"), ink="#48f08c", dot_opacity=1, radius=12)


LEFT_KEYS = [
    [("f", "F", None, "amber"), ("rec", "REC", "D"), ("lod", "LOD", "E"), ("chk", "CHK", "F"), ("trc", "TRC", "G")],
    [("hlt", "HLT", "FED"), ("prt", "PRT", "▼"), ("do", "DO", "I"), ("cnt", "CNT", "J"), ("end", "END", "K")],
    [("a", "A", ";", "blue"), ("b", "B", "?", "blue"), ("c", "C", "→", "blue"), ("x", "X", "←", "blue"),
     ("y", "Y", "!", "blue")],
    [("7", "7", "SIN"), ("8", "8", "COS"), ("9", "9", "TAN"), ("div", "/", "="), ("cl", "CL", "DSP")],
    [("4", "4", "ASN"), ("5", "5", "ACS"), ("6", "6", "ATN"), ("mul", "*", "≠"), ("comma", ",", "␣")],
    [("1", "1", "EXP"), ("2", "2", "LN"), ("3", "3", "LOG"), ("minus", "−", "≧"), ("assign", "⇒", "∗∗")],
    [("0", "0", "DEG"), ("dot", ".", "DMS"), ("exp", "E", "SGN"), ("plus", "+", ">"), ("enter", "S", None)],
]
RIGHT_KEYS = [
    [("lst", "LST", "H"), ("ca", "CA", None, "red")], [("if", "IF", "L"), ("flg", "FLG", "M")],
    [("gts", "GTS", "N"), ("gto", "GTO", "O")], [("lpar", "(", "P"), ("rpar", ")", "Q")],
    [("sqrt", "√", "R"), ("pi", "π", "S")], [("int", "INT", "T"), ("abs", "ABS", "U")],
    [("del", "DEL", "V"), ("ins", "INS", "W")], [("left", "◄", "Z"), ("right", "►", "♪")],
]


def enter_1300(x, y, ink):
    kit.label(x - 19, y - 9, "S", 23, ink, weight=700)
    kit.path("M-20,21 L20,-21", ink, 4, at=(x, y))
    kit.path("M12,3 V20 H30 Z", fill=ink, at=(x, y))


SIGNS = {
    "/": drawn("M-11,18 L11,-18", 6), "*": kit.sign_legend("ast", 42), "−": kit.sign_legend("minus", 44),
    "+": kit.sign_legend("plus", 44), ".": kit.sign_legend("dot", 54), "S": enter_1300,
    ",": lambda x, y, ink: kit.path(COMMA, fill=ink, at=(x, y - 2), scale=1.15),
    "⇒": drawn("M-17,-5 H9 M-17,5 H9 M4,-14 L17,0 L4,14", 4),
    "E": drawn("M-14,-16 H14 M-14,0 H11 M-14,16 H14 M-11,-16 V16 M-3,-16 V16", 4),
    "√": drawn("M-19,1 L-13,-3 L-6,12 L3,-12 H21", 4.5), "π": lambda x, y, ink: pi(x, y, ink, 0.72),
    "◄": drawn("M-15,0 L13,-9 V9 Z", 0, "ink"), "►": drawn("M15,0 L-13,-9 V9 Z", 0, "ink"),
}


def legend_1300(t, big):
    if t in SIGNS:
        return SIGNS[t]
    if big:
        return text(t, 31, width=None if t.isdigit() else 50, weight=700)
    return text(t, 24, weight=700, width={3: 60, 2: 38}.get(len(t)))


SHIFT_SHAPES = {"→": ("M-13,0 H13 M7,-5 L13,0 L7,5", 3), "←": ("M13,0 H-13 M-7,-5 L-13,0 L-7,5", 3),
                "␣": ("M-10,-4 V4 H10 V-4", 3), "≧": ("M-8,-11 L8,-6 L-8,-1 M-8,3.5 H8 M-8,8.5 H8", 2.4),
                "=": ("M-9,-3.5 H9 M-9,3.5 H9", 3), "≠": ("M-9,-3.5 H9 M-9,3.5 H9 M5,-9 L-5,9", 3),
                ">": ("M-8,-7 L8,0 L-8,7", 3)}


def shift_1300(x, y, t):
    c = BROWN_PRINT
    if t in SHIFT_SHAPES:
        kit.path(SHIFT_SHAPES[t][0], c, SHIFT_SHAPES[t][1], at=(x, y))
    elif t == "▼":
        kit.path("M-6,-7 H6 L0,7 Z", fill=c, at=(x, y))
    elif t == "♪":
        note(x, y - 1, c, 0.8)
    elif t == "∗∗":
        kit.sign("ast", x - 11, y, 17, c)
        kit.sign("ast", x + 11, y, 17, c)
    else:
        kit.label(x, y, t, 18, c, stroke=0.9, stretch=1.1)


def keys_1300(sound):
    places = []        # key, its well, is it one of the big ones
    for r, line in enumerate(LEFT_KEYS):
        for c, k in enumerate(line):
            big = r > 2
            places.append((k, (LEFT_X[c] + 3, BIG_Y[r - 3], *BIG) if big else (LEFT_X[c], SMALL_Y[r], *SMALL), big))
    for r, line in enumerate(RIGHT_KEYS):
        places += [(k, (RIGHT_X[c], SMALL_Y[r], *SMALL), False) for c, k in enumerate(line)]
    kit.layer("print-shift")
    for (_, _, shifted, *_), box, big in places:
        if shifted and (sound or shifted != "♪"):
            shift_1300(box[0] + box[2] / 2, box[1] - 14, shifted)
    kit.end()
    kit.layer("keys")
    for (ident, t, _, *scheme), box, big in places:
        key(ident, box, (6, 7, 8, 9) if big else (6, 6, 9, 12), 13, scheme[0] if scheme else "cream" if big else "grey",
            legend_1300(t, big))
    kit.end()


def print_1300(m):
    kit.layer("print-text")
    if not realname.draw(PRINT, panel="#c9c6bd"):
        kit.label(108, 768, m["name"], 31, PRINT, "geo", anchor="start", stretch=1.15)
    captions = [(1815, "CAP"), (1860, "PRO"), (1903, "AUT"), (1947, "DEF"), (2167, "DEG"), (2211, "RAD"), (2255, "GRAD")]
    if m["sound"]:
        captions.append((1553, "N"))
        note(1078, 1510, PRINT)
        kit.path("M1097,1510 h6", PRINT, 7)
    for y, t in captions:
        kit.label(1088, y, t, 18, PRINT, stroke=1, anchor="end", stretch=0.98)
        kit.path(f"M1097,{y} h6", PRINT, 7)
    kit.label(1041, 1648, "MAGNETIC", 18, PRINT, stroke=1, anchor="start", width=122)
    kit.label(1041, 1676, "CARD", 18, PRINT, stroke=1, anchor="start", width=62)
    kit.path("M1177,1650 h12 v-10 l16,18 l-16,18 v-10 h-12 Z", PRINT, 4)
    kit.end()


def draw_1300(m, state):
    g = glass_1300()
    kit.defs(g, extra=kit.gradient("caseGrad", ("#7a706c44", "#00000000", "#00000055")) +
             kit.gradient("panelGrad", ("#2b2f33", "#3a3f45", "#2a2c31", "#3a3e46"), (0, 0, 0.3, 1)) +
             kit.gradient("coverGrad", ("#5d4640", "#6d5148", "#3f302d", "#2c2322")) +
             kit.gradient("holderGrad", ("#2c313a", "#30353e", "#3d434d")) +
             CAP_SHADE)
    case_1300()
    printer()
    window()
    print_1300(m)
    kit.layer("display")
    kit.glass(g, state, shadow=0)
    kit.end()
    keys_1300(m["sound"])
    slots = [s for s in SLOTS if m["sound"] or s[0] is not CHIME]
    for s, share in slots:
        kit.slide_switch(s, s.at(state), slider=share)
    return kit.Plate((W2, H2), g, [s[0] for s in slots])


def draw(model, state):
    m = MODELS[model]
    return (draw_1201 if m["body"] == "1201" else draw_1300)(m, state)


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
