#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the faceplates of the PC-G850 line: PC-G850, PC-G850S, PC-G850V, PC-G850VS.

One body: dark plastic, a black display panel that runs into the left edge, 6 lines of 24 characters (144 x 48 dots)
between two columns of indicators, a QWERTY block with slanted letters, four rows of function keys and a numeric block.

Geometry: in canvas units, 4.05 to a pixel of a flat scan of a PC-G850V; the keys lie on exact grids. The dot grid is
measured on the scan's lit text, the indicators on its lit and its faintly visible unlit ones; their names and order
are those of the display's figure in the PC-G850V's operation manual.

Photos of the four fronts show one layout. The PC-G850 has no signs for degrees, minutes and seconds above 7, 8, 9 and
writes D.MS; the PC-G850 and PC-G850S are grey with yellower print, the PC-G850VS is blue with orange print.

Layers (bottom to top):
  case          the cover of the bus connector at the left, the body's shadow
  body          the body, its end cap at the right, its highlights
  print-text    printed labels, the frame of PLAY BACK
  display       the panel with its print, the glass, its dots and indicators (off unless lit)
  keys          key caps with their legends, the RESET hole; data-x/y/w/h = the cap

Usage: build_svg_g850.py [--model NAME] [--list] [--text 'line 1|line 2'] [--cursor ROW,COL]
                         [--segments RUN,CAPS,DE,G | all] [--segments-art] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json. The numeric block's ENTER is `enter-num`.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from svgkit import emit, end, layer  # noqa: E402

W, H = 2592, 1256
KANJI = "小文字カナコントラスト"

# ---------------------------------------------------------------- colours
BLUE_GREY = ("#41444b", "#494c54", "#44464e")    # the body, top to bottom
BLUE = ("#403f52", "#494859", "#434255")
GREY = ("#4a4d50", "#525558", "#4b4e51")
ORANGE = "currentColor"     # the shifted functions: the colour of their group, each model's own
WHITE = "#f4f5f5"
PRINT = "#c9ccd0"           # the plate's light print
PANEL = "#37343b"
LCD = ("#6a8169", "#647b68", "#6c856d")
CAPS = {
    #          face       edge       skirt      legend
    "black":  ("#3f4344", "#575b5d", "#1c1c1e", WHITE),
    "slate":  ("#505a65", "#6d7780", "#1f2226", WHITE),
    "steel":  ("#5d7080", "#8494a0", "#23282d", WHITE),
    "teal":   ("#6ba3a6", "#8cbdbe", "#2a4a4c", WHITE),
    "orange": ("#e2ae58", "#efc57e", "#6e5123", WHITE),
    "apricot": ("#e2965c", "#f0b485", "#71442a", WHITE),
    "rose":   ("#c07f88", "#d59aa1", "#5d3b40", WHITE),
}

MODELS = {
    # body, the shifted functions' print, the orange keys, the label of →DMS, the row ° ' " above 7 8 9
    "g850v": dict(name="Calc-U-G850V", body=BLUE_GREY, print="#dda95c", key="orange", dms="DMS", degrees=True),
    "g850vs": dict(name="Calc-U-G850VS", body=BLUE, print="#e39a68", key="apricot", dms="DMS", degrees=True),
    "g850s": dict(name="Calc-U-G850S", body=GREY, print="#d6b45a", key="orange", dms="DMS", degrees=True),
    "g850": dict(name="Calc-U-G850", body=GREY, print="#d6b45a", key="orange", dms="D.MS", degrees=False),
}

# ---------------------------------------------------------------- the display
GLASS = (162, 213, 1480, 597)
DOTS = (304.4, 243.0)
PITCH = (7.10, 7.17)
RIGHT_X, ROW_Y, ROW, INK_H = 1337, 246, 35.4, 25.5       # the right column of indicators: rows of words
RIGHT = [{"RUN": (0, 57), "PRO": (60, 116)}, {"TEXT": (0, 73)}, {"CASL": (0, 73)}, {"STAT": (0, 72)},
         {"2ndF": (0, 67), "M": (81, 109)}, {"CAPS": (0, 77)}, {"KANA": (0, 54), "SMALL": (74, 97)},
         {"DE": (0, 36), "G": (39.5, 56), "RAD": (59, 116)}, {"CONST": (0, 96)}, {"PRINT": (0, 93)}]


def glass():
    marks = {"BUSY": kit.Mark((201, 519, 274, 545)), "BATT": kit.Mark((201, 553, 282, 582), "inverted")}
    for i, row in enumerate(RIGHT):
        y = ROW_Y + i * ROW
        for name, (a, b) in row.items():
            kind, text = {"M": ("inverted", "M"), "KANA": ("kana", "カナ"), "SMALL": ("small", None)}.get(name, ("word", None))
            grow = 2.5 if kind == "inverted" else 0
            marks[name] = kit.Mark((RIGHT_X + a, y - grow, RIGHT_X + b, y + INK_H + grow), kind, text, weight=400
                                   if kind == "word" else 700)
    return kit.Glass(GLASS, DOTS, PITCH, (6.6, 6.7), 24, 6, cell_pitch=(6, 8), matrix=(144, 48), marks=marks,
                     colours=LCD, ink="#20281f", dot_opacity=0.85, mark_opacity=0.85, radius=2, cursor_row=7)


def display(g, state, model):
    layer("display")
    # The panel: open to the left edge, a light bevel around it.
    kit.path("M24,86 H1530 Q1588,88 1588,146 V612 Q1588,676 1524,678 H24 Z", "#17161a", 10, PANEL)
    kit.path("M44,82 H1532 Q1593,84 1593,146 V612", "#77757c", 4)
    kit.path("M34,670 H1520 Q1580,668 1581,608", "#5a585f", 2.5)
    if not realname.draw("#e9ecec", at=(172, 173)):
        kit.label(172, 173, model["name"], 44, "#e9ecec", "geo", anchor="start", stretch=1.12)
    kit.label(1281, 127.5, "GRAPHIC", 41, "#d5dbd9", "geo", width=362, stroke=2)
    kit.label(1280, 177.5, "C-LANGUAGE", 32, "#d5dbd9", "geo", width=283)
    for i in range(6):
        y = 267 + 58.2 * i
        kit.path(f"M103,{y:.1f} H143 M1489,{y - 1:.1f} H1529", "#eef1f1", 6, stroke_linecap="round")
    for i in range(24):
        x = 319 + 43.15 * i
        if i % 5:
            emit(f'<circle cx="{x:.1f}" cy="644" r="5" fill="#e4e7e7"/>')
        else:
            kit.label(x, 639, str(i), 21, "#e4e7e7", stroke=1)
    x0, y0, x1, y1 = g.box
    kit.rect((x0 - 5, y0 - 5, x1 + 5, y1 + 7), rx=4, fill="#1b1d1c")
    kit.glass(g, state)
    # The dot area is a shade darker than the glass around it.
    kit.rect((DOTS[0] - 2, DOTS[1] - 2, DOTS[0] + 144 * PITCH[0] + 2, DOTS[1] + 48 * PITCH[1] + 2), fill="#3c5660",
             fill_opacity="0.10")
    end()


# ---------------------------------------------------------------- the body
OUTLINE = ("M26,96 Q24,8 112,8 H2492 Q2560,8 2570,78 C2584,180 2589,330 2589,560 C2589,800 2584,1000 2574,1130 "
           "Q2562,1250 2470,1250 H128 Q52,1250 40,1170 C28,1060 22,900 22,560 Z")


def body(colours):
    layer("case")
    kit.rect((3, 268, 60, 986), rx=16, fill="#2c2b30")
    kit.rect((6, 272, 60, 982), rx=14, fill="none", stroke="#4b4a50", stroke_width="2")
    kit.path(OUTLINE, "#121214", 6, "#121214")
    end()
    layer("body")
    kit.path(OUTLINE, fill="url(#bodyGrad)", id="plate")
    kit.path("M104,22 H2443", "#1d1b20", 14, opacity="0.75")
    kit.path("M104,34 H2443", "#ffffff", 3, opacity="0.06")
    kit.path("M96,1239 H2440", "#8a8790", 5, opacity="0.75")
    # The end cap that holds the port, in three pieces.
    kit.path("M2443,12 C2458,90 2466,200 2468,300 V960 C2466,1080 2456,1180 2441,1248 H2470 Q2562,1250 2574,1130 "
             "C2584,1000 2589,800 2589,560 C2589,330 2584,180 2570,78 Q2560,8 2492,8 Z", fill="#000000", fill_opacity="0.12")
    kit.path("M2443,12 C2458,90 2466,200 2468,300 V960 C2466,1080 2456,1180 2441,1248", "#17171a", 5)
    kit.path("M2449,14 C2464,90 2472,200 2474,300 V960 C2472,1080 2462,1180 2447,1248", "#6b6d74", 1.5)
    kit.path("M2468,407 H2588 M2464,1104 H2578", "#17171a", 6)
    kit.path("M2472,413 H2588 M2466,1099 H2578", "#686a70", 2)
    end()


# ---------------------------------------------------------------- keys and labels
QX, QY, QP, KEY = 194, (733.5, 850, 973, 1091), 130.2, (91.5, 66)     # the QWERTY block's rows
R2X, R3X = 227.6, 292.5                                               # the second and the third row begin here
FX, FY, FP, FKEY = 1653, (169, 301, 421.5, 542), 131.9, (96, 64.5)    # the function keys
FDX = (0, 3, 5, 6, 7, 7)                                              # their legends, off the middle
NX, NY, NP, NKEY = 1653, (660, 797.5, 935, 1070.5), 159.6, (118, 88)  # the numeric block
COND = dict(family="cond")
MATH = dict(family="math", weight=700)
WIDE = {**MATH, "stretch": 1.35}


def text(s, cap, width=None, **kw):
    return lambda x, y, ink: kit.label(x, y, s, cap, ink, width=width, **kw)


def slanted(s, cap, stroke):
    """A slanted letter or digit, the middle of its ink on the cap's middle."""
    def legend(x, y, ink):
        emit(f'<g transform="translate({x:.2f} {y:.2f}) skewX(-11.5)">')
        kit.label(0, 0, s, cap, ink, stroke=stroke)
        emit("</g>")
    return legend


def letter(c):
    return slanted(c, 47, 1.6)


def orange(x, y, s, cap=25, width=None, **kw):
    kit.label(x, y, s, cap, ORANGE, width=width, **({"stroke": 0.8} | kw))


def arrow(x, y, w, colour, t=4.5):
    """A short arrow to the right, `w` wide, around (x, y)."""
    a = x + w / 2
    kit.path(f"M{x - w / 2:.1f},{y:.1f} H{a - 6:.1f}", colour, t)
    kit.path(f"M{a:.1f},{y:.1f} l-12,-9 v18 Z", fill=colour)


def both(x, y, w, colour, t=4.5):
    """A short arrow both ways."""
    kit.path(f"M{x - w / 2 + 6:.1f},{y:.1f} H{x + w / 2 - 6:.1f}", colour, t)
    kit.path(f"M{x + w / 2:.1f},{y:.1f} l-11,-9 v18 Z M{x - w / 2:.1f},{y:.1f} l11,-9 v18 Z", fill=colour)


def p_np(x, y):
    orange(x - 43, y, "P", width=18, weight=700)
    both(x - 15, y, 34, ORANGE)
    orange(x + 26, y, "NP", width=48, weight=700)


def boxed(x0, y0, x1, y1, colour, mark):
    """The small frame of a character cell and the sign at its place in it."""
    if mark == "comma":
        kit.path(f"M{x0 + 1},{y1 - 9} V{y0} H{x1} V{y1} H{x0 + 11} M{x0},{y1 - 7} l5,7", colour, 4)
        return
    kit.path(f"M{x0},{y0} H{x1} V{y1} H{x0} Z", colour, 4)
    xm, ym = (x0 + x1) / 2, (y0 + y1) / 2
    if mark == "quote":
        kit.path(f"M{xm},{y0} V{y0 + 11}", colour, 4)
    elif mark == "under":
        kit.path(f"M{x0 - 2},{y1 - 4} H{x1 + 2}", colour, 6)
    else:
        kit.path(f"M{xm if mark == 'middle' else x0},{ym if mark == 'middle' else y1} h0.01", colour,
                 7 if mark == "middle" else 12, stroke_linecap="round")


def triangle(d):
    """The arrow keys' solid triangles."""
    return {"left": "M25,-21 V21 L-24,0 Z", "right": "M-24,-21 V21 L25,0 Z", "up": "M-22,20 H22 L0,-20 Z",
            "down": "M-22,-18 H22 L0,22 Z"}[d]


def print_text(m):
    layer("print-text")
    emit(f'<g color="{m["print"]}">')
    # Above the function keys.
    c = [FX + FKEY[0] / 2 - 4 + FP * i for i in range(6)]
    orange(c[0] - 1, 138, "ASMBL", width=119, stroke=0)
    orange(c[1] - 2, 138, "C", stroke=0)
    kit.label(c[3], 136, "コントラスト", 26, ORANGE, "jp", width=126, stroke=0.6)
    kit.label(2357, 140, "BREAK", 25, PRINT, width=118)
    for i, (s, w) in enumerate((("sin", 60), ("cos", 73), ("tan", 64))):
        x = c[1 + i] + 1
        orange(x - 17, 273, s, 27, w, weight=700, stroke=0)
        orange(x + w / 2 - 17 + 20, 264, "−1", 18, 29, weight=700, stroke=0)
    orange(c[4], 270, "DIGIT", 26, 94, stroke=0)
    orange(c[5], 270, "CA", 26, 50, stroke=0)
    kit.words(c[0], 393, [("n", WIDE), ("C", dict(weight=700, stretch=1.2)), ("r", WIDE)], 28, ORANGE, gap=0.08)
    arrow(1779, 393, 23, ORANGE)
    orange(1844, 393, m["dms"], 25, 97, stroke=0)
    kit.words(c[2] + 2, 394, [("e", {**WIDE, "cap": 1.15}), ("x", {**WIDE, "cap": 0.8, "up": 0.38})], 28, ORANGE)
    kit.words(c[3] + 1, 394, [("10", dict(weight=700, stretch=1.15)), ("x", {**WIDE, "cap": 0.8, "up": 0.38})], 26, ORANGE)
    kit.words(c[4], 392, [("n", {**WIDE, "cap": 1.2}), ("!", dict(weight=700))], 26, ORANGE, gap=0.4)
    orange(c[5] + 1, 390, "STAT", 25, 87, stroke=0)
    orange(c[0] - 1, 514, "RND", 25, 77, stroke=0)
    root(1832, 511, 67, 25, ORANGE, "3")
    kit.words(c[2] + 3, 512, [("x", {**WIDE, "cap": 1.25}), ("3", dict(weight=700, stretch=1.2, cap=0.72, up=0.3))], 24, ORANGE)
    arrow(2069, 511, 23, ORANGE)
    kit.words(2115, 511, [("r", {**WIDE, "cap": 1.2}), ("θ", dict(weight=700, stretch=1.2))], 25, ORANGE)
    arrow(2195, 507, 23, ORANGE)
    kit.words(2240, 509, [("x", {**WIDE, "cap": 1.2}), ("y", {**WIDE, "cap": 1.2})], 25, ORANGE, gap=0.05)
    orange(2360, 511, "BASE-n", 25, 126, stroke=0)
    kit.path("M2294,628 V603 H2306 M2406,625 H2418 V601", PRINT, 4)
    # Above the numeric block.
    if m["degrees"]:
        emit(f'<circle cx="1711" cy="636.5" r="7" fill="none" stroke="{ORANGE}" stroke-width="3.6"/>')
        kit.path("M1875,628 l-7,16 M2025,629 l-6,15 M2039,629 l-6,15", ORANGE, 4)
    orange(2330, 775, "M", 26, 31, weight=700)
    kit.path("M2351,776 H2376", ORANGE, 5)
    p_np(2349, 912)
    orange(2170, 912, "(", 24, weight=700)
    orange(2212, 912, ")", 24, weight=700)
    kit.path("M2179,913 H2203", ORANGE, 5)
    orange(1870.6, 1049, "DRG", 26, 80, stroke=0)
    exp_label(2031, 1046, ORANGE, 27, 68)
    boxed(1943, 1158, 1962, 1180, PRINT, "period")
    boxed(2261, 1158, 2280, 1180, PRINT, "middle")
    # Above the letters.
    for i, s in enumerate(("!", '"', "#", "$", "%", "&", None, "<", ">", "@")):
        x = QX + 46 + QP * i
        if s:
            orange(x, 711, s, 25, stretch=1.35 if s in '"#<>' else 1)
    boxed(1012, 699, 1032, 723, ORANGE, "quote")
    for i, s in enumerate(("[", "]", "{", "}", "¥", "¦", "~", None, "=", ":")):
        x = R2X + 46.5 + QP * i
        if s:
            orange(x, 831, s, 25, **({"stretch": 1.8} if s in "~=" else {}))
    boxed(1175, 811, 1194, 841, ORANGE, "under")
    p_np(1553, 830)
    kit.label(129.5, 831, "小文字", 24, PRINT, "jp", width=91)
    for i, (s, w) in enumerate((("INPUT", 105), ("PRINT", 106), ("CONT", 101), ("RUN", 78), ("LIST", 73), ("SAVE", 91),
                                ("LOAD", 94))):
        orange(R3X + 46 + QP * i, 952, s, 25, w, stroke=0)
    orange(1248.5, 947, "?", 25)
    orange(1118, 1071, "DEL", 25, 67, stroke=0)
    kit.path("M308,1079 H337", ORANGE, 6)
    kit.label(191.5, 1076, "RESET", 25, "#a9acb1", width=118)
    boxed(1302, 1041, 1322, 1062, PRINT, "comma")
    # The frame around the cursor keys.
    kit.path("M1190,1076 H1308 Q1314,1076 1314,1082 V1172 Q1314,1178 1320,1178 H1436 Q1442,1178 1442,1172 V1082 "
             "Q1442,1076 1448,1076 H1564 Q1571,1076 1571,1083 V1219 Q1571,1226 1564,1226 H1192 Q1185,1226 1185,1219 V1083 "
             "Q1185,1076 1192,1076 Z", PRINT, 5)
    kit.label(1379, 1202, "PLAY BACK", 25, PRINT, width=197)
    emit("</g>")
    end()


def root(x, y, w, h, colour, index=None):
    """A root sign `w` wide over its index; around (x, y)."""
    x0 = x - w / 2
    if index:
        kit.label(x0 + 8, y - 1, index, 0.72 * h, colour, weight=700)
        x0 += 0.27 * w
    k = h / 25
    kit.path(f"M{x0:.1f},{y + 2 * k:.1f} l{5 * k:.1f},{-3 * k:.1f} l{8 * k:.1f},{14 * k:.1f} l{11 * k:.1f},{-24 * k:.1f} "
             f"H{x + w / 2:.1f}", colour, 4 * k)


def exp_label(x, y, colour, cap, width):
    """Exp: a double-struck E, a mathematical x, a plain p."""
    k = width / 68
    kit.label(x - 34 * k, y, "E", cap, colour, weight=700, anchor="start", width=25 * k, stroke=1.5 * k)
    kit.path(f"M{x - 27.5 * k:.1f},{y - cap / 2 + 2:.1f} V{y + cap / 2 - 2:.1f}", "#00000066", 1.6 * k)
    kit.label(x + 4 * k, y + 1, "x", cap * 1.15, colour, "math", 700, width=23 * k)
    kit.label(x + 26 * k, y + 1, "p", cap, colour, width=16 * k, stroke=1.2 * k)


def words_key(*parts, cap=34, dy=0, gap=0.08):
    return lambda x, y, ink: kit.words(x, y + dy, list(parts), cap, ink, gap=gap)


def cap(ident, x, y, w, h, scheme, legend=None, dy=0, dx=0):
    """A flat rubber cap with a light rim in the shadow of its hole; the legend `dx`, `dy` off its middle."""
    face, edge, skirt, ink = CAPS[scheme]
    x, y, w, h = round(x, 1), round(y, 1), round(w, 1), round(h, 1)
    box = lambda l, t, r, b: (x + l, y + t, x + w - r, y + h - b)  # noqa: E731
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    kit.rect(box(-4, -5, -4, -5), rx=16, fill="#000", fill_opacity="0.6", filter="url(#soft2)")
    kit.rect(box(0, 0, 0, 0), rx=13, fill=skirt)
    kit.rect(box(1.5, 1, 1.5, 4), rx=12, fill=edge)
    kit.rect(box(3.5, 4.5, 3.5, 6.5), rx=10, fill=face)
    if legend:
        legend(x + w / 2 + dx, y + h / 2 - 1.5 + dy, ink)
    emit("</g>")

def keys(m):
    layer("keys")
    w, h = KEY
    for i, c in enumerate("QWERTYUIOP"):
        cap(c.lower(), QX + QP * i, QY[0], w, h, "black", letter(c), 1)
    for i, c in enumerate("ASDFGHJKL"):
        cap(c.lower(), R2X + QP * i, QY[1], w, h, "black", letter(c), 1)
    for i, c in enumerate("ZXCVBNM"):
        cap(c.lower(), R3X + QP * i, QY[2], w, h, "black", letter(c), 1)
    cap("tab", 64, QY[0], 91, h, "steel", text("TAB", 38, 68, **COND, stroke=1.4), dx=-4)
    cap("bs", 1497, QY[0], 100, h, "steel", text("BS", 38, 50, **COND, stroke=1.4))
    cap("caps", 64, QY[1], 124, h, "steel", text("CAPS", 38, 88, **COND, stroke=1.4), dx=-4)
    cap("semicolon", 1400, QY[1], w, h, "steel",
        lambda x, y, ink: kit.path("M0,-13 h0.01 M0,11 q1,8 -5,13", ink, 10, at=(x, y - 1), stroke_linecap="round"))
    cap("shift", 64, QY[2], 187, h, m["key"], text("SHIFT", 38, 110, **COND, stroke=1.6), dx=-4)
    cap("comma", 1204.5, QY[2], w, h, "steel",
        lambda x, y, ink: kit.path("M-3,-15 a10,10 0 1 0 5,19 q-2,7 -9,9 l2,5 q16,-6 16,-22 a11,11 0 0 0 -14,-11 Z",
                                   fill=ink, at=(x, y)))
    cap("kana", 258, QY[3], 125, h, "steel", text("カナ", 38, 66, family="jp", stroke=1.6), dx=-4)
    cap("spc", 423, QY[3], 607, h, "black")
    cap("ins", R3X + 6 * QP, QY[3], w, h, "steel", text("INS", 38, 64, **COND, stroke=1.4))
    for ident, x, y, s in (("up", 1333.5, 2, "steel"), ("left", 1204.5, 3, "steel"), ("down", 1333.5, 3, "steel"),
                           ("right", 1462.5, 3, "steel")):
        cap(ident, x, QY[y], w, h, s, lambda a, b, ink, d=ident: kit.path(triangle(d), fill=ink, at=(a, b)))
    enter_l()
    function_keys(m["key"])
    number_keys()
    emit('<g id="reset-hole">')
    emit('<circle cx="188" cy="1125" r="29" fill="#141416"/><circle cx="190" cy="1131" r="19" fill="#2f3034"/>')
    kit.path("M160,1132 a29,29 0 0 0 56,0", "#6b6d74", 2)
    emit("</g>")
    end()


def enter_l():
    """The L-shaped ENTER of the QWERTY block: its rectangle is that of the whole L."""
    x0, y0, x1, y1, xs, ys = 1464, 862, 1597, 1038, 1534, 973
    face, edge, skirt, ink = CAPS["steel"]
    ell = (lambda e: f"M{xs + e + 11},{y0 + e} H{x1 - e - 11} q11,0 11,11 V{y1 - e - 11} q0,11 -11,11 H{x0 + e + 11} "
                     f"q-11,0 -11,-11 V{ys + e + 11} q0,-11 11,-11 H{xs + e - 5} q5,0 5,-5 V{y0 + e + 11} q0,-11 11,-11 Z")
    emit(f'<g id="key-enter" class="key" data-x="{x0}" data-y="{y0}" data-w="{x1 - x0}" data-h="{y1 - y0}">')
    kit.path(ell(-2), "#000", 6, "#000", opacity="0.55", filter="url(#soft2)", at=(1, 2))
    kit.path(ell(0), skirt, 3, skirt)
    kit.path(ell(1.5), fill=edge)
    kit.path(ell(4), fill=face)
    kit.path("M1562,892 H1585 V1008 H1556 V1019 L1530,991 L1556,962 V978 H1562 Z", ink, 5, stroke_linejoin="round")
    emit("</g>")


def function_keys(orange_key):
    m, b = MATH, dict(weight=700)
    x_sq = words_key(("x", {**m, "cap": 1.3}), ("2", {**b, "cap": 0.8, "up": 0.25}), cap=30)
    rows = [
        [("basic", "teal", text("BASIC", 38, 68, **COND, stroke=2)), ("text", "teal", text("TEXT", 38, 72, **COND, stroke=2)),
         ("const", "slate", text("CONST", 38, 75, **COND, stroke=1.8)), ("ans", "slate", text("ANS", 38, 67, **COND, stroke=1.4)),
         ("off", "slate", text("OFF", 38, 68, **COND, stroke=1.4)), ("brk", "slate", text("ON", 38, 52, **COND, stroke=1.4))],
        [("2ndf", orange_key, text("2nd F", 36, 68, family="cond", weight=700)), ("sin", "slate", text("sin", 33, 58, **b)),
         ("cos", "slate", text("cos", 33, 72, **b)), ("tan", "slate", text("tan", 33, 64, **b)), ("fe", "slate", fe),
         ("cls", "rose", text("CLS", 34, 71, **b))],
        [("npr", "slate", words_key(("n", {**m, "cap": 1.15}), ("P", b), ("r", {**m, "cap": 1.15}), cap=31)),
         ("deg", "slate", to_deg), ("ln", "slate", text("ln", 33, 37, **b)), ("log", "slate", text("log", 33, 65, **b)),
         ("reci", "slate", words_key(("1/", b), ("x", {**m, "cap": 1.25}), cap=33)),
         ("mdf", "slate", text("MDF", 36, 68, family="cond", weight=700))],
        [("pi", "slate", pi), ("sqrt", "slate", lambda x, y, ink: root(x + 2, y - 2, 56, 30, ink)), ("sq", "slate", x_sq),
         ("yx", "slate", yx), ("lpar", "slate", text("(", 32, **b)), ("rpar", "slate", text(")", 32, **b))],
    ]
    w, h = FKEY
    # The frame that joins OFF and ON.
    kit.path(f"M{FX + FP * 4 - 6:.0f},{FY[0] - 7} H{FX + FP * 5 + w + 4:.0f} V{FY[0] + h + 6} H{FX + FP * 4 - 6:.0f} Z",
             "#1c1c1f", 5, "#00000018", stroke_linejoin="round", opacity="0.6")
    for r, row in enumerate(rows):
        for i, (ident, scheme, legend) in enumerate(row):
            cap(ident, FX + FP * i, FY[r], w, h, scheme, legend, 1, 0 if ident in ("off", "brk") else FDX[i])


def fe(x, y, ink):
    kit.label(x - 28, y, "F", 34, ink, weight=700, width=17)
    both(x - 1, y, 30, ink)
    kit.label(x + 27, y, "E", 34, ink, weight=700, width=20)


def to_deg(x, y, ink):
    arrow(x - 26, y, 21, ink, 6)
    kit.label(x + 12, y, "DEG", 34, ink, "cond", 700, width=49)


def pi(x, y, ink, size=1):
    kit.path("M-18,-8 Q-14,-15 -7,-15 H20 M-6,-14 Q-6,8 -15,15 M9,-14 Q6,8 9,12 Q12,17 18,11", ink, 6, at=(x, y), scale=size)


def yx(x, y, ink):
    kit.words(x - 12, y - 4, [("y", {**MATH, "cap": 1.15}), ("x", {**MATH, "cap": 0.75, "up": 0.35})], 32, ink, gap=0.03)
    kit.path("M-10,9 L0,-8 L10,9", ink, 5, at=(x + 24, y + 11))


def number_keys():
    w, h = NKEY
    digit = lambda c: slanted(c, 57, 1.6)  # noqa: E731
    sign = lambda n, s: (lambda x, y, ink: kit.sign(n, x, y, s, ink))  # noqa: E731
    slash = lambda x, y, ink: kit.path("M-17,23 L17,-23", ink, 9, at=(x, y))  # noqa: E731
    equals = lambda x, y, ink: kit.path("M-26,-13 H26 M-26,13 H26", ink, 8, at=(x, y))  # noqa: E731
    rows = [[("7", digit("7")), ("8", digit("8")), ("9", digit("9")), ("div", slash),
             ("rcm", text("R·CM", 45, 80, family="cond", weight=700))],
            [("4", digit("4")), ("5", digit("5")), ("6", digit("6")), ("mul", sign("ast", 46)), ("mplus", m_plus)],
            [("1", digit("1")), ("2", digit("2")), ("3", digit("3")), ("minus", sign("minus", 53)), ("enter-num", None)],
            [("0", digit("0")), ("dot", sign("dot", 82)), ("eq", equals), ("plus", sign("plus", 53))]]
    for r, row in enumerate(rows):
        for i, (ident, legend) in enumerate(row):
            tall = ident == "enter-num"
            cap(ident, NX + NP * i, NY[r], w, NY[3] + h - NY[2] if tall else h, "black", enter_arrow if tall else legend, -1, 5)


def m_plus(x, y, ink):
    kit.label(x - 22, y, "M", 38, ink, weight=700, width=38)
    kit.path("M-19,0 H19 M0,-19 V19", ink, 8, at=(x + 23, y))


def enter_arrow(x, y, ink):
    kit.path("M2359,968 H2385 V1107 H2343 V1123 L2318,1089 L2343,1056 V1074 H2359 Z", ink, 5, stroke_linejoin="round")


def draw(model, state):
    m = MODELS[model]
    g = glass()
    kit.defs(g, extra=kit.gradient("bodyGrad", m["body"]), japanese=KANJI)
    body(m["body"])
    print_text(m)
    display(g, state, m)
    keys(m)
    return kit.Plate((W, H), g)


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
