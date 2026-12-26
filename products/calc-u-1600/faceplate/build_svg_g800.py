#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered SVG of the faceplates of the PC-E200, the PC-E220 and the PC-G800 line but the PC-G850.

One keyboard and one liquid crystal display (24 x 4) in two bodies:
  body 1  e200 e220 g801 g802 g811: ribs along the top edge, a name panel under them, the display on a raised field
  body 2  g803 g813 g805 g815 g820 g830 g820s g830s: a dark display panel flush with the left edge, ribs at the
          upper right and the lid of the system bus at the right
The models differ in their colours, their slogans, the keys of the languages and the second functions; the PC-E220,
the export model, has functions of its own and no katakana.

Geometry: flat scans of seven of the models, each laid with an affine map on the key grid of the PC-G805, so that both
bodies share one canvas and one set of key boxes. Print, legends, slogans and indicators are read on photos of a
PC-E200, a PC-E220, a PC-G811, a PC-G813, a PC-G815 and a PC-G830 rectified on the same grid. The glass lies deeper
than the plate and wanders in the scans by some 8 units either way; it is drawn at their mean. Its indicators are
those of the PC-E220's service manual; the PC-G815's glass, a full matrix of 144 x 32 dots, has the same with RUN, PRO
and PRINT a little aside.

Layers (bottom to top): case, body, print-areas, lighting (platekit), relief (ribs, steps, lids), print-text, display,
keys. A key's data-x/y/w/h is its well.

Usage: build_svg_g800.py --model NAME [--text 'line 1|line 2'] [--cursor ROW,COL] [--segments RUN,DE,G | all]
                         [--segments-art] [--list] [--keep-svg] [--no-png] -o out.svg
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from platekit import Mark, label, path, rect, sign  # noqa: E402
from svgkit import emit, end, layer  # noqa: E402

W, H = 2592, 1260
KANJI = "小文"                # 字 is in svgkit.JAPANESE

WHITE, INK = "#f3f3ef", "#1d1b18"
PRINT = "#e2e2de"            # the white print of the plate
DARK = ("#33312f", "#55524e", "#1a1917", WHITE)
BLUE, GREEN, RED = "#86a5de", "#66c9a5", "#f0605a"


def cap(face, light, skirt, ink=WHITE):
    return face, light, skirt, ink


# ---------------------------------------------------------------- the models
# caps: grey keys, function keys, SHIFT and 2ndF, the green keys, CLS, R·CM and M+
COLOURED = dict(green=cap("#2e8565", "#5cae8f", "#1a5a43"), red=cap("#e4615c", "#f39089", "#a93c38"))
E200 = dict(body=1, colour="#5e5e5c", panel="#555553", gold="#bfae72", name="Calc-U-E200", logo=PRINT, slogan="program",
            grey=cap("#4c4d4d", "#7b7c7b", "#262626"), fn=DARK, shift=cap("#d0b18b", "#e6cfb0", "#8f7552", INK),
            memory=DARK[:3] + (BLUE,), basic_tag=None, text_tag="CASL", text_style="ring", base_n=False, exp_key=True,
            **COLOURED)
G801 = E200 | dict(colour="#51504c", panel="#4a4945", gold="#a79859", name="Calc-U-G801", logo="#d2d2cc", slogan="editor3",
                   grey=cap("#83817c", "#aaa8a2", "#454440"), fn=cap("#83817c", "#aaa8a2", "#454440"),
                   shift=cap("#b0a06c", "#cdbf90", "#6f6440", INK), quiet=True)
G802 = E200 | dict(colour="#353533", panel="#2e2d2b", gold="#a0946a", name="Calc-U-G802", slogan="assembler1",
                   grey=cap("#6c6b67", "#989792", "#363532"), fn=cap("#72716d", "#9c9b96", "#363532"),
                   shift=cap("#cdb985", "#e4d5ac", "#8a7950", INK), memory=DARK, basic_tag="ASMBL", text_style="plain",
                   base_n=True, exp_key=False)
E220 = G802 | dict(colour="#343435", panel="#303031", gold="#bca985", name="Calc-U-E220", slogan="engineer", export=True,
                   ribs=0.09, roll=1, grey=cap("#717071", "#a09fa0", "#38383a"),
                   fn=cap("#7a797a", "#a6a5a6", "#38383a"),
                   shift=cap("#d3bb84", "#ead9b0", "#8d7a50", INK))
G803 = G802 | dict(body=2, colour="#54575a", gold="#b89b57", name="Calc-U-G803", logo="#b5b2ac", slogan="assembler2",
                   striped=True, grey=cap("#716c68", "#9d9893", "#393634"), fn=cap("#7a7470", "#a39d98", "#393634"),
                   shift=cap("#c9b57c", "#e0d0a2", "#85754a", INK))
LIT = cap("#55524b", "#85827a", "#2b2925")    # one cap for all function keys, the colour in the legend
G805 = G802 | dict(body=2, colour="#7a776f", gold="#dccf88", name="Calc-U-G805", logo="#dccf9a", slogan="assembler3",
                   grey=LIT, fn=cap("#605d56", "#8d8a82", "#2f2d28"), shift=LIT[:3] + ("#e6cb62",),
                   green=LIT[:3] + (GREEN,), red=LIT[:3] + (RED,))
G820 = G805 | dict(colour="#75746c", gold="#cdb383", name="Calc-U-G820", logo="#d2c4a0", slogan="editor2", basic_tag=None)
MODELS = {
    "e200": E200, "e220": E220, "g801": G801, "g802": G802,
    "g811": G802 | dict(name="Calc-U-G811", slogan_ink="#7da3d0"),
    "g803": G803, "g813": G803 | dict(name="Calc-U-G813", gold="#c89a4c", slogan="c1", text_tag="C", text_style="tag"),
    "g805": G805, "g815": G805 | dict(name="Calc-U-G815", slogan="graphic", text_tag="C", text_style="tag", matrix=True),
    "g820": G820, "g820s": G820 | dict(name="Calc-U-G820S"),
    "g830": G820 | dict(name="Calc-U-G830", slogan="assembler4", basic_tag="ASMBL", text_tag="C", text_style="tag"),
}
MODELS["g830s"] = MODELS["g830"] | dict(name="Calc-U-G830S")

# ---------------------------------------------------------------- geometry
PLATES = {1: (10, 34, 2582, 1230), 2: (6, 46, 2586, 1234)}
PANEL = (158, 126, 2428, 258)                 # body 1: the name panel under the ribs
SCREEN = {1: (155, 322, 1571, 684), 2: (26, 140, 1610, 706)}
GLASS = {1: (274, 357, 1463, 648), 2: (263, 357, 1464, 648)}
LID = (2467, 495, 1127)                       # the bus lid: left, top, foot
ROW_Y, KEY_W, KEY_H = (760, 869, 977, 1086), 85, 62
QX, AX, ZX, PITCH = 319, 350, 170, 120.5
FX, FY, FN = [1687 + 127 * i for i in range(6)], (323, 434, 543), (88, 60)
NX, NY, NUM = [1686 + 154.5 * i for i in range(5)], (673, 800, 928, 1058), (111, 78)

# The glass: 24 x 4 cells of 5 x 7 dots, a dot's room between them; the PC-G815 has dots there too.
X0, Y0, CELL_X, CELL_Y = 293.0, 401.0, 48.1, 55.8
PX, PY = CELL_X / 6, CELL_Y / 8
TOP, FOOT = (374, 391), (627, 644)
ABOVE = {"BUSY": (299, 364), "CAPS": (433, 498), "KANA": (547, 576), "SMALL": (653, 672), "2NDF": (809, 866),
         "DE": (906, 940), "G": (943, 957.5), "RAD": (960.5, 1004), "CONST": (1038, 1124), "M": (1202, 1222),
         "E": (1334, 1347), "BATT": (1378, 1435)}
BELOW = {"RUN": (387, 435), "PRO": (479, 527), "CASL": (577, 639), "TEXT": (695, 757), "STAT": (1125, 1184),
         "PRINT": (1262, 1332)}
BELOW_815 = BELOW | {"RUN": (422, 470), "PRO": (508, 558), "PRINT": (1240, 1311)}


def glass(m):
    marks = {}
    for names, (a, b) in ((ABOVE, TOP), (BELOW_815 if m.get("matrix") else BELOW, FOOT)):
        for n, (x0, x1) in names.items():
            kind, text = {"KANA": ("kana", "カナ"), "SMALL": ("small", None), "2NDF": ("word", "2ndF"),
                          "M": ("inverted", None), "BATT": ("inverted", None)}.get(n, ("word", None))
            marks[n] = Mark((x0, a, x1, b), kind, text, weight=700 if kind == "inverted" else 400)
    more = dict(matrix=(144, 32), cell_pitch=(6, 8)) if m.get("matrix") else dict(cell_pitch=(CELL_X, CELL_Y))
    return kit.Glass(GLASS[m["body"]], (X0, Y0), (PX, PY), (0.92 * PX, 0.92 * PY), 24, 4, marks=marks,
                     colours=("#a1b59f", "#9aad98", "#8fa08d"), radius=8, **more)


# ---------------------------------------------------------------- labels with arrows and roots in them
def arrow(x, y, w, h, colour, both=False):
    """A fat arrow to the right, or to both sides, its box's left at x, its middle at y."""
    t, n = 0.19 * h, min(0.55 * h, (0.36 if both else 0.5) * w)
    if both:
        d = (f"M0,0 L{n:.1f},{-h / 2:.1f} V{-t:.1f} H{w - n:.1f} V{-h / 2:.1f} L{w:.1f},0 L{w - n:.1f},{h / 2:.1f} V{t:.1f} "
             f"H{n:.1f} V{h / 2:.1f} Z")
    else:
        d = f"M0,{-t:.1f} H{w - n:.1f} V{-h / 2:.1f} L{w:.1f},0 L{w - n:.1f},{h / 2:.1f} V{t:.1f} H0 Z"
    path(d, fill=colour, at=(x, y))


def root(x, y, w, h, colour, stroke):
    """A root sign, its box's left at x, its middle at y."""
    path(f"M0,{0.1 * h:.1f} L{0.12 * h:.1f},{0.02 * h:.1f} L{0.36 * h:.1f},{0.46 * h:.1f} L{0.66 * h:.1f},{-0.46 * h:.1f} "
         f"H{w:.1f}", colour, stroke, at=(x, y), stroke_linejoin="miter")


MATH = dict(family="math", weight=700)


DRAWN = (">", "<>", "root", "pi")   # what line() draws itself


def pi(x, y, w, h, colour):
    """Pi with its bar and feet bent, at x (left) and y (middle), h high."""
    path("M4,26 Q10,7 28,7 H98 M36,9 C35,45 30,78 10,94 M72,9 C66,55 62,92 78,92 Q88,92 94,80", colour, 13,
         at=(x, round(y - h / 2, 2)), scale=f"{w / 100:.4f} {h / 100:.4f}")


def line(x, y, parts, size, colour, width=None, gap=0.13, **kw):
    """Parts in a row, their middle at x: a text with label()'s options and the factors `cap` and `up` of the capitals'
    height, or DRAWN with the factor `w` of a width."""
    laid, total = [], 0.0
    for i, (text, o) in enumerate(parts):
        o = {**kw, **o} if text not in DRAWN else dict(o)
        c, up, sp = size * o.pop("cap", 1), size * o.pop("up", 0), size * o.pop("gap", gap) * (i < len(parts) - 1)
        w = size * o.pop("w") if text in DRAWN else kit.ink_width(
            text, c, o.get("family", "sans"), o.get("weight", 400), o.get("stretch", 1.0))
        laid.append((total, w, text, c, up, o))
        total += w + sp
    k = width / total if width else 1
    for dx, w, text, c, up, o in laid:
        left, yy = x + (dx - total / 2) * k, y + (size - c) / 2 - up
        if text == "root":
            root(left, yy, w * k, c, colour, 0.14 * size)
        elif text == "pi":
            pi(left, yy, w * k, c, colour)
        elif text in (">", "<>"):
            arrow(left, yy, w * k, 0.62 * c, colour, text == "<>")
        else:
            o.pop("stretch", None)
            label(left + w * k / 2, yy, text, c, colour, width=w * k, **o)


def italic(text, **o):
    return text, {**MATH, **o}


def power(text, **o):
    return text, dict(cap=0.55, up=0.45, gap=0, **o)


# ---------------------------------------------------------------- the body
def relief(m):
    x0, y0, x1, y1 = PLATES[m["body"]]
    emit('<g clip-path="url(#plateClip)">')
    layer("relief")
    if m["body"] == 1:
        # the ribs run over the top edge; under them the name panel, sunk a little
        rect((PANEL[0], y0 + 1, PANEL[2], PANEL[1]), fill="#000", fill_opacity="0.22")
        path(" ".join(f"M{168 + 15.6 * i:.1f},{y0 + 4} V{PANEL[1] - 3}" for i in range(145)), "#fff", 6,
             stroke_opacity=m.get("ribs", 0.17))
        path(" ".join(f"M{174.5 + 15.6 * i:.1f},{y0 + 4} V{PANEL[1] - 3}" for i in range(145)), "#000", 4.5,
             stroke_opacity="0.38")
        rect((x0, y0, x1, y0 + 26), fill="url(#edgeDark)")
        rect(PANEL, fill=m["panel"])
        path(f"M{PANEL[0]},{PANEL[1]} V{PANEL[3]} H{PANEL[2]} V{PANEL[1]}", "#000", 3, stroke_opacity="0.5")
        path(f"M{PANEL[0] + 3},{PANEL[3] + 3.5} H{PANEL[2] + 3} V{PANEL[1]}", "#fff", 2, stroke_opacity="0.14")
        # the field of the display stands out of the plate up to the left edge
        field = f"M{x0 + 2},286 H1552 Q1600,286 1600,334 V672 Q1600,712 1560,712 H{x0 + 2}"
        path(field, "#000", 5, stroke_opacity="0.32", at=(1.5, 4))
        path(field + " Z", fill="#fff", fill_opacity="0.035")
        path(field, "#fff", 4, stroke_opacity="0.20")
        for y in (440, 503, 565):
            emit(f'<circle cx="93" cy="{y}" r="8.5" fill="#000" fill-opacity="0.55"/>'
                 f'<circle cx="94.5" cy="{y + 3}" r="5" fill="#fff" fill-opacity="0.28"/>')
        # the front edge rolls off: a line of light and the shade under it
        rect((x0, 1152, x1, y1), fill="url(#rollOff)", opacity=m.get("roll", 0.4))
        # the function keys lie a hair deeper
        path("M1646,640 V322 H2428", "#000", 2.5, stroke_opacity="0.20")
        path("M1646,640 H2428 V322", "#fff", 2.5, stroke_opacity="0.13")
        rect((164, 754, 260, 938), rx=8, fill="#000", fill_opacity="0.25")
    else:
        # the left end is rounded off, the light along its bend; the right one is darker
        rect((x0, y0, x0 + 46, y1), fill="url(#bend)")
        path(f"M{x0 + 48},{y0 + 26} V{y1 - 26}", "#fff", 9, stroke_opacity="0.26", stroke_linecap="round")
        rect((2548, y0, x1, y1), fill="url(#bendRight)")
        rect((x0, y0, x1, y0 + 34), fill="url(#edgeDark)", opacity="0.6")
        rect((x0, 1206, x1, y1), fill="url(#foot)")
        # the ribs at the upper right
        rect((2174, y0 + 1, 2466, 206), fill="#000", fill_opacity="0.10")
        for i in range(13):
            x = 2180 + 22.6 * i
            rect((x, y0 + 1, x + 12, 205), fill="#fff", fill_opacity="0.13")
            rect((x + 12, y0 + 1, x + 18, 206), fill="#000", fill_opacity="0.32")
        # the lid of the battery compartment's latch around ON and OFF
        for y in (757, 933):
            path(f"M{x0 + 6},{y - 8} Q{x0 + 26},{y} {x0 + 56},{y} H164", "#000", 3.5, stroke_opacity="0.45")
            path(f"M{x0 + 50},{y + 3.5} H164", "#fff", 2, stroke_opacity="0.18")
        path("M263,934 V772 Q263,757 248,757", "#fff", 2.5, stroke_opacity="0.25")
        path("M164,757 V933", "#000", 7, stroke_opacity="0.5")
        # the lid of the system bus
        lx, top, foot = LID
        lid = f"M{x1 - 12},{top} H{lx + 22} Q{lx},{top} {lx},{top + 22} V{foot - 22} Q{lx},{foot} {lx + 22},{foot} H{x1 - 12}"
        path(lid, "#000", 4, stroke_opacity="0.5")
        path(lid, "#fff", 2, stroke_opacity="0.20", at=(3.5, 3.5))
        path(f"M2561,{top + 3} V{foot - 3}", "#fff", 5, stroke_opacity="0.16")
        path(f"M2568,{top + 3} V{foot - 3}", "#000", 5, stroke_opacity="0.35")
        # CONTRAST is moulded in the plate, its screw's sign under it
        for d, c, o in ((1.6, "#fff", 0.28), (0, "#000", 0.50)):
            emit(f'<g opacity="{o}">')
            upright(2497 + d, 343 + d, "CONTRAST", 22, c, 152, 400)
            emit(f'<circle cx="{2497 + d}" cy="{454 + d}" r="13" fill="none" stroke="{c}" stroke-width="2.6"/>')
            path(f"M{2484 + d},{454 + d} H{2510 + d}", c, 2.6)
            emit(f'<circle cx="{2530 + d}" cy="{367 + d}" r="5" fill="{c}"/></g>')
    # the reset hole
    emit('<circle cx="299" cy="897" r="22" fill="#fff" fill-opacity="0.10"/>'
         '<circle cx="299" cy="897" r="18.5" fill="#0d0c0b"/><path d="M286,902 a14,14 0 0 0 26,0" fill="none" '
         'stroke="#fff" stroke-opacity="0.22" stroke-width="3"/>')
    end()
    emit("</g>")


def upright(x, y, text, size, colour, width, weight=400, stroke=0.0):
    """A label reading upwards, its middle at x, y."""
    emit(f'<g transform="rotate(-90 {x} {y})">')
    label(x, y, text, size, colour, width=width, weight=weight, stroke=stroke)
    emit("</g>")


# ---------------------------------------------------------------- the print of the plate
def tag(x0, x1, y0, foot, text, gold, width, style="tag"):
    """A shift word dark in a gold field that holds its key: with two short legs, or as a ring around the key."""
    mid = y0 + 34
    if style == "ring":
        path(f"M{x0 + 3},{mid - 6} V{foot - 18} Q{x0 + 3},{foot} {x0 + 21},{foot} H{x1 - 21} "
             f"Q{x1 - 3},{foot} {x1 - 3},{foot - 18} V{mid - 6}", gold, 5)
    else:
        path(f"M{x0 + 11},{foot} H{x0 + 2.5} V{mid - 4} M{x1 - 11},{foot} H{x1 - 2.5} V{mid - 4}", gold, 5)
    path(f"M{x0},{mid} V{y0 + 5} q0,-5 5,-5 H{x1 - 5} q5,0 5,5 V{mid} Z", fill=gold)
    label((x0 + x1) / 2, y0 + 17, text, 23, "#3a372e", width=width)


def handles(m):
    """The kana signs 「 」 and 、 。 ・ in their dashed corner, white between the keys."""
    if m["body"] == 1:
        a, b = (2289, 576, 2303, 599), (2415, 576, 2429, 599)
    else:
        a, b = (2299, 584, 2314, 607), (2420, 584, 2434, 607)
    path(f"M{a[0]},{a[3]} V{a[1]} H{a[2]} M{b[0]},{b[3]} H{b[2]} V{b[1]}", PRINT, 3.6)
    path("M1346,1034 V1023.5 H1364 V1043.5 H1356", PRINT, 2.4)
    path("M1346,1037 l7,7", PRINT, 4)
    path("M1959,1132 V1121 H1978 V1143 H1971", PRINT, 2.4)
    emit(f'<circle cx="1962" cy="1142" r="4.2" fill="none" stroke="{PRINT}" stroke-width="2.4"/>')
    rect((2265.5, 1119.5, 2287, 1143.5), fill="none", stroke=PRINT, stroke_width="2.4")
    emit(f'<circle cx="2276" cy="1131.5" r="3.6" fill="{PRINT}"/>')


def print_text(m):
    gold, export = m["gold"], m.get("export")
    layer("print-text")

    def text(x, y, s, size=24, colour=gold, **kw):
        label(x, y, s, size, colour, **{"stroke": 0.7, **kw})

    text(211, 737, "BREAK", 23, PRINT, width=68, family="cond")
    text(302, 860, "RESET", 23, PRINT, width=64, family="cond")
    # above the letters
    for i, s in enumerate("!\"#$%&"):
        text(364 + 120.5 * i, 739, s, 27)
    blank(1087, 739, gold)
    path("M1215,727 L1194,739 L1215,751 M1318,727 L1339,739 L1318,751", gold, 3)
    text(1446, 739, "@", 25)
    for x, s in ((393, "["), (513, "]"), (634, "{"), (755, "}")):
        text(x, 849, s, 22)
    path("M867,839 l18,19" if export else "M867,837 l8.5,11 l8.5,-11 M875.5,848 v13 M866,849 h19 M866,855 h19", gold, 2.8)
    path("M995,836 v10 M995,852 v10", gold, 3)
    path("M1104,852 q6,-9 13,-3 t13,-3", gold, 3.4)
    rect((1224.5, 837, 1245.5, 857), fill="none", stroke=gold, stroke_width="2.8")
    path("M1223,863 h24 M1343,843.5 h28 M1343,854.5 h28", gold, 2.8)
    if not export:
        text(1549, 849, "DEL", width=61)
    for x, s, w in ((452, "INPUT", 93), (573, "PRINT", 94), (695, "CONT", 90), (816, "RUN", 67), (937, "LIST", 62),
                    (1058, "SAVE", 83), (1180, "LOAD", 88)):
        text(x, 958, s, width=w)
    text(1295, 958, "?", 25)
    text(1417, 958, ":", 22, weight=700, stroke=1.6)
    # the green keys' words
    if export:
        tag(156, 267, 939, 1012, "TEXT", gold, 74)
        tag(278, 387, 939, 1012, "ENG", gold, 58)
    else:
        if m["basic_tag"]:
            tag(156, 267, 939, 1012, m["basic_tag"], gold, 93)
        if m["text_style"] == "plain":
            text(331, 958, m["text_tag"], width=85, weight=700, stroke=0)
        else:
            ring = m["text_style"] == "ring"
            tag(278, 387, 939, 1050 if ring else 1012, m["text_tag"], gold, 74 if ring else 20, m["text_style"])
    if export:
        text(1054, 1060, "STO", width=65)
        text(1175, 1060, "RCL", width=65)
    else:
        label(394, 1063, "小文字", 23, PRINT, family="jp", stroke=0.5, width=77)
        rect((501, 1068, 530, 1073), fill=gold)
        handles(m)
    path("M1262,1061 H1246 Q1240,1061 1240,1067 V1150 Q1240,1156 1246,1156 H1463 Q1469,1156 1469,1150 V1067 "
         "Q1469,1061 1463,1061 H1446", PRINT, 3.2)
    text(1354, 1061, "PLAY BACK", 22, PRINT, width=171)
    # above the function keys
    bold = dict(weight=700)
    for x, s, w in ((1857, "sin", 80), (1985, "cos", 92), (2109, "tan", 82)):
        line(x, 300, [(s, bold), power("−1", weight=700, stretch=1.2)], 24, gold, w)
    text(2235, 300, "DIGIT", width=85)
    text(2363, 300, "CA", width=46)
    y = 407
    if export:
        text(1731, 406, "archyp", 23, width=99)
    else:
        line(1731, y, [italic("n"), ("C", {}), italic("r")], 24, gold, 65)
    line(1858, y, [(">", dict(w=0.9)), ("D.MS", {})], 24, gold, 105, stroke=0.7)
    line(1987, y, [italic("e", cap=1.25, up=-0.05), italic("x", cap=0.75, up=0.5)], 24, gold, 42)
    line(2108, y, [("10", {}), italic("x", cap=0.75, up=0.5)], 24, gold, 49, stroke=0.7)
    polar = [(">", dict(w=1.05, gap=0.35)), italic("r", cap=1.2, gap=0.25), ("θ", dict(cap=1.05, weight=700))]
    if export:
        line(2236, y, polar, 24, gold, 78)
    else:
        line(2236, y, [italic("n", cap=1.2, gap=0.4), ("!", bold)], 24, gold, 43)
    ring = m["text_style"] == "ring"
    tag(2306, 2417, 389, 497 if ring else 462, "STAT", gold, 74, "ring" if ring else "tag")
    y = 515
    if export:
        line(1731, y, [("pi", dict(w=1.25))], 24, gold)
        line(1858, y, [italic("x", cap=0.75, up=0.3, gap=-0.1), ("root", dict(w=1.3, gap=-0.72, up=0.05)),
                       italic("y", cap=0.62, up=-0.02)], 26, gold, 42)
    else:
        text(1731, y, "RND", width=70)
    three = [("3", dict(cap=0.6, up=0.25, weight=700, gap=0)), ("root", dict(w=1.45, up=-0.02))]
    line(1987 if export else 1860, y, three, 25, gold, 50)
    if export:
        percent(2108, y, gold)
        tag(2306, 2417, 497, 572, "ASMBL", gold, 92)
    else:
        line(1990, y, [italic("x", cap=1.15), power("3", weight=700)], 24, gold, 40)
        line(2107, y, polar, 24, gold, 76)
        if m["base_n"]:
            tag(2306, 2417, 497, 572, "BASE-n", gold, 100)
    line(2235, y, [(">", dict(w=1.05, gap=0.35)), italic("x", cap=1.15, gap=0.3), italic("y", cap=1.15)], 24, gold, 80)
    # above the numbers
    if export:
        line(2362, 646, [italic("x", cap=1.25), (">", dict(w=0.65, gap=0.05)), ("M", bold)], 25, gold, 64)
    line(2360, 774, [("M", dict(weight=700, gap=0.2)), ("−", dict(stretch=1.4))], 24, gold, 55)
    line(2359, 903, [("P", dict(weight=700, gap=0.05)), ("<>", dict(w=0.9, gap=0.05)), ("NP", bold)], 24, gold, 90)
    line(2203, 906, [("(", dict(gap=0.35)), ("−", dict(stretch=1.4, gap=0.35)), (")", {})], 22, gold, 62, stroke=0.7)
    text(1896, 1032, "DRG", width=84)
    if not m["exp_key"]:
        line(2053, 1030, [("E", dict(weight=700, gap=0.05)), italic("x", gap=0.02), ("p", bold)], 24, gold, 64)
    if m["body"] == 2:
        upright(2505, 811, "SYSTEM BUS", 24, gold, 214, stroke=0.7)
    end()


def blank(x, y, colour):
    """The sign of a space with an accent: a box open at the top, a comma in the gap."""
    path(f"M{x - 5},{y - 11} H{x - 9.5} V{y + 12} H{x + 9.5} V{y - 11} H{x + 6}", colour, 2.8)
    path(f"M{x + 1},{y - 14} q4,4 -1,9", colour, 4)


def percent(x, y, colour):
    """Δ%: the thin triangle and the per cent sign."""
    path(f"M{x - 24},{y + 10} L{x - 9},{y - 11} V{y + 10} Z", colour, 2.8)
    path(f"M{x - 16},{y + 9} L{x - 10},{y - 2} V{y + 9} Z", fill=colour)
    label(x + 11, y, "%", 24, colour, stroke=0.7, width=27)


# ---------------------------------------------------------------- the slogans
def letters(text, x0, x1, y0, y1, colour, slant_a=True, gap=0.05):
    """The broad technical letters of PROGRAM FILE and GRAPHIC, as strokes a quarter of their height."""
    h, t, r = y1 - y0, 0.25, 0.16
    e = t / 2
    widths = {"I": t, " ": 0.62, "M": 1.35, "L": 0.86, "F": 0.95, "E": 0.95}
    w0 = [widths.get(c, 1.1) for c in text]
    k = (x1 - x0) / h / (sum(w0) + gap * (len(text) - 1))
    x = x0
    emit(f'<clipPath id="slogan"><rect x="{x0 - 5}" y="{y0}" width="{x1 - x0 + 10}" height="{h}"/></clipPath>'
         '<g clip-path="url(#slogan)">')
    for c, w in zip(text, w0):
        w *= k
        a, b, f, z = e, w - e, 1 - e, 0.56
        bowl = f"M0,{e} H{b - r:.3f} Q{b:.3f},{e} {b:.3f},{e + r} V{z - r:.3f} Q{b:.3f},{z} {b - r:.3f},{z} H{a} V1"
        ring = f"H{a + r} Q{a},{f} {a},{f - r:.3f} V{e + r} Q{a},{e} {a + r},{e}"
        d = {"P": bowl, "R": f"{bowl} M{w * 0.58:.3f},{z} L{b + 0.05:.3f},1.1",
             "O": f"M{a + r},{e} H{b - r:.3f} Q{b:.3f},{e} {b:.3f},{e + r} V{f - r:.3f} Q{b:.3f},{f} {b - r:.3f},{f} {ring} Z",
             "G": f"M{w:.3f},{e} H{a + r} Q{a},{e} {a},{e + r} V{f - r:.3f} Q{a},{f} {a + r},{f} H{b:.3f} V{z} H{w * 0.5:.3f}",
             "C": f"M{w:.3f},{e} H{a + r} Q{a},{e} {a},{e + r} V{f - r:.3f} Q{a},{f} {a + r},{f} H{w:.3f}",
             "A": (f"M{a - 0.05:.3f},1.1 L{w * 0.45:.3f},{e} H{w * 0.55:.3f} L{b + 0.05:.3f},1.1 "
                   f"M{w * 0.34:.3f},0.8 H{w * 0.7:.3f}" if slant_a else
                   f"M{a},1 V{e + r} Q{a},{e} {a + r},{e} H{w * 0.42:.3f} L{b + 0.05:.3f},1.1 M{a},0.72 H{w * 0.7:.3f}"),
             "M": f"M{a},1 V{e} H{w * 0.25:.3f} L{w / 2:.3f},0.75 L{w * 0.75:.3f},{e} H{b:.3f} V1",
             "F": f"M0,{e} H{w:.3f} M{w:.3f},{z} H{a} V1", "I": f"M{w / 2:.3f},0 V1", "L": f"M{a},0 V{f} H{w:.3f}",
             "E": f"M0,{e} H{w:.3f} M{w:.3f},0.51 H{a} V{f} H{w:.3f}", "H": f"M{a},0 V1 M{b:.3f},0 V1 M{a},0.5 H{b:.3f}",
             " ": ""}[c]
        if d:
            emit(f'<path transform="translate({x:.2f} {y0}) scale({h})" d="{d}" fill="none" stroke="{colour}" '
                 f'stroke-width="{t}" stroke-linejoin="miter"/>')
        x += (w + gap * k) * h
    emit("</g>")


def slogan(m):
    gold, kind = m["gold"], m["slogan"]
    if kind == "program":
        letters("PROGRAM FILE", 1688, 2387, 166, 216, "#ec5650")
    elif kind == "engineer":
        for s, a, b in (("ENGINEER", 1452, 1691), ("SOFTWARE", 1720, 1999), ("&", 2030, 2069), ("ASSEMBLER", 2102, 2399)):
            label((a + b) / 2, 194, s, 28, gold, width=b - a, stroke=0.4)
    elif kind == "assembler1":
        label(2082, 191, "Assembler", 61, m.get("slogan_ink", gold), weight=700, width=602, stroke=1)
    elif kind == "assembler2":
        label(1884, 190, "Assembler", 50, gold, weight=700, width=484, stroke=1)
    elif kind == "assembler3":
        label(1219, 237, "Assembler", 48, "#6e86d8", weight=700, width=482, stroke=1)
    elif kind == "editor3":
        for i, (s, w) in enumerate((("SCIENTIFIC CALCULATIONS", 323), ("BASIC/CASL/TEXT EDITOR", 324),
                                    ("MACHINE LANGUAGE MONITOR", 369))):
            label(2361, 162 + 26.5 * i, s, 19, gold, width=w, anchor="end", stroke=0.6)
    elif kind == "editor2":
        for i, s in enumerate(("SCIENTIFIC CALCULATIONS", "BASIC/CASL/TEXT EDITOR")):
            label(1460, 219 + 35.5 * i, s, 25, m["logo"], width=442, anchor="end", stroke=0.6)
    elif kind == "graphic":
        letters("GRAPHIC", 1030, 1467, 180, 239, "#e4e3de", slant_a=False)
        label(1160, 258, "C-LANGUAGE", 31, "#e4e3de", family="geo", width=257, stroke=1.5)
    elif kind == "c1":      # a tall C before the slanted word
        emit(f'<path transform="matrix(1 0 -0.27 1 1681 179)" d="M52,-19 V-28 Q52,-47 34,-47 H19 Q0,-47 0,-28 V28 '
             f'Q0,47 19,47 H34 Q52,47 52,28 V19 " fill="none" stroke="{gold}" stroke-width="21"/>')
        path("M1755,180 H1784 L1780,192 H1752 Z", fill=gold)
        label(1960.5, 185, "LANGUAGE", 58, gold, family="cond", weight=700, width=314, italic=0.25, stroke=2)
    elif kind == "assembler4":
        label(1242, 209, "Assembler", 50, "#ece6d3", weight=700, width=455, stroke=1)
        label(1245, 258, "C-LANGUAGE", 31, "#ece6d3", family="geo", width=262, stroke=1.5)


# ---------------------------------------------------------------- the display
def scale(g):
    """The numbers of the columns above the glass and the dots at every fifth under it."""
    ink = "#c9c9c0"
    for i in range(24):
        x = X0 + 2.5 * PX + i * CELL_X
        if i % 5:
            emit(f'<circle cx="{x:.1f}" cy="344" r="3" fill="{ink}"/>')
        else:
            label(x, 338, str(i), 15, ink)
            emit(f'<circle cx="{x:.1f}" cy="665" r="3.2" fill="{ink}"/>')


def display(m, g, state):
    layer("display")
    x0, y0, x1, y1 = SCREEN[m["body"]]
    if m["body"] == 1:
        rect((x0 - 4, y0 - 4, x1 + 4, y1 + 4), rx=16, fill="#000", fill_opacity="0.45")
        rect(SCREEN[1], rx=13, fill="#131312")
        path(f"M{x0 + 14},{y1 + 3} H{x1 - 10} Q{x1 + 3},{y1 + 3} {x1 + 3},{y1 - 12} V{y0 + 14}", "#fff", 2.5,
         stroke_opacity="0.35")
        quiet = m.get("quiet")
        for i in range(5):
            y = 397 + 55.4 * i
            path(f"M163,{y:.1f} H264 M1472,{y:.1f} H1564", "#fff", 1.8, stroke_opacity="0.26")
        for i in range(4):
            y = 424.5 + 55.4 * i
            d = f"M255,{y:.1f} h6 M1470,{y:.1f} h6" if quiet else f"M243,{y:.1f} h25 M1466,{y:.1f} h25"
            path(d, "#dcdcd6", 3.6 if quiet else 5, stroke_opacity="0.45" if quiet else "0.9")
        if quiet:
            label(1258, 675, "MEMORY SAFE GUARD / AUTO POWER OFF", 11, "#77756b", width=326)
        if not realname.draw(m["logo"], at=(230, 189)):
            label(230, 189, m["name"], 46, m["logo"], family="geo", anchor="start")
    else:
        panel = f"M{x0},{y0} H{x1 - 34} Q{x1},{y0} {x1},{y0 + 34} V{y1 - 30} Q{x1},{y1} {x1 - 30},{y1} H{x0} Z"
        path(panel, "#fff", 7, stroke_opacity="0.30", at=(1.5, 0))
        path(panel, "#000", 3, fill="#171614")
        if m.get("striped"):
            path(" ".join(f"M60,{y} H1597" for y in range(254, 702, 8)), "#3f3b35", 3.2)
            rect((224, 331, 1491, 680), fill="#171614")
        else:
            path(f"M58,299 H{x1 - 2}", m["logo"], 3.6)
        if not realname.draw(m["logo"], at=(160, 204) if m.get("striped") else (172, 238)):
            label(160 if m.get("striped") else 172, 204 if m.get("striped") else 238, m["name"], 46, m["logo"], family="geo",
                  anchor="start")
        rect((x0 + 2, y0 + 2, 50, y1 - 2), fill="#000", fill_opacity="0.35")
        path(f"M54,{y0 + 4} V{y1 - 4}", "#c9c6cc", 10, stroke_opacity="0.75")
    scale(g)
    slogan(m)
    gx0, gy0, gx1, gy1 = g.box
    rect((gx0 - 3, gy0 - 3, gx1 + 3, gy1 + 3), rx=10, fill="#050505", stroke="#3b3a36", stroke_width="1.5")
    kit.glass(g, state, shadow=12)
    rect((gx0, gy0, gx0 + 12, gy1), rx=6, fill="url(#sideShadow)")
    end()


# ---------------------------------------------------------------- the keys
def key(ident, box, scheme, legend, radius=11):
    """A rubber key in its well: a dark gap around the cap, light on the cap's left flank, its foot in the shade."""
    x, y, w, h = (round(v, 1) for v in box)
    face, light, skirt, ink = scheme
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    rect((x - 3, y - 3, x + w + 3, y + h + 4), rx=radius + 3, fill="#fff", fill_opacity="0.10")
    rect((x + 1, y + 2, x + w + 5, y + h + 6), rx=radius, fill="#000", fill_opacity="0.40", filter="url(#soft2)")
    rect((x, y, x + w, y + h), rx=radius, fill="#0c0b0a")
    rect((x + 2, y + 3, x + w - 4, y + h - 2), rx=radius - 1, fill=skirt)
    rect((x + 2.5, y + 3, x + w - 5, y + h - 7), rx=radius - 1, fill=light)
    rect((x + 7, y + 4.5, x + w - 5, y + h - 7), rx=radius - 2, fill=face)
    rect((x + 7, y + 4.5, x + w - 5, y + h - 7), rx=radius - 2, fill="url(#capShade)")
    if legend:
        legend(x + w / 2 + 0.5, y + h / 2 - 1, ink)
    emit("</g>")


def word(text, size, width=None, **kw):
    return lambda x, y, ink: label(x, y, text, size, ink, width=width, **kw)


def parts(p, size, width=None, dy=0, **kw):
    return lambda x, y, ink: line(x, y + dy, p, size, ink, width, **kw)


def narrow(text, width):
    """The tall narrow words of the grey keys."""
    return word(text, 38, width, family="cond", stroke=1.8)


def triangle(dx, dy, size=1.0):
    """A solid triangle to the left or right (dx) or up or down (dy)."""
    d = (f"M{-25 * dx},-19 L{24 * dx},0 L{-25 * dx},19 Z" if dx else f"M-19,{-20 * dy} H19 L0,{20 * dy} Z")
    return lambda x, y, ink: path(d, fill=ink, at=(x, y), scale=size)


def shaft(dy):
    return lambda x, y, ink: path(f"M-3.6,{-20 * dy} H3.6 V{3 * dy} H11 L0,{20 * dy} L-11,{3 * dy} H-3.6 Z", fill=ink, at=(x, y))


def enter(export):
    """The outlined arrow of the enter key, under an (=) on the PC-E220."""
    d = ("M2324,1080 L2350,1046 V1063 H2364 V1010 Q2364,1002 2372,1002 H2386 Q2394,1002 2394,1010 V1097 H2350 V1114 Z"
         if export else
         "M2323,1077 L2350,1041 V1060 H2365 V960 Q2365,952 2373,952 H2385 Q2393,952 2393,960 V1095 H2350 V1113 Z")

    def draw(x, y, ink):
        path(d, ink, 4.6, stroke_linejoin="round")
        if export:
            line(2362, 968, [("(", dict(gap=0.12)), ("=", dict(stretch=1.1, gap=0.12)), (")", {})], 30, ink, 62, weight=700)
    return draw


def letter_keys(m):
    g, export = m["grey"], m.get("export")
    y1, y2, y3, y4 = ROW_Y
    size = (KEY_W, KEY_H)
    key("on", (169, y1, 85, 62), g, narrow("ON", 48))
    for row, x0, y in (("QWERTYUIOP", QX, y1), ("ASDFGHJKL", AX, y2), ("ZXCVBNM", ZX + 2 * PITCH, y3)):
        for i, c in enumerate(row):
            key(c.lower(), (x0 + i * PITCH, y, *size), DARK, word(c, 39, weight=700, stretch=1.02))
    key("bs", (1522, y1, 88, 62), g, narrow("BS", 44))
    key("off", (169, y2, 85, 62), g, narrow("OFF", 66))
    key("ins", (1494, y2, 117, 62), g, narrow("INS", 54))
    left, right = (("cal", "CAL", 64), ("basic", "BASIC", 68)) if export else (("basic", "BASIC", 68), ("text", "TEXT", 66))
    for i, (ident, s, w) in enumerate((left, right)):
        key(ident, (ZX + i * PITCH, y3, *size), m["green"], narrow(s, w))
    key("comma", (ZX + 9 * PITCH, y3, *size), g, comma)
    key("semicolon", (ZX + 10 * PITCH, y3, *size), g, semicolon)
    last = (("del", "DEL", 68), ("const", "CONST", 85)) if export else (("const", "CONST", 85), ("ans", "ANS", 66))
    for (ident, s, w), y in zip(last, (y3, y4)):
        key(ident, (1494, y, 117, 62), g, narrow(s, w))
    key("shift", (170, y4, 144, 62), m["shift"], word("SHIFT", 38, 101, family="cond", stroke=0.8))
    key("caps", (AX, y4, *size), g, narrow("CAPS", 67))
    if export:
        key("ans", (AX + PITCH, y4, *size), g, narrow("ANS", 66))
    else:
        key("kana", (AX + PITCH, y4, *size), g, word("カナ", 36, 66, family="jp", stroke=1.6))
    key("tab", (600, y4, 126, 62), g, narrow("TAB", 60))
    key("spc", (783, y4, 184, 62), DARK, word("SPACE", 38, 154, stroke=1.8))
    down, up = (triangle(0, 1), triangle(0, -1)) if m.get("matrix") else (shaft(1), shaft(-1))
    for ident, i, draw in (("down", 7, down), ("up", 8, up), ("left", 9, triangle(-1, 0)), ("right", 10, triangle(1, 0))):
        key(ident, (ZX + i * PITCH, y4, *size), g, draw)


def comma(x, y, ink):
    path("M0,-18 a9.5,9.5 0 0 1 9.5,9.5 c0,11 -5,19 -14,23 l-2,-4 c5,-3 7,-6 7.5,-10 a9.5,9.5 0 0 1 -1,-18.5 Z", fill=ink,
         at=(x, y + 2))


def semicolon(x, y, ink):
    emit(f'<circle cx="{x}" cy="{y - 13:.1f}" r="6.5" fill="{ink}"/>')
    path("M0,-18 a9.5,9.5 0 0 1 9.5,9.5 c0,11 -5,19 -14,23 l-2,-4 c5,-3 7,-6 7.5,-10 a9.5,9.5 0 0 1 -1,-18.5 Z", fill=ink,
         at=(x, y + 14), scale=0.68)


def function_keys(m):
    export, bold = m.get("export"), dict(weight=700)

    def low(text, width, dy=0.0):
        return parts([(text, {})], 31, width, dy, weight=700)
    pow_ = [italic("y", cap=1.05, gap=0.02), italic("x", cap=0.72, up=0.4)]
    square = parts([italic("x", cap=1.3, gap=0.05), ("2", dict(cap=0.72, up=0.15, weight=700, stretch=1.15))], 34, 54, -2)
    radix = parts([("root", dict(w=1.75))], 31, 54)
    recip = parts([("1/", dict(gap=0.03, **bold)), italic("x", cap=1.35, up=-0.04)], 34, 68)
    brackets = [("lpar", parts([("(", {})], 32, 9, **bold)), ("rpar", parts([(")", {})], 32, 9, **bold))]
    first = ("2ndf", word("2nd F", 36, 64, family="cond", stroke=0.9))
    trig = [("sin", low("sin", 56)), ("cos", low("cos", 69)), ("tan", low("tan", 62))]
    deg = ("deg", parts([(">", dict(w=0.85, gap=0.06)), ("DEG", dict(family="cond", weight=700))], 34, 71))
    mdf = ("mdf", narrow_bold("MDF", 66))
    if export:
        rows = [[first, *trig, ("fse", narrow_bold("FSE", 64)), ("cce", narrow_bold("C·CE", 70))],
                [("hyp", low("hyp", 58, -2)), deg, ("ln", low("ln", 33)), ("log", low("log", 60, -1)), ("recip", recip), mdf],
                [("fact", parts([italic("n", cap=1.45, gap=0.3), ("!", bold)], 34, 58)), ("pow", parts(pow_, 37, 48, -2)),
                 ("sqrt", radix), ("sq", square), *brackets]]
    else:
        fe = parts([("F", dict(gap=0.04, **bold)), ("<>", dict(w=0.8, gap=0.04)), ("E", bold)], 34, 68)
        base = parts([italic("y", cap=0.95, gap=0.02), italic("x", cap=0.72, up=0.45)], 34, 42, -3)

        def raised(x, y, ink):
            base(x - 11, y, ink)
            path("M-8,9 L0,-9 L8,9", ink, 4.2, at=(x + 23, y + 9))
        npr = parts([italic("n", cap=1.05, gap=0.05), ("P", dict(gap=0.02, **bold)), italic("r", cap=1.05)], 34, 70)
        rows = [[first, *trig, ("fe", fe), ("cls", narrow_bold("CLS", 72))],
                [("npr", npr), deg, ("ln", low("ln", 33)), ("log", low("log", 60, -1)), ("recip", recip), mdf],
                [("pi", parts([("pi", dict(w=1.25))], 34)), ("sqrt", radix), ("sq", square), ("pow", raised), *brackets]]
    for y, row in zip(FY, rows):
        for x, (ident, legend) in zip(FX, row):
            scheme = m["shift"] if ident == "2ndf" else m["red"] if ident in ("cls", "cce") else m["fn"]
            key(ident, (x, y, *FN), scheme, legend, 18)


def narrow_bold(text, width):
    return word(text, 36, width, family="cond", weight=700)


def number_keys(m):
    export = m.get("export")
    digit = dict(stretch=1.12, stroke=3.4)

    heavy = {"slash": ("M-21,25 L21,-25", 7.6), "ast": ("M0,-25 V25 M-23,-13 L23,13 M-23,13 L23,-13", 7.6)}

    def signs(*items):
        """Signs of the kit, and the two heavier ones: (name, dx, dy, size)."""
        def draw(x, y, ink):
            for n, dx, dy, s in items:
                if n in heavy:
                    d, w = heavy[n]
                    path(d, ink, round(w * (52 / s) ** 0.4, 2), at=(x + dx, y + dy), scale=round(s / 52, 3))
                else:
                    sign(n, x + dx, y + dy, s, ink)
        return draw

    def plus_minus(x, y, ink):
        path("M-39,-12 H-9 M-24,-27 V3 M-12,22 L13,-21 M8,11 H40", ink, 5.6, at=(x, y))
    div = signs(("div", -11, 0, 52), ("slash", 29, 6, 34)) if export else signs(("slash", 0, 0, 52))
    mul = signs(("times", -12, 0, 50), ("ast", 28, 7, 31)) if export else signs(("ast", 0, 0, 50))
    third = (("sign", plus_minus) if export else
             ("exp", parts([("E", dict(weight=700, gap=0.04)), italic("x", cap=1.1, gap=0.02), ("p", dict(weight=700))], 36, 80))
             if m["exp_key"] else ("eq", signs(("eq", 0, 0, 58))))
    memory = ("rm", word("RM", 42, 80, weight=700)) if export else ("rcm", word("R·CM", 42, 80, family="cond", weight=700))
    mplus = ("mplus", parts([("M", dict(gap=0.1)), ("+", dict(stretch=1.15))], 41, 78, weight=700))
    dot = ("dot", lambda x, y, ink: emit(f'<circle cx="{x}" cy="{y}" r="10" fill="{ink}"/>'))
    rows = [["7", "8", "9", ("div" if export else "slash", div), memory],
            ["4", "5", "6", ("mul", mul), mplus],
            ["1", "2", "3", ("minus", signs(("minus", 0, 0, 57)))], ["0", dot, third, ("plus", signs(("plus", 0, 0, 57)))]]
    for y, row in zip(NY, rows):
        for x, k in zip(NX, row):
            ident, legend = k if isinstance(k, tuple) else (k, word(k, 52, **digit))
            key(ident, (x, y, *NUM), m["memory"] if ident in ("rcm", "rm", "mplus") else DARK, legend, 20)
    key("enter", (NX[4], NY[2], NUM[0], NY[3] + NUM[1] - NY[2]), DARK, enter(export), 20)


# ---------------------------------------------------------------- the picture
def draw(model, state):
    m = MODELS[model]
    g = glass(m)
    grads = "\n".join((
        '<linearGradient id="edgeDark" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#000" stop-opacity="0.45"/>'
        '<stop offset="1" stop-color="#000" stop-opacity="0"/></linearGradient>',
        '<linearGradient id="sideShadow" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#000" stop-opacity="0.35"/>'
        '<stop offset="1" stop-color="#000" stop-opacity="0"/></linearGradient>',
        '<linearGradient id="foot" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#000" stop-opacity="0"/>'
        '<stop offset="1" stop-color="#000" stop-opacity="0.35"/></linearGradient>',
        '<linearGradient id="rollOff" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff" stop-opacity="0"/>'
        '<stop offset="0.22" stop-color="#fff" stop-opacity="0.24"/><stop offset="0.5" stop-color="#000" stop-opacity="0"/>'
        '<stop offset="1" stop-color="#000" stop-opacity="0.45"/></linearGradient>',
        '<linearGradient id="bend" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#000" stop-opacity="0.30"/>'
        '<stop offset="1" stop-color="#000" stop-opacity="0.05"/></linearGradient>',
        '<linearGradient id="bendRight" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#000" stop-opacity="0"/>'
        '<stop offset="1" stop-color="#000" stop-opacity="0.55"/></linearGradient>'))
    x0, y0, x1, y1 = PLATES[m["body"]]
    radius = 44 if m["body"] == 1 else 52
    grads += (f'\n<clipPath id="plateClip"><rect x="{x0}" y="{y0}" width="{x1 - x0}" height="{y1 - y0}" rx="{radius}"/>'
              '</clipPath>')
    kit.defs(g, extra=grads, japanese=KANJI)
    kit.plate(PLATES[m["body"]], m["colour"], radius=radius, brushed=False, edge="#1d1d1c",
              light="#c9c9c4", foot=14)
    relief(m)
    print_text(m)
    display(m, g, state)
    layer("keys")
    letter_keys(m)
    function_keys(m)
    number_keys(m)
    end()
    return kit.Plate((W, H), g)


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
