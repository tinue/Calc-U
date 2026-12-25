#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-2500 faceplate, and of the PC-2500S.

The PC-2500 is a notebook with a built-in four-colour plotter: on the left the plotter's lid with the window of the paper
roll and that of the pen carriage (at rest, on the left), on the right the display and under it a panel of ten small
keys and three slide switches, in front a typewriter's keyboard with a numeric block. Its glass has the PC-1350's 150 x 32
dots, its indicators in a row above them. The PC-2500S carries the Japanese keyboard and panel of the service manual:
kana, a key カナ beside CAPS, the switches' names in Japanese.

Geometry: measured in the pixels of a flat scan of an export PC-2500, 640 wide, and scaled by 4.05. Rows and columns of keys
lie on exact grids. The dots' pitch comes from two lines of lit text and agrees with the service manual's 0.68 mm. CAPS
and RUN are measured lit, the other indicators placed between them by the figures of the two manuals. The kana are those
of the ROM's key tables for the Japanese model (KEYTAB_KANA, KEYTAB_KANA_SH), placed as in the service manual's figure.

Layers (bottom to top):
  case          (empty: the body fills the picture)
  body          the cream body
  print-areas   (empty)
  lighting      its shading and edge
  shell         the plotter's lid, its windows and grip, the edges between the parts of the body
  panel         the panel of the small keys: its ground, coloured fields, rules and labels, the LOW BATTERY lamp
  print-text    printed labels of the lid, badge
  display       bezel, window, LCD background, dots, indicators (off unless lit)
  switch-*      the slide switches PRINT, REMOTE and POWER
  keys          key caps and legends; data-x/y/w/h = the cap

Usage: build_svg_2500.py [--model 2500|2500jp|2500s] [--text 'line 1|line 2'] [--cursor ROW,COL] [--segments CAPS,RUN | all]
                         [--switch print=off|on] [--switch remote=off|on] [--switch power=on|off] [--segments-art]
                         [--list] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json (platekit.py: run). Without --text, --cursor and
--segments the LCD is off: the faceplate.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from svgkit import emit, end, layer  # noqa: E402

KANJI = "ァィゥェォッャュョプバ電源"

MODELS = {"2500": dict(name="Calc-U-2500", japanese=False), "2500jp": dict(name="Calc-U-2500", japanese=True),
          "2500s": dict(name="Calc-U-2500S", japanese=True)}

K = 4.05                    # canvas units to a pixel of the scan
W, H = 2592, 1818

# ---------------------------------------------------------------- colours
BODY = "#e9e5d9"
SHADE = "#8d877a"           # edges and grooves of the body
BEZEL = ("#77776f", "#686459", "#66625a")
RULE = "#c9c4b6"            # the window's fine frame
PANEL = "#e6e3dc"
TAUPE = "#8f897c"           # the strip behind the switches' names
BLUE, TEAL, GREY = "#6478ad", "#38807f", "#9aa7b1"   # the fields around the small keys
CYAN = "#2f7f93"            # the business software's words
PRINT = "#4a433d"
PRINT_BLUE = "#3a6599"      # numeric block
CAPS = {
    #         face       light      skirt      legend
    "cream": ("#eae7da", "#f6f4ea", "#bdb8aa", PRINT),
    "grey":  ("#a9a69b", "#bcb9ae", "#7d7a70", "#3f3a36"),
    "num":   ("#bfbcb1", "#cfccc2", "#8f8c82", PRINT_BLUE),
    "small": ("#74766f", "#8d8f88", "#45463f", "#1f1e1c"),
    "red":   ("#ee7f78", "#f7a49c", "#a8504a", "#ffffff"),
}

# ---------------------------------------------------------------- geometry (scan pixels)
# Key caps: the typewriter block 30 x 30 every 41, its rows every 40.8, each row with its own left end; the numeric
# block 25.8 x 25.8 every 36.6.
KW, KP, ROWS_Y = 30, 41, [239.5 + 40.8 * r for r in range(5)]
LEFT = (17.3, 38.3, 48, 68.3)
NUM_X, NUM_Y, NW = [488 + 36.6 * c for c in range(4)], [241.2 + 40.75 * r for r in range(5)], 25.8
# The panel's fields and small keys
FIELD_X, FIELD_W = [384.4, 430, 475, 520.5, 565.8], 43.8
FIELD_Y, FIELD_H = (173.4, 199.2), 24.4
SMALL_X, SMALL_Y, SMALL_W, SMALL_H = [388.8, 434, 479.6, 524.8, 570.2], (181.3, 207.2), 35.2, 12.8
GLASS = (361.5, 32, 590, 101.5)
PITCH = 1.4715
DOTS = (365.6, 51.1)        # text begins at column 6: the H of the scan's text at 374.4

ROWS = [   # ids of the typewriter block; `None` after the letters: the rows of two legends
    ["1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "minus", "eq", "quote", "lbracket"],
    list("qwertyuiop") + ["slash"],
    list("asdfghjkl") + ["semicolon"],
    list("zxcvbnm") + ["comma", "dot"],
]
# Two legends, upper and lower; the letters have one.
EXPORT = {"1": "!1", "2": "@2", "3": "#3", "4": "$4", "5": "%5", "6": "^6", "7": "&7", "8": "*8", "9": "(9", "0": ")0",
          "minus": "_-", "eq": "+=", "quote": "\"'", "lbracket": "][", "slash": "?/", "semicolon": ":;",
          "comma": "<,", "dot": ">."}
JAPAN = {**EXPORT, "2": '"2', "6": "&6", "7": "'7", "8": "(8", "9": ")9", "0": "_0", "minus": "=-", "eq": "?/",
         "quote": " ^", "lbracket": " ¥", "slash": "*:", "semicolon": "+;"}
# The Japanese keys at the export model's places have their own names.
JAPAN_IDS = {"eq": "slash", "quote": "caret", "lbracket": "yen", "slash": "colon"}
# kana, and the kana with SHIFT
KANA = [["ヌ", "フ", "アァ", "ウゥ", "エェ", "オォ", "ヤャ", "ユュ", "ヨョ", "ワヲ", "ホ", "メ・", "ヘ゜", "ロー"],
        ["タ", "テ", "イィ", "ス", "カ", "ン", "ナ", "ニ", "ラ", "セム", "ケ゛"],
        ["チ", "ト", "シ", "ハ", "キ", "ク", "マ", "ノ", "リ「", "レ」"],
        ["ツッ", "サ", "ソ", "ヒ", "コ", "ミ", "モ", "ネ、", "ル。"]]
NUM = [["del", "ins", "div", "mul", "plus"], ["7", "8", "9"], ["4", "5", "6"], ["1", "2", "3"], ["0", "dot-num", "minus-num"]]


def u(*v):
    """Scan pixels to canvas units."""
    return tuple(x * K for x in v)


def box(x, y, w, h):
    return u(x, y, x + w, y + h)


def line(points, colour, width, **kw):
    kit.path("M" + " L".join(f"{x * K:.2f},{y * K:.2f}" for x, y in points), colour, width, **kw)


def text(x, y, s, cap, colour, **kw):
    kit.label(x * K, y * K, s, cap * K, colour, **kw)


# ---------------------------------------------------------------- the glass
def make_glass():
    def word(x0, x1):
        return kit.Mark(u(x0, 39.6, x1, 44.6), weight=400)
    marks = {"BUSY": word(385.4, 398.9), "CAPS": word(420.5, 436),
             "KANA": kit.Mark(u(453.9, 39.3, 463.3, 44.9), "kana", "カナ"),
             "DEF": word(484.2, 495), "RUN": word(515, 528), "PRO": word(543.5, 556)}
    p = PITCH * K
    return kit.Glass(u(*GLASS), u(*DOTS), (p, p), (0.88 * p, 0.88 * p), 24, 4, cell_pitch=(6, 8), matrix=(150, 32),
                     text_origin=(6, 0), marks=marks, cursor_row=7)


# ---------------------------------------------------------------- the body
def shell():
    layer("shell")
    # the hump of the lid and the display, a step above the keyboard: its foot casts a shadow
    kit.path("M13,1.6 H11 A9.6,9.6 0 0 0 1.3,11 V142.5 H13 Z", None, fill="url(#hump)", scale=K)
    kit.rect(u(330, 141.5, 638.5, 143.5), fill="#fffdf5")
    kit.rect(u(330, 143.5, 638.5, 147.5), fill="url(#stepShade)")
    line([(0.8, 143), (45, 143)], SHADE, 3)
    line([(308.5, 143), (330, 143)], SHADE, 2, stroke_opacity=0.6)
    # the lid's outline
    line([(13, 1.5), (13, 228.4), (329.7, 228.4), (329.7, 1.5)], SHADE, 3, stroke_opacity=0.8)
    line([(14, 1.5), (14, 227.6)], "#fffef8", 3)
    line([(13, 229.2), (329, 229.2)], "#fffef8", 2)
    # grip and OPEN, raised in the plastic
    for i in range(11):
        line([(14, 146 + 4 * i), (44.5, 146 + 4 * i)], "#cfcabc", 2)
        line([(14, 146.6 + 4 * i), (44.5, 146.6 + 4 * i)], "#faf8ef", 2)
    for dx, colour in ((0.35, "#b9b3a4"), (0, "#fbf9f1")):
        kit.path("M25,127.5 L28.6,122.7 L32.2,127.5 Z", None, fill=colour, at=(dx * K, dx * K), scale=K)
        text(29 + dx, 132.6 + dx, "OPEN", 4.6, colour, width=17 * K)
    # window of the paper roll: the roll's shaft, its bearing, the pale plate under it
    x0, y0, x1, y1 = 45.5, 14.5, 127.8, 96.2
    kit.rect(u(x0, y0, x1, y1), fill="#3b312f")
    kit.rect(u(x0, 70.6, x1, y1), fill="url(#paperPlate)")
    kit.rect(u(x0, 49.5, x1, 70.6), fill="#332a29")
    kit.rect(u(69, 49.5, 121.5, 68), fill="none", stroke="#443a38", stroke_width=3)
    for a, b in ((23, 36.5), (46, 54.2)):
        kit.rect(u(47.8, a, 51.8, b), rx=6, fill="#99979a")
    kit.rect(u(48.5, 38.7, 57, 44.8), fill="#68686a")
    kit.rect(u(55, 35.6, x1, 48.2), rx=5, fill="url(#shaft)")
    kit.rect(u(x0, y0, x1, y0 + 6), fill="url(#lcdShadow)")
    kit.rect(u(x0, y0, x1, y1), fill="none", stroke="#a49e90", stroke_width=2)
    # the paper's way out: a ramp down to the tear-off edge, then the smoked window of the carriage
    kit.rect(u(44.8, 106.2, 308.3, 129), fill="url(#ramp)")
    kit.path("M44.8,106.2 L49.5,129 H44.8 Z", None, fill="#8a8578", scale=K)
    kit.rect(u(44.8, 128.8, 308.3, 185.4), fill="url(#smoke)")
    kit.rect(u(45.5, 130, 308, 134), fill="#4b4438")
    line([(46, 135.6), (308, 135.6)], "#6f6b62", 6, stroke_dasharray="3 3")
    line([(46, 137), (308, 137)], "#57534c", 3)
    for a, b in ((46, 63), (288, 307)):
        kit.rect(u(a, 128.8, b, 132.6), fill="#15100f")
    kit.path("M185,185 L197,175 H284 L296,185 Z", None, fill="#3a2520", fill_opacity=0.8, scale=K)
    line([(66, 148.6), (283, 148.6)], "#5a504d", 2)
    line([(86, 164.8), (282, 164.8)], "#8d8681", 3)
    kit.path("M280,162.8 H297 V159.8 H305.5 V171.5 H299 V167 H280 Z", None, fill="#77716a", scale=K)
    emit(f'<circle cx="{302.4 * K:.1f}" cy="{165.3 * K:.1f}" r="4" fill="#2a2422"/>')
    # the pen carriage at rest: the turret's toothed rim and its pens
    kit.path("M53,160 L56.5,155.5 L62,153.8 L66.5,153 L67,151.4 L67.8,153 L80,154.4 L86,157.4 L88.8,161 L80,162.4 H60 Z",
             None, fill="#6f675d", scale=K)
    line([(56.5, 156), (66, 154), (80, 155), (86, 157.6)], "#978d7f", 4, stroke_dasharray="4 3")
    for a, b, c in ((56.3, 176.4, "#5d5856"), (72, 176.4, "#5d5856"), (65.2, 185, "#b9b4ab")):
        kit.rect(u(a, 159.6, a + (9 if b < 180 else 2.6), b), rx=3, fill=c)
    for a in (59.8, 77):
        kit.rect(u(a, 176.4, a + 2.6, 185), fill="#a5a09a")
    kit.rect(u(44.8, 106.2, 308.3, 185.4), fill="none", stroke="#a49e90", stroke_width=2)
    end()


def badge():
    """The four pens' colours in a glossy square."""
    x0, y0, x1, y1 = u(286.8, 14.7, 307.6, 35.6)
    s = x1 - x0
    emit(f'<clipPath id="badgeClip"><rect x="{x0:.1f}" y="{y0:.1f}" width="{s:.1f}" height="{y1 - y0:.1f}" rx="5"/></clipPath>')
    emit('<g clip-path="url(#badgeClip)">')
    kit.rect((x0, y0, x1, y1), fill="#16161a")
    for t, colour in ((1.62, "#5d62a8"), (1.02, "#2f7d6d"), (0.42, "#cf4237")):
        kit.path(f"M0,0 H{t * s:.1f} L0,{t * s:.1f} Z", None, fill=colour, at=(x0, y0))
    kit.path(f"M{0.18 * s:.1f},{0.12 * s:.1f} V{0.88 * s:.1f}", "#ffffff", 5, at=(x0, y0), stroke_opacity=0.35)
    kit.path(f"M{0.8 * s:.1f},{0.18 * s:.1f} L{0.92 * s:.1f},{0.04 * s:.1f}", "#ffffff", 6, at=(x0, y0), stroke_opacity=0.8)
    emit("</g>")


def panel(jp):
    layer("panel")
    kit.rect(u(330.6, 147.8, 628, 227.4), rx=3, fill=PANEL)
    for x0, x1, y1 in ((330.6, 564, 157.2), (565.4, 609.8, 172), (611, 626.6, 157.2)):
        kit.rect(u(x0, 148.8, x1, y1), fill=TAUPE)
    line([(330.6, 227), (628.2, 227), (628.2, 148.2), (330.6, 148.2)], "#b1ab9d", 2.5)
    # beside the switches: the positions
    names = [("プリンタ", 406), ("リモート", 497), ("電源", 587.6)] if jp else [("PRINT", 406), ("REMOTE", 497), ("POWER", 587.6)]
    for s, x in names:
        text(x, 152.9, s, 5.6 if jp else 5, "#f6f4ec", family="jp" if jp else "sans", stroke=1,
             width=None if jp else {"PRINT": 19.5, "REMOTE": 28, "POWER": 27.5}[s] * K)
    text(384.3, 164.7, "P", 4.4, PRINT)
    emit(f'<circle cx="{428.6 * K:.1f}" cy="{164.8 * K:.1f}" r="5" fill="{PRINT}"/>')
    for s, x, w in (("OFF", 470.6, 10.8), ("ON", 522, 8.4), ("OFF", 557.2, 10.4), ("ON", 616.4, 8.4)):
        text(x, 164.7, s, 4.4, PRINT, width=w * K)
    # the fields and the business software's words
    for r, y in enumerate(FIELD_Y):
        for c, x in enumerate(FIELD_X):
            kit.rect(box(x, y, FIELD_W, FIELD_H), fill=(BLUE, TEAL)[r] if c == 0 else GREY)
    for r, y, row in ((0, 177.2, ("PROGRAM", "WRITE", "SYSTEM", "PRINT")), (1, 202.8, ("FORMAT", "SELECT", "TRANSFER", ""))):
        for x, s in zip(FIELD_X[1:], row):
            if s:
                text(x + FIELD_W / 2, y, s, 4.7, CYAN, stroke=0.6,
                     width={"PROGRAM": 33.8, "TRANSFER": 34.2, "SYSTEM": 26.2, "FORMAT": 26.5, "SELECT": 25,
                            "WRITE": 20.3, "PRINT": 19.3}[s] * K)
    text(575.4, 202.8, "GRAPH", 4.7, CYAN, width=17.4 * K, stroke=0.6)
    text(597.6, 202.8, "SEARCH", 4.7, "#26221f", width=20.6 * K, stroke=0.6)
    if jp:
        for i, s in enumerate(("ローバッ", "テリー")):
            text(363.8, 194 + 6.2 * i, s, 4.6, PRINT, family="jp")
    else:
        text(363.8, 199.4, "LOW BATTERY", 3.5, PRINT, width=31.6 * K)
    for r, c in ((5.2, "#cfcabd"), (4.2, "#8d7f76"), (3.2, "#4a1f1c"), (1.1, "#a8635c")):
        emit(f'<circle cx="{363.9 * K:.1f}" cy="{207.6 * K:.1f}" r="{r * K:.1f}" fill="{c}"/>')
    end()


def display(g, st):
    layer("display")
    x0, y0, x1, y1 = u(330.4, 15.7, 628, 115)
    kit.rect((x0, y0, x1, y1), fill="url(#bezelGrad)")
    for a, b in ((15.7, 21.6), (109.8, 115)):
        kit.rect((x0, a * K, x1, b * K), fill="#7e8082", fill_opacity=0.75)
    line([(628, 16), (628, 115)], "#fffdf5", 4)
    line([(330.4, 115.4), (628, 115.4)], "#4a463e", 3)
    line([(330.4, 15.5), (628, 15.5)], "#b5afa1", 3)
    text(542.4, 27.3, "MEMORY SAFE GUARD / AUTO POWER OFF", 3.4, "#c2beb2", width=96.5 * K)
    kit.rect(u(358.8, 30.7, 592.2, 102.8), rx=5, fill="none", stroke=RULE, stroke_width=4)
    kit.rect(u(360.2, 32, 591, 101.6), rx=4, fill="#26241f")
    kit.glass(g, st)
    end()


# ---------------------------------------------------------------- the keys
def two_legends(x, y, pair):
    """The upper and the lower sign of a cap, at its left."""
    up, low = pair
    for s, cy in ((up, y + 7.6), (low, y + 22.4)):
        cx = x + 8
        if s == " ":
            continue
        if s in "_-+=/*^<>'":
            name = {"_": "minus", "-": "minus", "+": "plus", "=": "eq", "/": "slash", "*": "ast", "<": "lt",
                    ">": "gt"}.get(s)
            size = {"_": 12.6, "-": 8, "*": 7.4, "/": 7, "<": 6.4, ">": 6.4}.get(s, 7.8)
            if s == "'":
                line([(cx - 1, cy + 2), (cx + 1.6, cy - 2)], PRINT, 4)
            elif s in "_-":
                line([(cx - 3.8, cy), (cx - 3.8 + size, cy)], PRINT, 3.4)
            elif s in "=+":
                for d in ((-1.4, 1.4) if s == "=" else (0,)):
                    line([(cx - 3.9, cy + d), (cx + 3.9, cy + d)], PRINT, 3.4)
                if s == "+":
                    line([(cx, cy - 3.6), (cx, cy + 3.6)], PRINT, 3.4)
            elif s == "^":
                line([(cx - 3.4, cy + 1.6), (cx, cy - 2), (cx + 3.4, cy + 1.6)], PRINT, 4)
            else:
                kit.sign(name, cx * K, cy * K, size * K, PRINT)
        elif s in ":;,.\"":
            for d in ({":": (-2.6, 2.6), ";": (-3.4,)}.get(s, ())):
                emit(f'<circle cx="{(cx - 1.4) * K:.1f}" cy="{(cy + d) * K:.1f}" r="6" fill="{PRINT}"/>')
            if s == ".":
                emit(f'<circle cx="{(cx - 1) * K:.1f}" cy="{(cy + 1.8) * K:.1f}" r="6" fill="{PRINT}"/>')
            elif s == '"':
                for d in (-1.6, 1.2):
                    line([(cx + d, cy - 2.2), (cx + d, cy + 2.2)], PRINT, 4)
            elif s in ",;":
                kit.path("M0,-7 a7,7 0 0 1 7,7 c0,8 -5,13 -10,15 l-2,-4 c4,-2 5,-4 5,-5 a7,7 0 0 1 0,-13 Z", None, fill=PRINT,
                         at=((cx - 1.4) * K, (cy + (1 if s == "," else 2)) * K))
        elif s in "[]":
            a, b = (-1.8, 1.8) if s == "[" else (1.8, -1.8)
            line([(cx + b, cy - 3.2), (cx + a, cy - 3.2), (cx + a, cy + 3.2), (cx + b, cy + 3.2)], PRINT, 3.4)
        else:
            text(cx - 0.4, cy, s, 7, PRINT)


def ring(x, y):
    emit(f'<circle cx="{x * K:.1f}" cy="{y * K:.1f}" r="6" fill="none" stroke="{PRINT}" stroke-width="3"/>')


def kana(x, y, chars):
    """The kana at the lower right, the one with SHIFT above it."""
    for c, dy in zip(chars, (23.2, 13.6)):
        if c == "゜":        # these signs' ink stands in a corner of their square
            ring(x + 23.4, y + dy - 1.5)
        elif c == "。":
            ring(x + 23, y + dy + 1.5)
        elif c == "・":
            emit(f'<circle cx="{(x + 23) * K:.1f}" cy="{(y + dy) * K:.1f}" r="5" fill="{PRINT}"/>')
        elif c == "、":
            line([(x + 21.8, y + dy), (x + 24, y + dy + 2.2)], PRINT, 4)
        elif c == "゛":
            for d in (0, 2.2):
                line([(x + 21.4 + d, y + dy - 2), (x + 22.8 + d, y + dy)], PRINT, 4)
        elif c == "ー":
            line([(x + 20.2, y + dy), (x + 26, y + dy)], PRINT, 3.4)
        elif c in "「」":
            s = 1 if c == "「" else -1
            line([(x + 23 + 2.2 * s, y + dy - 3 * s), (x + 23 - s, y + dy - 3 * s), (x + 23 - s, y + dy + 3 * s)], PRINT, 3.4)
        else:
            text(x + 22.6, y + dy, c, 7, PRINT, family="jp")


def cap(ident, x, y, w, h, scheme, legend=None, lamp=False):
    """A typewriter key from above: its hollow top fills the cap, a dark gap at its left, its shadow at its right.
    Drawn here and not as the kit's `board`, whose wide slopes leave no room for legends in the corner."""
    top, light, skirt, _ = CAPS[scheme]
    x0, y0, x1, y1 = box(x, y, w, h)
    emit(f'<g id="key-{ident}" class="key" data-x="{x0:.1f}" data-y="{y0:.1f}" data-w="{x1 - x0:.1f}" data-h="{y1 - y0:.1f}">')
    kit.rect((x0 + 8, y0 + 5, x1 + 11, y1 + 5), rx=10, fill="#4c4639", fill_opacity=0.6, filter="url(#soft)")
    kit.rect((x0 - 1.5, y0 - 1.5, x1 + 2.5, y1 + 2.5), rx=9, fill="#5b554a", fill_opacity=0.75)
    kit.rect((x0, y0, x1, y1), rx=8, fill=skirt)
    kit.rect((x0 + 0.5, y0 + 0.5, x1 - 3.5, y1 - 4), rx=8, fill=light)
    kit.rect((x0 + 5, y0 + 4, x1 - 5, y1 - 6), rx=7, fill=top)
    kit.rect((x0 + 5, y0 + 4, x1 - 5, y1 - 6), rx=7, fill="url(#hollow)")
    if legend:
        legend()
    if lamp:
        kit.rect(box(x + w - 6, y + h - 6, 4, 4), fill="#2e3a2c")
    emit("</g>")


def keyboard(jp):
    two = JAPAN if jp else EXPORT
    for r, row in enumerate(ROWS):
        for c, name in enumerate(row):
            x, y = LEFT[r] + KP * c, ROWS_Y[r]
            signs = two.get(name)

            def legend(x=x, y=y, name=name, signs=signs, r=r, c=c):
                if signs:
                    two_legends(x, y, signs)
                else:
                    text(x + 3.9, y + 9.7, name.upper(), 8.4, PRINT, anchor="start")
                if jp:
                    kana(x, y, KANA[r][c])
            cap(JAPAN_IDS.get(name, name) if jp else name, x, y, KW, KW, "cream", legend)
    y = ROWS_Y[3]
    for ident, x in (("shift", 17.3), ("shift-right", 437.4)):
        cap(ident, x, y, 40.2, 30.6, "grey", lambda x=x: text(x + 4.3, y + 17, "SHIFT", 5.6, CAPS["grey"][3], width=20.8 * K,
                                                              anchor="start"))
    y = ROWS_Y[4]
    cap("caps", 68.3, y, KW, 30.6, "grey",
        lambda: text(72.2, y + 17, "CAPS", 5.6, CAPS["grey"][3], width=20 * K, anchor="start"), lamp=True)
    if jp:
        cap("kana", 68.3 + KP, y, KW, 30.6, "grey",
            lambda: text(72.8 + KP, y + 16.4, "カナ", 7.4, CAPS["grey"][3], family="jp", anchor="start"), lamp=True)
    cap("spc", 150.3, y, 235, 30.6, "cream")
    cap("enter", 396.8, y, 80, 30.6, "grey",
        lambda: text(400.6, y + 17, "ENTER", 5.6, CAPS["grey"][3], width=24 * K, anchor="start"))
    numeric()


def numeric():
    signs = {"div": "slash", "mul": "ast", "plus": "plus", "minus-num": "minus"}

    def legend(name, x, y):
        if name == "del":
            text(x + 3.4, y + 9.6, "DEL", 5.6, PRINT_BLUE, width=13.6 * K, anchor="start")
            text(x + 3.4, y + 17.2, "BS", 5.6, PRINT_BLUE, width=10 * K, anchor="start")
        elif name == "ins":
            text(x + 3.8, y + 13.3, "INS", 5.6, PRINT_BLUE, width=11.6 * K, anchor="start")
        elif name == "dot-num":
            kit.rect(box(x + 4, y + 14, 3, 3), fill=PRINT_BLUE)
        elif name in signs:
            kx, ky = (x + 8.4) * K, (y + 14.6) * K
            if name == "mul":
                kit.sign("ast", kx, ky, 9 * K, PRINT_BLUE)
            elif name == "div":
                kit.sign("slash", kx - 6, ky - 3, 8.8 * K, PRINT_BLUE)
            else:
                line([(x + 3.8, y + 15), (x + 13, y + 15)], PRINT_BLUE, 4)
                if name == "plus":
                    line([(x + 8.4, y + 10.4), (x + 8.4, y + 19.6)], PRINT_BLUE, 4)
        else:
            text(x + 3.4, y + 13.1, name[0], 8.8, PRINT_BLUE, anchor="start")
    # the keys of the block that the typewriter block also has: -num
    for r, name in enumerate(NUM[0]):
        x, y = NUM_X[3], NUM_Y[r]
        cap(name, x, y, NW, NW, "num", lambda n=name, x=x, y=y: legend(n, x, y))
    for r, row in enumerate(NUM[1:], 1):
        for c, name in enumerate(row):
            x, y = NUM_X[c], NUM_Y[r]
            cap(name if "-" in name else name + "-num", x, y, NW, NW, "num", lambda n=name, x=x, y=y: legend(n, x, y))


def small_keys():
    rows = [["feed", "pen", "up", "brk", "cls"], ["def", "left", "down", "right", "mode"]]
    for r, row in enumerate(rows):
        for c, name in enumerate(row):
            x, y = SMALL_X[c], SMALL_Y[r]
            red = name == "brk"

            def legend(mx, my, ink, x=x, y=y, name=name):
                yc = y + 6
                if name in ("pen", "def", "mode"):
                    text(x + 4.6, yc, name.upper(), 5.4, ink, anchor="start",
                         width={"pen": 14, "def": 14, "mode": 21.4}[name] * K)
                elif name == "cls":
                    text(x + 5, yc, "CLS", 5.4, "#b5443c", anchor="start", width=13 * K)
                elif name == "brk":
                    text(x + 17.6, yc, "ON/BRK", 5.8, ink, width=29.6 * K, stroke=1)
                elif name == "feed":   # paper with its torn edge, and up
                    line([(x + 4.4, yc + 3), (x + 4.4, yc - 3), (x + 6, yc - 1.8), (x + 7.6, yc - 3), (x + 9.2, yc - 1.8),
                          (x + 10.8, yc - 3), (x + 12.4, yc - 1.8), (x + 12.4, yc + 3)], ink, 3)
                    arrow(x + 8.4, yc + 0.8, "up", 2.8, ink)
                else:
                    arrow(x + (9.6 if name in ("left", "right") else 6.4), yc, name, 5 if name in ("left", "right") else 3, ink)
            # flat, in a pressed frame
            kx, ky, kw, kh = SMALL_X[c] * K, SMALL_Y[r] * K, SMALL_W * K, SMALL_H * K
            kit.rect((kx - 5, ky - 5, kx + kw + 4, ky + kh + 5), rx=9, fill="#d9dbd8")
            kit.key(name, (kx, ky, kw, kh), CAPS["red" if red else "small"], legend, "tile", radius=6)


def arrow(x, y, to, half, ink):
    """A thin arrow around (x, y)."""
    dx, dy = {"up": (0, -1), "down": (0, 1), "left": (-1, 0), "right": (1, 0)}[to]
    tip = (x + dx * half, y + dy * half)
    line([(x - dx * half, y - dy * half), (x + dx * half * 0.6, y + dy * half * 0.6)], ink, 4)
    b = [(tip[0] - 2.4 * dx + s * 1.5 * dy, tip[1] - 2.4 * dy + s * 1.5 * dx) for s in (1, -1)]
    kit.path("M" + " L".join(f"{a * K:.1f},{c * K:.1f}" for a, c in (tip, *b)) + " Z", None, fill=ink)


# ---------------------------------------------------------------- the switches
SWITCHES = [   # the frame's x, the slider's positions from left to right, the faceplate's position
    ("print", 387.6, ("on", "off"), "off"), ("remote", 478.6, ("off", "on"), "off"), ("power", 570.2, ("off", "on"), "on")]


def switches(st):
    plate = []
    for name, x, order, rest in SWITCHES:
        plate.append(s := kit.Switch(name, tuple(round(v * K) for v in (x, 159.8, 37, 9.6)), order, rest))
        light = name != "power"
        kit.slide_switch(s, s.at(st), vertical=False, slider=0.44,
                         well="#a9a396" if light else "#55514a", slot="#5c574e" if light else "#3a3732",
                         fill="url(#knob)" if light else "url(#knobGrey)")
    return plate


def draw(model, st):
    m = MODELS[model]
    g = make_glass()
    kit.defs(g, bezel=BEZEL, japanese=KANJI, extra="\n".join([
        kit.gradient("hump", ("#d9d5c8", "#f7f5ec", "#e6e2d5"), (0, 0, 1, 0)),
        kit.gradient("stepShade", ("#aaa496", "#d9d5c8")),
        kit.gradient("paperPlate", ("#6f6765", "#857d7a", "#8a8280")),
        kit.gradient("shaft", ("#5a5b5c", "#828383", "#6a6a6b", "#48484a")),
        kit.gradient("ramp", ("#dedacd", "#cfcabd", "#a59e8d")),
        kit.gradient("smoke", ("#241c1a", "#2e2523", "#3d3533")),
        kit.gradient("hollow", ("#00000012", "#ffffff18"), (0, 0, 1, 0.3)),
        kit.gradient("knob", ("#fffdf4", "#ece8dc", "#b9b3a5"), (0, 0, 1, 0)),
        kit.gradient("knobGrey", ("#a8a498", "#8b877c", "#5f5b53"), (0, 0, 1, 0))]))
    kit.plate((3, 4, W - 6, H - 8), BODY, radius=40, brushed=False, edge="#8d877a", light="#fffef8", foot=0)
    shell()
    panel(m["japanese"])
    layer("print-text")
    text(250.6, 16.4, "PLOTTER PRINTER", 4.7, PRINT, width=61.4 * K, stroke=0.6)
    badge()
    if not realname.draw("#4b4843"):
        kit.label(45.4 * K, 199.2 * K, m["name"], 10.4 * K, "#4b4843", family="geo", anchor="start", stretch=1.1)
    end()
    display(g, st)
    plate_switches = switches(st)
    layer("keys")
    small_keys()
    keyboard(m["japanese"])
    end()
    return kit.Plate((W, H), g, plate_switches)


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
