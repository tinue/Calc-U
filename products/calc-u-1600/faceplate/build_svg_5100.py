#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the EL-5100, EL-5100S, EL-5101 or EL-5102 faceplate.

Calculators with formula memories on the PC-1211's body: one line of 24 characters (EL-5100, EL-5100S) or 16 in a
frame with print around the glass (EL-5101, the financial EL-5102), five rows of small grey keys left and right,
the brown block with the statistics' symbols above it, ON and OFF in a frame of their own and the mode switch. All
but the EL-5100S have the yellow filter on the glass. The case, the band, the glass and the colours are
build_svg_1211.py's; platekit.py has what the plates share.

Geometry: canvas units, 4.05 to a pixel of flat 640-pixel scans of the four machines (not in the repository); the
key wells lie on exact grids fitted to them. The print too small for the scans follows a sharp photo of an EL-5100.
The indicators are those of the EL-5100's manual (Symbols and indicator, page 71), their places measured on the
scans; 2nd F and HYP of the EL-5100 and 2nd F and BGN of the EL-5102 are placed by the EL-5101's.

Layers (bottom to top): those of build_svg_1211.py (edge, case, body, print-areas, lighting, band, print, display,
keys) and switch-mode, the slide switch.

Usage: build_svg_5100.py [--model el5100|el5100s|el5101|el5102] [--text LINE] [--cursor 0,COL] [--segments DEG,BATT | all]
                         [--switch mode=aer|comp|stat|bus] [--segments-art] [--list] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json (platekit.run).
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from build_svg_1211 import (BROWN, CLEAR_GLASS, GREY, ORANGE, PRINT, RED, W, YELLOW_GLASS, battery, body,  # noqa: E402
                            defs, digits, exp_legend, frame, glass, lit_glass, words_marks)

H = 1048

# ---------------------------------------------------------------- colours
SHIFT_INK = "#b35c3c"
GREY = (*GREY[:3], "#1f1e1c")
BLUE = (*GREY[:3], "#2474ab")            # the memory keys' legends
WHITE = "#eceae4"

WIDE = dict(chars=24, glass=(754, 141, 2434, 309), dots=(769, 211))
NARROW = dict(chars=16, glass=(888, 146, 2041, 313), dots=(914, 216))
MODELS = {
    "el5100": dict(name="Calc-U-5100", plate="#d0d3d0", band="#88806f", rule="#5c6469", colours=YELLOW_GLASS, **WIDE),
    "el5100s": dict(name="Calc-U-5100S", plate="#d6d8d4", band="#7c7265", rule="#c3c4c2", colours=CLEAR_GLASS, **WIDE),
    "el5101": dict(name="Calc-U-5101", plate="#d0d3d0", band="#8c8473", rule="#747a7b", colours=YELLOW_GLASS, **NARROW),
    "el5102": dict(name="Calc-U-5102", plate="#d2d4cf", band="#5f5343", rule=None, colours=YELLOW_GLASS,
                 **NARROW | dict(glass=(884, 147, 2034, 314))),
}

# ---------------------------------------------------------------- geometry: the keys' frames
BAND = (57, 66, 2533, 375)
FRAME = (740, 122, 2443, 324)
Y = [451.5 + 111.6 * i for i in range(5)]                                 # the grey keys' rows
LX, RX, ON_X = [106.5 + 164.6 * i for i in range(4)], [1704.5 + 164.2 * i for i in range(4)], 2360.5
NX, NY = [794 + 178.8 * i for i in range(5)], [452.5 + 144 * i for i in range(4)]     # the brown keys
SMALL, BIG = (127.5, 75), (127.5, 90)
RIM = 5                                                                   # the chrome rim around a key's well
SWITCH = (2451, 754, 84, 171)

ARROW_L, ARROW_R = "M100,34 H45 V0 L0,50 L45,100 V66 H100 Z", "M0,34 H55 V0 L100,50 L55,100 V66 H0 Z"
POINTER = "M50,0 L100,50 L65,50 V100 H35 V50 H0 Z"


def marks(model):
    if model in ("el5100", "el5100s"):
        y = (162, 188)
        spans = {"2NDF": (1190, 1271), "HYP": (1412, 1478), "DEG": (1563, 1633), "RAD": (1682, 1750),
                 "GRAD": (1799, 1892)}
        arrows, dot = ((909, 959), (2206, 2256)), 2390
    else:
        y = (167, 193)
        spans = {"2NDF": (1147, 1228), "HYP": (1308, 1372), "DEG": (1446, 1515), "RAD": (1563, 1631),
                 "GRAD": (1678, 1776)}
        arrows, dot = ((991, 1041), (1872, 1922)), 1990
    if model == "el5102":     # its pointers stand under the frame's squares
        spans = {"2NDF": spans["2NDF"], "BGN": spans["HYP"]}
    out = words_marks(spans, y)
    out["2NDF"].text = "2nd F"
    for name, (a, b), d in (("LEFT", arrows[0], ARROW_L), ("RIGHT", arrows[1], ARROW_R)):
        out[name] = kit.Mark((a, y[0] + 5, b, y[1] - 5), "path", d=d)
    if model == "el5102":
        for name, x in zip(("ROUNDUP", "ROUNDOFF", "ROUNDDOWN"), SQUARES):
            out[name] = kit.Mark((x - 9, 162, x + 9, 189), "path", d=POINTER)
    return out | {"BATT": battery(dot, 163 if dot > 2000 else 172)}


# ---------------------------------------------------------------- legends of letters, roots, arrows and bars
def ital(t, **kw):
    return (t, dict(family="math", weight=700, **kw))


SQRT, TO, SWAP = "@sqrt", "@to", "@swap"
ICON_W = {SQRT: 1.45, TO: 0.78, SWAP: 1.05}


def drawn(kind, x, y, cap, colour):
    """A sign as wide as ICON_W says, around (x, y)."""
    w = ICON_W[kind] * cap / 2
    if kind == SQRT:
        kit.path(f"M{x - w:.1f},{y + 0.1 * cap:.1f} l{0.18 * cap:.1f},{-0.1 * cap:.1f} l{0.24 * cap:.1f},{0.5 * cap:.1f} "
                 f"L{x - 0.15 * cap:.1f},{y - 0.46 * cap:.1f} H{x + w:.1f}", colour, round(0.15 * cap, 2))
        return
    a, t, h = 0.4 * cap, 0.08 * cap, 0.26 * cap
    tail = x - w + a * 0.9 if kind == SWAP else x - w
    kit.path(f"M{tail:.1f},{y - t:.1f} H{x + w - a:.1f} v{t - h:.1f} L{x + w:.1f},{y:.1f} l{-a:.1f},{h:.1f} v{t - h:.1f} "
             f"H{tail:.1f} Z", fill=colour)
    if kind == SWAP:
        kit.path(f"M{x - w:.1f},{y:.1f} l{a:.1f},{-h:.1f} v{2 * h:.1f} Z", fill=colour)


def row(x, y, parts, cap, colour, width=None, gap=0.1):
    """platekit.words with drawn signs among the parts, and bars over letters (option `bar`)."""
    laid, w = [], 0.0
    for part in parts:
        text, o = (part, {}) if isinstance(part, str) else (part[0], dict(part[1]))
        c, up, bar, g = cap * o.pop("cap", 1), cap * o.pop("up", 0), o.pop("bar", False), o.pop("gap", gap) * cap
        o = {"weight": 700, **o}
        iw = ICON_W[text] * c if text in ICON_W else kit.ink_width(text, c, o.get("family", "sans"), o["weight"],
                                                                   o.get("stretch", 1.0))
        laid.append((w, iw, text, c, up, bar, o))
        w += iw + g
    w -= g
    k = width / w if width else 1
    for dx, iw, text, c, up, bar, o in laid:
        cx, cy = x + k * (dx + iw / 2 - w / 2), y + (cap - c) / 2 - up
        if text in ICON_W:
            drawn(text, cx, cy, c, colour)
        else:
            kit.label(cx, cy, text, c, colour, **o, width=k * iw)
        if bar:
            kit.path(f"M{cx - 0.3 * c:.1f},{y - 0.5 * cap:.1f} h{0.72 * c:.1f}", colour, round(0.1 * cap, 2))


def power(base, up):
    """base with a raised exponent; the letter x is larger, for its body is low."""
    (b, o), (t, p) = ((q, {}) if isinstance(q, str) else q for q in (base, up))
    cap, lift = (0.95, 0.3) if t == "x" else (0.62, 0.38)
    return [(b, dict(o, gap=0.08)), (t, dict(p, cap=cap, up=lift))]


def root(index):
    return [(index[0], dict(index[1], cap=1.0 if index[0] == "x" else 0.65, up=0.15, gap=0.0)), SQRT]


def text(t, cap=31, **kw):
    return kit.text_legend(t, cap, **{"weight": 700, **kw})


def parts(*p, cap=31, width=None):
    return lambda x, y, ink: row(x, y, p, cap, ink, width)


def cond(t, width, cap=33):
    return kit.text_legend(t, cap, family="cond", weight=700, width=width)


def to(t, width):
    """The conversions' keys: an arrow and condensed letters."""
    return parts(TO, (t, dict(family="cond")), cap=32, width=width)


def store(x, y, ink):
    """The key that stores into M: = with half an arrow's head, M."""
    kit.path("M-36,-5 H-9 M-36,6 H-6", ink, 4, at=(x, y))
    kit.path("M-18,-13 L-2,-3 H-18 Z", fill=ink, at=(x, y))
    kit.label(x + 20, y, "M", 31, ink, width=30, weight=700)


def small_triangle(x, y, size, colour):
    kit.path(f"M{x - size:.1f},{y - size * 0.55:.1f} V{y + size * 0.55:.1f} H{x + size:.1f} Z", fill=colour)


X, YY, SX, SY = ital("x", cap=1.25), ital("y", cap=1.15), ("σ", dict(family="math", weight=700, cap=1.2, gap=0.02)), ("Σ", dict(weight=400))
INVERSE = ("−1", dict(weight=700))
LEFT = {     # key: (column, row, legend, shift legend)
    "2ndf": (0, 0, cond("2nd F", 75), None), "drg": (1, 0, text("DRG", width=86), None),
    "hyp": (2, 0, text("HYP", width=82), ("ARC HYP",)), "yx": (3, 0, parts(*power("Y", X)), root(X)),
    "fe": (0, 1, parts("F", SWAP, "E", width=81), None), "deg": (1, 1, to("DEG", 77), (TO, "D.MS")),
    "sin": (2, 1, text("SIN", width=71), power("SIN", INVERSE)), "ex": (3, 1, parts(*power("e", X)), power("10", X)),
    "tab": (0, 2, text("TAB", width=78), None), "pol": (1, 2, to("POL", 74), (TO, "REC")),
    "cos": (2, 2, text("COS", width=84), power("COS", INVERSE)), "ln": (3, 2, text("LN", width=53), ("LOG",)),
    "ncr": (1, 3, parts(("n", dict(weight=400)), "C", ("r", dict(weight=400)), width=69), (ital("n"), "P", ital("r"))),
    "tan": (2, 3, text("TAN", width=80), power("TAN", INVERSE)), "x2": (3, 3, parts(*power(X, "2")), None),
    "pi": (1, 4, kit.text_legend("π", 38, family="math", weight=700, width=38), (ital("n"), "!")),
    "xinv": (2, 4, parts(*power(X, INVERSE)), root(("3", {}))), "sqrt": (3, 4, parts(SQRT, cap=30), None),
}
FINANCIAL = {
    "2ndf": LEFT["2ndf"], "bgn": (0, 1, text("BGN", width=83), None),
    "tab": (0, 2, text("TAB", width=78), "rounding"),
    "p1p2": (1, 0, parts("P", ("1", dict(cap=0.6, up=-0.2)), "/", "P", ("2", dict(cap=0.6, up=-0.2)), cap=26, width=78), ("ACC",)),
    "amrt": (1, 1, cond("AMRT", 78), None), "cfi": (1, 2, parts("CF", ital("i"), width=74), None),
    "irr": (1, 3, text("IRR", width=66), None), "npv": (1, 4, text("NPV", width=86), None),
    "n": (2, 0, text("n", 42, weight=400, stroke=2), ("I", "(360)")), "i": (2, 1, parts(ital("i"), cap=42), (ital("n"), "!")),
    "pv": (2, 2, text("PV", width=52), None), "fv": (2, 3, text("FV", width=52), None),
    "pmt": (2, 4, text("PMT", width=86), None), "pct": (3, 0, text("%", 31), ("II", "(365)")),
    "ex": LEFT["ex"], "ln": LEFT["ln"], "x2": (*LEFT["x2"][:3], power(X, INVERSE)),
    "sqrt": (*LEFT["sqrt"][:3], power("Y", X)),
}
STATISTICS = {   # the symbols above the brown keys
    "7": [ital("y", bar=True, cap=1.15)], "8": ["S", YY], "9": [SX, YY], "4": [ital("x", bar=True, cap=1.25)], "5": ["S", X], "6": [SX, X],
    "1": [SY, X, YY], "2": [SY, YY], "3": [SY, YY, ("2", dict(cap=0.55, up=0.5))], "0": ["n"], "dot": [SY, X],
    "neg": [SY, X, ("2", dict(cap=0.55, up=0.5))], "lpar": ["r"], "mul": ["a"], "plus": ["b"],
}


def brown_keys(financial):
    figure = digits()
    signs = {"lpar": text("(", 34, weight=400, stroke=1.6), "rpar": text(")", 34, weight=400, stroke=1.6),
             "mul": kit.sign_legend("times", 44), "div": kit.sign_legend("div", 45), "plus": kit.sign_legend("plus", 45),
             "minus": kit.sign_legend("minus", 45), "eq": kit.sign_legend("eq", 45), "dot": kit.sign_legend("dot", 62),
             "neg": text("(−)", 33, stretch=1.1), "exp": exp_legend(), "pb": text("PB", 36, width=64)}
    rows = ["7 8 9 lpar rpar", "4 5 6 mul div", "1 2 3 plus minus", f"0 dot neg {'pb' if financial else 'exp'} eq"]
    return [(n, NX[i], NY[r], BIG, BROWN, figure(n) if n.isdigit() else signs[n])
            for r, names in enumerate(rows) for i, n in enumerate(names.split())]


def right_keys(model):
    """The memories A to J, the line's keys, ON and OFF: (name, column, row, colours, legend, shift legend)."""
    keys = [("sto", 0, 0, BLUE, text("STO", width=84), None), ("rcl", 0, 1, BLUE, text("RCL", width=82), None),
            ("rm", 0, 2, BLUE, text("RM", width=64), None), ("tom", 0, 3, BLUE, store, None),
            ("mplus", 0, 4, BLUE, text("M+", width=66), None)]
    keys += [(c.lower(), 1, r, BLUE, text(c, 32), None) for r, c in enumerate("ABCDE")]
    wide = model.startswith("el5100")
    if wide:
        keys += [(c.lower(), 2, r, BLUE, text(c, 32), (f"{r + 1}:",)) for r, c in enumerate("FGHIJ")]
    last = 3 if wide else 2
    fourth = ("help", text("?", 34), None) if model == "el5102" else ("pb", text("PB", width=54), ("f( )=",))
    keys += [("cl", last, 0, RED, text("CL", 32, width=57), ("CA",)),
             ("left", last, 1, GREY, kit.icon_legend("left", 27), ("DEL",)),
             ("right", last, 2, GREY, kit.icon_legend("right", 27), ("INS",)),
             (fourth[0], last, 3, GREY, *fourth[1:]), ("comp", last, 4, GREY, cond("COMP", 78), None)]
    return [(n, RX[c], Y[r], *more) for n, c, r, *more in keys] + \
           [("on", ON_X, Y[0], GREY, text("ON", 33, width=60), None), ("off", ON_X, Y[1], GREY, text("OFF", 33, width=82), None)]


# ---------------------------------------------------------------- print
SQUARES = (1497, 1594, 1687)                    # EL-5102: the rounding's squares in the frame's upper edge
SWITCH_X, SWITCH_Y = 2334, (791, 838, 889)      # the switch's captions
COMMA = "M-4,-6 h8 v7 q0,6 -6,9 l-1,-2 q3,-2 3,-6 h-4 Z"


def shift(x, y, legend, cap=18.5):
    """A shift legend above a key's frame whose top is `y`."""
    row(x, y - 17, legend, cap, SHIFT_INK)


def printed(model, m):
    financial, wide = model == "el5102", model.startswith("el5100")
    kit.layer("print")
    s = model == "el5100s"
    if not realname.draw(WHITE, WHITE if financial else "#1f1c18", rim=("#5d594e", 4), badge=WHITE if financial else "#8d93a5"):
        kit.label(412 if s else 364, 200 if not financial else 215, m["name"], 41, WHITE, family="geo", width=356 if s else 330)
    if financial:
        kit.label(203, 318, "FINANCIAL CALCULATOR", 22, WHITE, anchor="start", width=391)
    elif wide:
        kit.label(412 if s else 364, 293 if s else 312, "Scientific calculator", 27 if s else 22, "#1f1c18", width=418 if s else 309)

    for key, (col, r, _, legend) in (FINANCIAL if financial else LEFT).items():
        x = LX[col] + SMALL[0] / 2
        if legend == "rounding":
            for dx, s in ((-46, -1), (46, 1)):
                kit.path(f"M-2.5,{-8 * s} h5 v{8 * s} h4.5 L0,{9 * s} L-7,0 h4.5 Z", fill=SHIFT_INK, at=(x + dx, Y[r] - 17))
            kit.label(x, Y[r] - 17, "5/4", 15, SHIFT_INK, width=30, weight=700)
        elif legend:
            shift(x, Y[r], legend)
    if financial:
        a, b = LX[2] + SMALL[0] / 2 - 5, LX[3] + SMALL[0] / 2
        kit.path(f"M{a},413 V403 H545 M625,403 H{b} V413", SHIFT_INK, 2.6)
        kit.label(585, 403, "DAYS", 17.5, SHIFT_INK, width=69)
    symbols = STATISTICS | ({"rpar": [ital("x"), "'"], "div": [ital("y"), "'"]} if financial else {})
    for name, x, y, *_ in brown_keys(financial):
        if name in symbols:
            shift(x + BIG[0] / 2, y, symbols[name], 19)
    for _, x, y, *_, legend in right_keys(model):
        if legend:
            shift(x + SMALL[0] / 2, y, legend)

    # The statistics' names of RM, =>M and M+ in their frame
    x0, x1, mid = 1691.5, 1840.5, 1768
    lines = ((Y[2] - 17, 24), (Y[3] - 17, 42), (Y[4] - 17, 38))
    d = f"M{mid - 24},{lines[0][0]} H{x0} V984 H{x1} V{lines[0][0]} H{mid + 24}"
    for y, half in lines[1:]:
        d += f" M{x0},{y} H{mid - half} M{mid + half},{y} H{x1}"
    kit.path(d, PRINT, 2.6)
    kit.label(mid, lines[0][0], "CD", 18, PRINT, weight=700)
    row(mid, lines[1][0], ["(", X, ",", YY, ")"], 19, PRINT, width=70, gap=0.16)
    kit.label(mid, lines[2][0], "Data", 18, PRINT, weight=700, width=62)

    # COMP writes a comma while a formula is entered
    x, y, s = RX[3 if wide else 2], 992 if wide else Y[4] - 17, 1 if wide else -1
    kit.path(f"M{x + 2},{y - 8 * s} V{y} H{x + 50} M{x + 78},{y} H{x + 126} V{y - 8 * s}", PRINT, 2.6)
    kit.path(COMMA, fill=PRINT, at=(x + 64, y))
    if wide:
        small_triangle(x + 64, Y[4] - 17, 13, SHIFT_INK)

    # ON and OFF stand in a raised frame
    kit.rect((2342, 435, 2510, 664), rx=12, fill="#000", fill_opacity="0.3", filter="url(#soft)")
    kit.rect((2341, 432, 2507, 660), rx=12, fill=m["plate"], stroke="#f7f8f7", stroke_width="5")
    kit.rect((2338, 429, 2510, 663), rx=14, fill="none", stroke="#85887f", stroke_width="1.6", stroke_opacity="0.7")

    names = ("AER", "COMP", "BUS" if financial else "STAT")
    if financial:
        for n, y in zip(names, SWITCH_Y):
            kit.label(2409, y - 2, n, 19, PRINT, weight=700, anchor="end")
            kit.rect((2415, y - 9, 2429, y + 5), fill=PRINT)
    else:
        a, b, c = SWITCH_Y
        kit.path(f"M{SWITCH_X + 15},{a} H{SWITCH_X} V{c} H{SWITCH_X + 15} M{SWITCH_X},{b} H{SWITCH_X + 15}", PRINT, 3)
        kit.label(2388, a, "AER", 19, PRINT, weight=700, width=59)
        kit.label(2394, b, "COMP", 19, PRINT, weight=700, width=73)
        kit.rect((2349, c - 15, 2427, c + 15), fill="none", stroke=PRINT, stroke_width="2.8")
        kit.label(2388, c, "STAT", 18, PRINT, weight=700, width=64)
    kit.end()


def frame_print(model):
    """The print on the wide frame around the short glass."""
    if model == "el5101":
        kit.label(2257, 228, "Scientific calculator", 22, "#35332f", width=308)
    elif model == "el5102":
        for x in SQUARES:
            kit.rect((x - 16, 130, x + 16, 146), fill="#1e1d1b")
        kit.path(f"M{SQUARES[0] - 16},131.5 H2129", "#1e1d1b", 3)
        kit.label(2129, 149, "ROUND", 16, "#35332f", anchor="end", width=80)
        kit.label(2236, 280, "MEMORY SAFE GUARD/AUTO POWER OFF", 14.5, "#35332f", width=376)


def rimmed_key(name, x, y, size, colours, legend):
    """A key in its chrome rim; `x`, `y`, `size` are the rim's."""
    w, h = size
    kit.rect((x, y, x + w, y + h), rx=12, fill="url(#chromeGrad)", stroke="#6d706e", stroke_width="1.6")
    kit.key(name, (x + RIM, y + RIM * 0.8, w - 2 * RIM, h - 2 * RIM), colours, legend, radius=9)


def draw(model, state):
    m = MODELS[model]
    g = glass(m["glass"], m["dots"], m["chars"], marks(model), m["colours"])
    defs(g)
    body(m, H, band=BAND, rule_y=398)
    printed(model, m)
    kit.layer("display")
    frame(FRAME, m["glass"])
    frame_print(model)
    lit_glass(g, state)
    kit.end()
    kit.layer("keys")
    for name, (col, r, legend, _) in (FINANCIAL if model == "el5102" else LEFT).items():
        rimmed_key(name, LX[col], Y[r], SMALL, ORANGE if name == "2ndf" else GREY, legend)
    for key in brown_keys(model == "el5102"):
        rimmed_key(*key)
    for name, x, y, colours, legend, _ in right_keys(model):
        rimmed_key(name, x, y, SMALL, colours, legend)
    kit.end()
    kit.rect((SWITCH[0] - 4, SWITCH[1] - 4, SWITCH[0] + SWITCH[2] + 4, SWITCH[1] + SWITCH[3] + 4), rx=13,
             fill="url(#chromeGrad)", stroke="#6d706e", stroke_width="1.6")
    switch = kit.Switch("mode", SWITCH, ("aer", "comp", "bus" if model == "el5102" else "stat"), "comp")
    kit.slide_switch(switch, switch.at(state), slider=0.36, fill="url(#switchGloss)", radius=9)
    return kit.Plate((W, H), g, [switch])


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
