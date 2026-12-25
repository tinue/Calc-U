#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1210, PC-1211 or PC-1212 faceplate.

The first BASIC pocket computers: one line of 24 characters in a sunken brownish band, forty small grey keys on
tinted areas and a block of twenty brown keys. The PC-1210 and the PC-1211 have a yellow filter on the glass, the
PC-1212 a clear one and warmer tints. platekit.py has what the plates share; build_svg_5100.py draws the EL-5100
calculators on this body and takes the case, the band, the glass and the colours from here.

Geometry: canvas units, 4.05 to a pixel of flat 640-pixel scans of the three machines (not in the repository); the
key wells and the character cells lie on exact grids fitted to them. The indicators are those of the instruction
manual's figure (Symbol, page 12), their places measured on the scans, where the unlit ones shine through.

Layers (bottom to top):
  edge, case, body  the case's dark edge with its light foot, the aluminium plate, brushed
  print-areas   the tinted areas under the grey keys; ENTER, the one key that cannot be reserved, stands outside
  lighting      plate shading
  band          the sunken band with its bevels, the rule below it
  print         printed labels and lines
  display       the silver frame, the glass, dots and indicators (off unless lit)
  keys          key wells, caps and cap labels; data-x/y/w/h = the key well

Usage: build_svg_1211.py [--model 1210|1211|1212] [--text LINE] [--cursor 0,COL] [--segments SHFT,DEG,RUN | all]
                         [--segments-art] [--list] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json (platekit.run).
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))
import realname  # noqa: E402
import platekit as kit  # noqa: E402

W, H = 2592, 1052

# ---------------------------------------------------------------- colours
PRINT, SHIFT_INK = "#2b2a28", "#b3703f"
GREY = ("#b2b3af", "#c9cac6", "#84847f", "#262523")      # face, its light edge, skirt, legend
BROWN = ("#483e34", "#61564a", "#30281f", "#efede6")
ORANGE = ("#e09a28", "#efb553", "#a96f16", "#4a2c0c")
RED = ("#a92a24", "#c04840", "#741914", "#f3e9e4")
YELLOW_GLASS = ("#8f9728", "#8a9124", "#7f861f")         # the glass behind the yellow filter
CLEAR_GLASS = ("#8d9b88", "#879581", "#7d8b78")

MODELS = {
    "1211": dict(name="Calc-U-1211", plate="#d0d5d4", area="#b9bbb3", band="#7e7868", rule="#69737b", glass=YELLOW_GLASS),
    "1210": dict(name="Calc-U-1210", plate="#d0d5d4", area="#b9bbb3", band="#7e7868", rule="#69737b", glass=YELLOW_GLASS),
    "1212": dict(name="Calc-U-1212", plate="#d6d7d3", area="#c5c3ba", band="#7a7163", rule="#8b8478", glass=CLEAR_GLASS),
}

# ---------------------------------------------------------------- geometry
PLATE = (18, 38, 2572, 1010)                    # x0, y0, x1, y1
BAND = (53, 69, 2546, 376)
FRAME = (147, 122, 1852, 321)                   # the silver frame around the glass
GLASS = (162, 143, 1845, 314)
KX, KY = [80 + 164.6 * i for i in range(10)], [494 + 110.9 * i for i in range(4)]     # the grey keys
NX, NY = [1737 + 164 * i for i in range(5)], [453.5 + 143.4 * i for i in range(4)]    # the brown ones
SMALL, BIG, ENTER_W = (125.5, 73), (125.5, 87), 288
AREAS = [(61, 446, 1707, 689), (61, 695, 1707, 816), (61, 816, 1382, 907), (61, 907, 1707, 980)]

CELL, DOT_PITCH, DOT = 68.7, (10.1, 11.4), (9.1, 10.3)
DOTS = (190.5, 216)
MARK_Y = (168, 194)
MARKS = {"SHFT": (331, 420), "DEG": (607, 677), "RAD": (738, 808), "GRAD": (864, 956), "DEF": (1152, 1221),
         "RUN": (1277, 1346), "PRO": (1402, 1472), "RESERVE": (1527, 1682)}
DISC = "M50,0A50,50 0 1 1 49.9,0Z"


OPENING_SHADE = """
<linearGradient id="openingShade" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#000" stop-opacity="0.42"/><stop offset="0.09" stop-color="#000" stop-opacity="0"/>
  <stop offset="0.93" stop-color="#000" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity="0.35"/>
</linearGradient>"""


# ---------------------------------------------------------------- the body, also the EL-5100's
def defs(g):
    kit.defs(g, japanese="", extra=kit.gradient("frameGrad", ("#eceded", "#d3d5d5", "#dfe1e1"))
             + kit.gradient("footGrad", ("#f4eff2", "#b3a7b3", "#7d7884"))
             + kit.gradient("bandLight", ("#f3e9e3", "#a78f88"))
             + OPENING_SHADE + kit.gradient("chromeGrad", ("#8b8d8c", "#c3c6c5", "#f2f4f3"))
             + kit.gradient("switchGloss", ("#0a0a0a", "#454545", "#101010")))


def body(m, h=H, areas=(), band=BAND, rule_y=409):
    """The case's edge and foot, the plate with its tinted areas, the sunken band and the rule below it."""
    kit.layer("edge")
    kit.rect((2, 2, W - 2, h - 2), rx=30, fill="#45474a")
    kit.rect((14, PLATE[3] - 30, W - 14, h - 6), rx=20, fill="url(#footGrad)")
    kit.end()
    kit.plate(PLATE, m["plate"], radius=16, areas=[(a, m["area"]) for a in areas], foot=0)
    x0, y0, x1, y1 = band
    a, b, t, u = x0 + 62, x1 - 62, y0 + 15, y1 - 10       # the sunken floor
    kit.layer("band")
    kit.rect((x0 - 3, y0 - 3, x1 + 3, y1 + 9), rx=9, fill="#fbfcfc", fill_opacity="0.75")
    kit.emit('<g filter="url(#brushed)">')
    kit.rect(band, rx=6, fill=m["band"])
    kit.end()
    for d, fill, op in ((f"M{x0},{y0} L{a},{t} V{u} L{x0},{y1} Z", "#000", 0.06),
                        (f"M{x1},{y0} L{b},{t} V{u} L{x1},{y1} Z", "#fff", 0.08),
                        (f"M{x0 + 2},{y0} H{x1 - 2} L{b},{t} H{a} Z", "#1d1711", 0.85),
                        (f"M{x0 + 2},{y1} L{a},{u} H{b} L{x1 - 2},{y1} Z", "url(#bandLight)", 0.95)):
        kit.path(d, fill=fill, fill_opacity=op)
    kit.path(f"M{a},{t} H{b}", "#000", 6, stroke_opacity="0.18")
    if m.get("rule"):
        kit.rect((x0, rule_y, x1, rule_y + 12), fill=m["rule"])
    kit.end()


def frame(box, glass_box):
    """The silver frame with the opening of the glass."""
    x0, y0, x1, y1 = box
    kit.rect((x0 - 5, y0 - 3, x1 + 4, y1 + 7), rx=5, fill="#25221d", fill_opacity="0.7")
    kit.emit('<g filter="url(#brushed)">')
    kit.rect(box, rx=3, fill="url(#frameGrad)")
    kit.end()
    kit.rect(box, rx=3, fill="none", stroke="#ffffff", stroke_opacity="0.6", stroke_width="2")
    g = glass_box
    kit.rect((g[0] - 3, g[1] - 3, g[2] + 3, g[3] + 3), rx=37, fill="#1a1c12")


def glass(box, dots, chars, marks, colours):
    return kit.Glass(box, dots, DOT_PITCH, DOT, chars, cell_pitch=(CELL, 0), marks=marks, colours=colours, radius=34)


def lit_glass(g, state):
    """The glass and the shade of its deep opening, which follows the round corners."""
    kit.glass(g, state, shadow=0)
    kit.rect(g.box, rx=g.radius, fill="url(#openingShade)")


def words_marks(spans, y=MARK_Y):
    return {n: kit.Mark((a, y[0], b, y[1])) for n, (a, b) in spans.items()}


def battery(x, y):
    """The battery indicator, a dot in the glass's corner."""
    return kit.Mark((x - 8, y - 8, x + 8, y + 8), "path", d=DISC)


def digits(cap=40):
    """The wide figures of the brown keys, the 0 as round as an O."""
    return lambda t: kit.text_legend("O" if t == "0" else t, cap, stretch=0.98 if t == "0" else 1.22, stroke=1.6)


def exp_legend(cap=33):
    """Exp: an upright bold E, xp slanted."""
    return kit.words_legend([("E", dict(family="math", weight=700, italic=-0.27, stretch=1.1, gap=0.05)),
                             ("xp", dict(family="math", weight=700))], cap)


# ---------------------------------------------------------------- the PC-1211
def scroll_legend(up):
    """The line keys' sign: an arrow away from a bar."""
    def draw(x, y, ink):
        s = -1 if up else 1
        kit.path(f"M-11,{-17 * s} H11 M0,{-10 * s} V{14 * s} M-9,{4 * s} L0,{15 * s} L9,{4 * s}", ink, 4, at=(x, y))
    return draw


def quote(x, y, size, colour):
    kit.path(f"M{x - 5},{y - size / 2} v{size} M{x + 5},{y - size / 2} v{size}", colour, 3.4)


def printed(m):
    kit.layer("print")
    if not realname.draw("#e6e5e1", "#24211c", rim=("#5d594e", 5), badge="#8d93a5"):
        kit.label(2228, 212, m["name"], 47, "#e6e5e1", family="geo", width=384)
    kit.label(2149, 326, "MEMORY SAFE GUARD / AUTO POWER OFF", 14.5, "#24211c", width=462)
    kit.label(305, 475, "CA/BREAK", 18, PRINT, width=140)
    kit.label(470, 529.5, "POWER", 22, PRINT, width=117)
    kit.path("M204,530 H248 M368,530 H406", PRINT, 3.2)
    kit.label(1539, 953.5, "RESERVABLE KEYS", 21, PRINT, width=300)
    x = [kx + SMALL[0] / 2 for kx in KX]
    y = KY[0] - 19
    kit.label(x[5], y + 1, "π", 25, SHIFT_INK, family="math", width=22)
    for i, sign in ((6, "caret"), (7, "lt"), (8, "gt")):
        kit.sign(sign, x[i], y, 24, SHIFT_INK)
    y = KY[1] - 18.5
    for i, t in enumerate('!"#$%¥?:,;'):
        if t == '"':
            quote(x[i], y, 17, SHIFT_INK)
        else:
            kit.label(x[i], y, t, 20, SHIFT_INK, stroke=0.5)
    for r, t, w in ((2, "DEL", 62), (3, "INS", 55)):
        kit.label(NX[4] + 63, NY[r] - 21, t, 20, SHIFT_INK, width=w)
    kit.end()


def key_list():
    """(name, x, y, w, h, colours, legend)."""
    letter = lambda t: kit.text_legend(t, 28, stretch=1.22, stroke=0.6)  # noqa: E731
    cond = lambda t, cap, w: kit.text_legend(t, cap, family="cond", width=w, stroke=0.8)  # noqa: E731
    top = {0: ("off", kit.text_legend("OFF", 31, width=71, stroke=1.6)),
           1: ("on", kit.text_legend("ON", 31, width=55, stroke=1.6)),
           4: ("down", scroll_legend(False)), 5: ("up", scroll_legend(True)), 6: ("sqrt", kit.sign_legend("sqrt", 27)),
           7: ("lpar", kit.text_legend("(", 28, stroke=1.2)), 8: ("rpar", kit.text_legend(")", 28, stroke=1.2)),
           9: ("shift", cond("SHFT", 31, 76))}
    keys = [(n, KX[i], KY[0], *SMALL, ORANGE if n == "shift" else GREY, g) for i, (n, g) in top.items()]
    keys += [(c.lower(), KX[i], KY[r + 1], *SMALL, GREY, letter(c))
             for r, row in enumerate(("QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM")) for i, c in enumerate(row)]
    keys += [("eq", KX[9], KY[2], *SMALL, GREY, kit.sign_legend("eq", 32)),
             ("spc", KX[7], KY[3], *SMALL, GREY, cond("SPC", 31, 61)),
             ("enter", KX[8], KY[3], ENTER_W, SMALL[1], GREY, cond("ENTER", 31, 102))]
    signs = {"div": kit.sign_legend("slash", 41), "mul": kit.sign_legend("ast", 42), "minus": kit.sign_legend("minus", 45),
             "plus": kit.sign_legend("plus", 45), "dot": kit.sign_legend("dot", 62), "exp": exp_legend(),
             "cl": kit.text_legend("CL", 34, width=57, stroke=1.4), "mode": cond("MODE", 34, 87),
             "left": kit.icon_legend("left", 33), "right": kit.icon_legend("right", 33)}
    figure = digits()
    for r, row in enumerate(("7 8 9 div cl", "4 5 6 mul mode", "1 2 3 minus left", "0 dot exp plus right")):
        for i, n in enumerate(row.split()):
            keys.append((n, NX[i], NY[r], *BIG, RED if n == "cl" else BROWN, figure(n) if n.isdigit() else signs[n]))
    return keys


def draw(model, state):
    m = MODELS[model]
    g = glass(GLASS, DOTS, 24, words_marks(MARKS) | {"BATT": battery(1795, 175)}, m["glass"])
    defs(g)
    body(m, areas=AREAS)
    printed(m)
    kit.layer("display")
    frame(FRAME, GLASS)
    lit_glass(g, state)
    kit.end()
    kit.layer("keys")
    for name, x, y, w, h, colours, legend in key_list():
        kit.key(name, (x, y, w, h), colours, legend)
    kit.end()
    return kit.Plate((W, H), g)


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
