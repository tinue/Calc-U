#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the EL-5103 and EL-5103S faceplates.

Upright calculators with formula memory: a deep display frame with one line of 13 dot matrix characters, four rows of
silver keys on tinted squares, four rows of large brown keys with the statistics' symbols above them, and the mode
switch AER, COMP, STAT at the right edge. The EL-5103 has the yellow filter on the glass and brown shift symbols, the
EL-5103S a clear glass and orange ones. The legends' roots, powers and arrows are build_svg_5100.py's.

Geometry: canvas units, 3.78 to a pixel of flat 640-pixel scans of the two machines (not in the repository); the keys
lie on exact grids fitted to them. Of the indicators the scans show DEG; the others are the EL-5101's, a sister with
the same functions, at its distances.

Layers (bottom to top):
  case, body, print-areas, lighting    platekit.plate: the case, the brushed plate with the tinted squares
  frame         the display's deep frame between its two ledges
  print-text    printed labels, the black frames around keys
  display       the silver mask with its print, the glass, its dots and indicators (off unless lit)
  keys          key wells, caps and legends; data-x/y/w/h = the well
  switch-mode   the slide switch

Usage: build_svg_5103.py [--model el5103|el5103s] [--text LINE] [--cursor 0,COL] [--segments DEG,BATT | all]
                         [--switch mode=comp|aer|stat] [--segments-art] [--list] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json (platekit.run).
"""
import sys
from dataclasses import replace
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from build_svg_1211 import battery, digits, words_marks  # noqa: E402
from build_svg_5100 import (ARROW_L, ARROW_R, COMMA, SX, TO, X, YY, cond, ital, parts, power, root, row,  # noqa: E402
                            text, to)
from build_svg_g850 import exp_label, pi  # noqa: E402
from svgkit import emit  # noqa: E402

W, H = 1304, 2419

# ---------------------------------------------------------------- colours
PRINT = "#26272a"
CAPS = {
    #          face       edge       side       legend
    "silver": ("#c6c7c1", "#e6e7e2", "#8b8c86", "#242326"),
    "blue":   ("#c6c7c1", "#e6e7e2", "#8b8c86", "#3676b8"),
    "orange": ("#d7961f", "#eab552", "#8d5f12", "#2f1c06"),
    "red":    ("#b8261c", "#d04a3c", "#78130f", "#f6efe9"),
    "brown":  ("#41362a", "#5a4f42", "#2c241c", "#f4f3ef"),
}
MODELS = {
    "el5103": dict(name="Calc-U-5103", plate="#c3cbc8", tint="#858a82", grid="#bcc2bd", shift="#8a6148",
                 colours=("#73802f", "#75822f", "#6d7a2a"), ink="#23280f", dy=0),
    "el5103s": dict(name="Calc-U-5103S", plate="#bac3c0", tint="#a3aaa3", grid="#bac0ba", shift="#b9603c",
                  colours=("#6d7c68", "#6f8475", "#6e8270"), ink="#1b231d", dy=4),
}

# ---------------------------------------------------------------- geometry
SX0, SY0, SPX, SPY, SMALL = 98.5, 949, 189.1, 151.9, (143.5, 104)      # the silver keys' wells
BX0, BY0, BPX, BPY, BIG = 98.5, 1565, 226.7, 198.3, (182, 138)         # the brown keys' wells
SMALL_CAP, BIG_CAP = (8, 21, 20, 14), (16, 18, 16, 19)                 # a cap's inset in its well: l, t, r, b
AREA = (77, 909, 1213, 1511)
COLS, ROWS = (263, 454, 644.6, 834.6, 1025), (1062, 1211, 1359)        # the light lines between the squares
GLASS = (132, 480, 1151, 691)
SWITCH = kit.Switch("mode", (1221, 1676, 80, 462), ("aer", "comp", "stat"), "comp")
TICKS = {"aer": 1745, "comp": 1794, "stat": 1842}


def marks():
    out = words_marks({"2NDF": (325, 407), "HYP": (465, 533), "DEG": (584.6, 657.7), "RAD": (694, 763),
                       "GRAD": (798, 893)}, (506, 535))
    out["2NDF"].text = "2nd F"
    for name, a, d in (("LEFT", 194, ARROW_L), ("RIGHT", 962, ARROW_R)):
        out[name] = kit.Mark((a, 511, a + 50, 530), "path", d=d)
    return out | {"BATT": battery(1085, 516)}


def glass(m):
    return kit.Glass(GLASS, (171, 552), (13.1, 14.0), (12.1, 12.9), 13, cell_pitch=(75.6, 0), marks=marks(),
                     colours=m["colours"], ink=m["ink"], dot_opacity=0.9, radius=62)


# ---------------------------------------------------------------- the plate
def frame():
    kit.layer("frame")
    kit.rect((27, 282, 1265, 304), rx=8, fill="#33352f")
    kit.rect((44, 302, 1248, 832), rx=10, fill="#3e392d", stroke="#eef1ef", stroke_width="4", stroke_opacity="0.7")
    kit.rect((82, 363, 1202, 787), rx=12, fill="#15130e", stroke="#8d897d", stroke_width="3")
    kit.rect((28, 830, 1258, 851), rx=9, fill="#f6f7f6", stroke="#8d9391", stroke_width="1.5")
    kit.rect((34, 843, 1252, 849), rx=3, fill="#9aa19e")
    kit.end()


def print_text(m):
    kit.layer("print-text")
    dy, shift = m["dy"], m["shift"]
    for x in COLS:
        kit.path(f"M{x},{AREA[1]} V{AREA[3]}", m["grid"], 5)
    for y in ROWS:
        kit.path(f"M{AREA[0]},{y} H{AREA[2]}", m["grid"], 5)
    # The name stands raised on the plate, as the maker's does.
    if not realname.draw("#fbfcfb", "#3b4044", rim=("#7d8583", 6)):
        kit.label(119, 75, m["name"], 46, "#5c6361", "geo", anchor="start", stretch=1.05)
        kit.label(116, 72, m["name"], 46, "#fbfcfb", "geo", anchor="start", stretch=1.05)
    kit.label(117, 135 + dy, "Scientific calculator", 37, "#3b4044", anchor="start", width=479)
    kit.label(265, 885 + dy * 1.4, "POWER", 24, PRINT, width=127)
    for box in ((81, 907, 451, 1060), (460, 907, 648, 1060), (642, 1362, 1209, 1516)):
        kit.rect((box[0], box[1] + dy, box[2], box[3] + dy), fill="none", stroke="#1b1c1e", stroke_width="3.4")
    for (r, c), legend in SHIFTS.items():
        x, y = SX0 + SMALL[0] / 2 + 3 + SPX * c, (928.5, 1080, 1231, 1382)[r] + min(dy, 1)
        if legend == "comma":
            kit.path(COMMA, fill=shift, at=(x + 1, y), scale=0.85)
        else:
            row(x, y, legend, 23, PRINT if (r, c) in BLACK else shift, gap=0.14)
    for (r, c), (legend, *memory) in STATISTICS.items():
        x, y = BX0 + BPX * c, 1536 + BPY * r + dy / 2
        if memory:
            kit.label(x + 28, y, memory[0], 25, shift, weight=700, stretch=1.1)
            row(x + 130, y, legend, 25, shift, gap=0.12)
        else:
            row(x + BIG[0] / 2 - 2, y, legend, 26, shift, gap=0.12)
    # The switch's captions and their lines to its positions.
    kit.path("M1202,1561 V1842 M1202,1745 H1224 M1202,1794 H1224 M1202,1842 H1224", "#202326", 4.5)
    for y in (1567, 1605, 1644):
        kit.path(f"M1206,{y - 5} v10", "#202326", 6)
    kit.label(1211, 1567, "AER", 19, PRINT, "cond", anchor="start", width=45, stroke=0.6)
    kit.label(1211, 1605, "COMP", 19, PRINT, "cond", anchor="start", width=63, stroke=0.6)
    kit.rect((1210, 1627, 1273, 1660), rx=2, fill="none", stroke="#202326", stroke_width="3")
    kit.label(1241.5, 1643.5, "STAT", 19, PRINT, "cond", width=50, stroke=0.6)
    kit.path("M1262,1507 q14,10 27,0 v-10 h-27 Z", fill="#5b605f")
    kit.end()


def display(g, state):
    kit.layer("display")
    kit.rect((96, 382, 1187, 771), rx=6, fill="#8f9187", stroke="#e9eae4", stroke_width="3")
    kit.rect((96, 382, 1187, 771), rx=6, fill="url(#maskGrad)")
    kit.label(1115, 438.5, "MEMORY SAFE GUARD / AUTO POWER OFF", 17.5, "#242428", anchor="end", width=579, stroke=0.5)
    x0, y0, x1, y1 = g.box
    kit.rect((x0 - 3, y0 - 4, x1 + 3, y1 + 2), rx=65, fill="#e6e4d6")
    # Its 0 has no stroke through it.
    kit.glass(g, replace(state, text=[t.replace("0", "O") for t in state.text]), shadow=0)
    # The opening is deep: its lower and left walls lie in the shade.
    def ring(a, b, c, d, q):
        return (f"M{a + q},{b} H{c - q} a{q},{q} 0 0 1 {q},{q} V{d - q} a{q},{q} 0 0 1 -{q},{q} H{a + q} "
                f"a{q},{q} 0 0 1 -{q},-{q} V{b + q} a{q},{q} 0 0 1 {q},-{q} Z")
    kit.path(ring(x0, y0, x1, y1, 62) + ring(x0 + 24, y0 + 1, x1 - 1, y1 - 17, 58), fill="url(#wallGrad)", fill_rule="evenodd")
    kit.end()


# ---------------------------------------------------------------- the keys
MINUS1, SQUARED = ("−1", dict(weight=700)), ("2", dict(cap=0.6, up=0.4))
SHIFTS = {
    (0, 2): ["f( )="], (0, 3): "comma", (0, 4): ["DEL"], (0, 5): ["INS"],
    (1, 1): ["ARC HYP"], (1, 2): power("SIN", MINUS1), (1, 3): power("COS", MINUS1), (1, 4): power("TAN", MINUS1),
    (1, 5): ["CA"], (2, 0): ["TAB"], (2, 1): root(("3", {})), (2, 2): root(X), (2, 3): root(("3", {}))[1:],
    (2, 4): power("10", X), (2, 5): ["LOG"], (3, 0): [ital("n"), "!"], (3, 1): [TO, "REC"], (3, 2): [TO, "D.MS"],
    (3, 3): ["CD"], (3, 4): ["(", X, ",", YY, ")"], (3, 5): ["Data"],
}
BLACK = {(0, 2), (3, 3), (3, 4), (3, 5)}
STATISTICS = {     # above the brown keys: the symbol, and the memory it shares the key with
    (0, 0): ([ital("y", bar=True, cap=1.15)],), (0, 1): (["s", YY],), (0, 2): ([SX, YY],),
    (0, 3): (["(", "Σ", YY, ")"], "A"), (0, 4): (["(", "Σ", YY, SQUARED, ")"], "B"),
    (1, 0): ([ital("x", bar=True, cap=1.25)],), (1, 1): (["s", X],), (1, 2): ([SX, X],),
    (1, 3): (["(", "Σ", X, ")"], "C"), (1, 4): (["(", "Σ", X, SQUARED, ")"], "D"),
    (2, 0): (["r"],), (2, 1): (["a"],), (2, 2): (["b"],), (2, 3): (["(", "Σ", X, YY, ")"], "E"), (2, 4): (["(", "n", ")"], "M"),
    (3, 0): ([X, "'"],), (3, 1): ([YY, "'"],), (3, 2): (["DRG"],),
}


def key(ident, x, y, size, inset, scheme, legend):
    """A cap deep in its well, which has a light rim at its upper edge."""
    face, edge, side, ink = CAPS[scheme]
    w, h = size
    left, top, right, bottom = inset
    x, y = round(x, 1), round(y, 1)
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    kit.rect((x - 1, y - 5, x + w + 1, y + h), rx=13, fill="#f4f5f2")
    kit.rect((x, y, x + w + 1, y + h + 3), rx=12, fill="#6f706a")
    kit.rect((x, y, x + w, y + h), rx=11, fill="url(#wellGrad)")
    kit.rect((x + left, y + 6, x + w - right, y + top + 8), rx=4, fill="#0c0906", filter="url(#soft2)")
    c = (x + left, y + top, x + w - right, y + h - bottom)
    kit.rect((c[0], c[1], c[2] + 2, c[3] + 3), rx=4, fill=side)
    kit.rect(c, rx=3, fill=face)
    if scheme != "brown":
        kit.rect((c[0], c[3] - 5, c[2], c[3]), rx=2, fill=edge)
        if scheme in ("silver", "blue"):
            kit.rect((c[0], c[1], c[2], c[3] - 5), rx=3, fill="url(#silverGrad)")
    # The brown caps' legends stand left of the middle and low.
    dx, dy = (-4, 5) if scheme == "brown" else (0, 0)
    legend((c[0] + c[2]) / 2 + dx, (c[1] + c[3]) / 2 + dy, ink)
    emit("</g>")


def triangle(d):
    s = -1 if d == "left" else 1
    return lambda x, y, ink: kit.path(f"M{-21 * s},-14 V14 L{21 * s},0 Z", fill=ink, at=(x, y - 2))


def keys():
    kit.layer("keys")
    b, m = dict(weight=700), dict(weight=400, stroke=2.6)
    silver = [
        [("on", text("ON", 35, width=71, **m)), ("off", text("OFF", 35, width=89, **m)),
         ("comp", cond("COMP", 98, 40)), ("pb", text("PB", 38, width=68, **m)),
         ("left", triangle("left")), ("right", triangle("right"))],
        [("2ndf", cond("2nd F", 90, 38)), ("hyp", text("HYP", 36, width=91, **m)), ("sin", text("SIN", 36, width=80, **m)),
         ("cos", text("COS", 36, width=101, **m)), ("tan", text("TAN", 36, width=89, **m)), ("cl", text("CL", 38, width=65))],
        [("fse", text("FSE", 36, width=88, **m)), ("xinv", parts(*power(X, MINUS1), cap=36, width=72)),
         ("yx", parts(*power("Y", X), cap=36)), ("x2", parts(*power(X, "2"), cap=37)), ("ex", parts(*power("e", X), cap=40)),
         ("ln", text("LN", 36, width=62, **m))],
        [("pi", lambda x, y, ink: pi(x, y, ink, 1.05)), ("pol", to("POL", 95)),
         ("deg", to("DEG", 97)), ("sto", text("STO", 36, width=92, **m)), ("rcl", text("RCL", 36, width=91, **m)),
         ("mplus", text("M+", 36, width=76, **m))],
    ]
    schemes = {"2ndf": "orange", "cl": "red", "sto": "blue", "rcl": "blue", "mplus": "blue"}
    for r, names in enumerate(silver):
        for c, (ident, legend) in enumerate(names):
            key(ident, SX0 + SPX * c, SY0 + SPY * r, SMALL, SMALL_CAP, schemes.get(ident, "silver"), legend)
    figure = digits(50)
    signs = {"lpar": text("(", 48, **b), "rpar": text(")", 48, **b), "mul": kit.sign_legend("times", 62),
             "div": kit.sign_legend("div", 62), "plus": kit.sign_legend("plus", 60), "minus": kit.sign_legend("minus", 62),
             "eq": kit.sign_legend("eq", 62), "dot": kit.sign_legend("dot", 86), "neg": text("(−)", 44, stretch=1.2),
             "exp": lambda x, y, ink: exp_label(x, y - 3, ink, 42, 101)}
    for r, names in enumerate(("7 8 9 lpar rpar", "4 5 6 mul div", "1 2 3 plus minus", "0 dot neg exp eq")):
        for c, n in enumerate(names.split()):
            key(n, BX0 + BPX * c, BY0 + BPY * r, BIG, BIG_CAP, "brown", figure(n) if n.isdigit() else signs[n])
    kit.end()


def mode_switch(position):
    """A long ribbed slider in a well open to the plate's edge; its line stands at the position's mark."""
    x, y, w, h = SWITCH.frame
    kit.layer("switch-mode")
    kit.rect((x, y, x + w, y + h), rx=9, fill="#e9ecea")
    kit.rect((x + 2, y + 3, x + w, y + h - 2), rx=9, fill="url(#wellGrad)")
    top = TICKS[position] - 40
    kit.rect((x + 13, top - 14, x + w - 8, top + 4), rx=4, fill="#0a0705")
    kit.rect((x + 13, top, x + w - 8, top + 316), rx=2, fill="#655c4e")
    for i in range(19):
        kit.rect((x + 13, top + 96 + 11.4 * i, x + w - 8, top + 101 + 11.4 * i), fill="#8a7f6d")
        kit.rect((x + 13, top + 101 + 11.4 * i, x + w - 8, top + 104 + 11.4 * i), fill="#463e33")
    kit.path(f"M{x + 11},{top + 40} H{x + w - 14}", "#15110d", 5)
    kit.end()


def draw(model, state):
    m = MODELS[model]
    g = glass(m)
    extra = (kit.gradient("wellGrad", ("#2a221b", "#4d443a", "#3a322a")) +
             kit.gradient("silverGrad", ("#ffffff28", "#00000018", "#ffffff30"), (0, 0, 0.25, 1)) +
             kit.gradient("wallGrad", ("#0c0f0688", "#0c0f06e0"), (0, 0, 0.1, 1)) +
             kit.gradient("maskGrad", ("#00000022", "#ffffff10", "#ffffff18")))
    kit.defs(g, extra=extra)
    kit.plate((5, 6, 1298, 2401), m["plate"], 30, [(AREA, m["tint"])], edge="#55595a", foot=14)
    kit.rect((24, 2380, 1280, 2389), rx=4, fill="#fafcfb")
    kit.path("M20,40 V2360 M1284,40 V1650 M1284,2160 V2360", "#ffffff", 4, opacity="0.45")
    print_text(m)
    frame()
    display(g, state)
    keys()
    mode_switch(SWITCH.at(state))
    return kit.Plate((W, H), g, [SWITCH])


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
