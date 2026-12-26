#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1600 or PC-1600K faceplate.

Coordinate system: 4000 x 1777 units; the key wells, bands, bezel and panels were measured on a
reference drawing of that size. Key caps, colours and printed details follow a 600 dpi scan of
a PC-1600 (not in the repository), lightened towards the drawing where the scan is too dark.
Keys, filters and legend placement are shared with build_svg_1500.py.
The PC-1600K (--model 1600k), the Japanese machine, has the same plate, keys and key wells; its print
follows three photos of a PC-1600K (not in the repository): the kana and kana marks beside the keys,
the Japanese captions (teal) of BS, SPACE, the arrow keys and the kana key (カナ for SML), the 漢字 box
around the last function key (for KB II) and in the logo panel, and ¥ for the backslash.
Fonts, font metrics, the output buffer, rich text and the rendering are in tools/faceplate/svgkit.py.

Layers (bottom to top); body and print-areas lie in the group brushed-plate, whose filter
brushes the plate and the print together:
  body        aluminium plate
  print-areas display band (LCD + function-key strip), logo panel, grey key panel
  lighting    plate shading, bevelled edges
  print-lines rules and dividers
  print-text  printed labels (shift functions, captions, logo)
  display     LCD bezel, window, LCD background, dots and status segments (off unless lit)
  keys        key wells, caps and cap labels; data-x/y/w/h = the key well

Usage: build_svg_1600.py [--model 1600|1600k] [--text LINE1 --text LINE2 ...] [--cursor L,C] [--segments RUN,BATT]
                         [--segments-art] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it (rendered with headless Chrome, losslessly optimised
with oxipng; the SVG is deleted unless --keep-svg) and <name>-layout.json (key wells, LCD dot geometry, segment boxes).
Without --text, --cursor and --segments the LCD is off: the faceplate; with them, a preview. --segments-art writes the
indicators alone, all lit on a clear ground (the panel, build_svg_1500.py's SEGMENTS_ART_SCALE pixels to a unit).
"""
import argparse
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))

import realname  # noqa: E402
import svgkit as B
import build_svg_1500 as P
from svgkit import FONT_COND, FONT_JP, FONT_JP_FILE, FONT_LOGO, FONT_SANS, emit, end, layer, rich
from lcdfont import FONT

W, H = 4000, 1777

# ---------------------------------------------------------------- colours
ALU = P.ALU
BAND = "#443a31"          # display band and logo panel (scan: black; the drawing's dark brown reads better)
PANEL = "#a6a8aa"         # grey panel behind BS / SHIFT / POWER
BEZEL = "#80858a"         # grey brushed LCD bezel
RED = "#b9433a"           # legends on the plate (scan hue ~5-12 deg: redder than the PC-1500)
ORANGE = "#d4683a"        # legends on the black band (scan hue ~13 deg)
INK = P.INK
WHITE = "#ecebe7"         # print on the band
TEAL = "#3aa595"          # PC-1600K: the Japanese captions and the 漢字 boxes (photos: blue-green)
KANJI_BOX = "#5cc6bb"     # PC-1600K: the filled 漢字 box around the last function key
FN_FACE = "#55585a"       # small function keys on the band
# The glass: its hue where the light falls on it, against the metal frame beside it, on two photos of a PC-1600 in
# overcast daylight. The middle one is the app's (app/SharpChrome.cpp).
P.LCD_BG = ("#a9bfa2", "#9fb498", "#93a78d")
LCD_INK = P.LCD_INK
P.CAPS.update({
    "black":  ("#151210", "#2a2622", "#2c2723", "#f4f2ee"),
    "grey16": ("#94969a", "#a7a9ac", "#686a6d", "#101010"),   # number block: darker than the plate
})
P.M = dict(P.MODELS["1500"], cl=("#c8333b", "#d84a50", "#8a1c22", "#ffffff"))  # brighter CL (scan 211/66/75)

# ---------------------------------------------------------------- models
MODELS = {"1600": dict(name="Calc-U-1600", logo_fit=825, japanese=False),
          "1600k": dict(name="Calc-U-1600K", logo_fit=900, japanese=True)}
M16 = MODELS["1600"]  # selected in main()

# ---------------------------------------------------------------- geometry (PC1600.png)
PLATE = dict(x=4, y=4, w=3992, h=1769, r=50)
P.PLATE = PLATE
BAND_R = dict(x=48, y=63, w=2572, h=850, r=30)          # LCD + function-key strip
LOGO_R = dict(x=2638, y=63, w=1300, h=490)              # logo panel (rule at y 338..346)
LOGO_RULE = (338, 8)
PANEL_R = dict(x=2638, y=553, w=1300, h=260, r=28)      # BS / SHIFT | POWER OFF ON
PANEL_DIV = 3184
BEZEL_R = dict(x=148, y=170, w=2303, h=593, r=14)
WINDOW = dict(x=254, y=211, w=2093, h=519, r=8)
LCD = dict(x=262, y=219, w=2077, h=505)
FN_DIV = [400, 686, 973, 1260, 1546, 1832, 2118]
FN_Y, FN_W, FN_H = 820, 114, 48
FN_X = [241, 487, 773, 1059, 1346, 1632, 1918, 2235]     # DEF, F1..F6, KBII
LEGEND_GAP = P.LEGEND_GAP

# The LCD's panel in the app (app/LcdLayout.cpp has the same geometry) and in it the dots (156 x 32, 26 x 4 characters),
# measured on nine photos of a PC-1600 straightened by the dots seen in them, against the window's frame. The dots are
# square, their pitch the same both ways.
PANEL_LCD = dict(x=272, y=229, w=2060, h=487)
COLS, ROWS = 156, 32
MX0, MY0 = PANEL_LCD["x"] + 98, PANEL_LCD["y"] + 105
DOT_PX = DOT_PY = 11.83
DOT = 10.2
# The indicators, measured on the same photos laid over each other (the contrast at its highest shows them all): name ->
# their ink from .. to in dot columns. app/LcdLayout.cpp has the same places; it cuts the lit ones out of the segments' art.
SEGS = {"BUSY": (-1.30, 7.80), "SHIFT": (9.00, 19.05), "S": (22.10, 24.00), "ROMAJI": (25.10, 34.75),
        "KANA": (35.05, 42.00), "SMALL": (46.75, 58.40), "DE": (62.70, 66.75), "G": (67.40, 69.35), "RAD": (70.00, 76.90),
        "RUN": (82.65, 89.35), "PRO": (89.90, 96.75), "RESERVE": (102.00, 118.10), "DEF": (122.35, 128.65),
        "I": (129.80, 131.25), "II": (131.90, 133.90), "III": (134.55, 137.20), "CTRL": (139.85, 148.95),
        "BATT": (150.05, 157.25)}
SEG_INK = (-6.15, -3.65)    # the letters' top and bottom in dot rows
# The Japanese ones' characters: from .. to in dot columns, top and bottom in dot rows. - is the short dash of ロ-マ字.
JP = {"ROMAJI": [("ロ", 25.10, 27.40, -5.70, -3.60), ("-", 27.80, 29.05, -5.02, -4.55), ("マ", 29.45, 31.70, -5.70, -3.65),
                 ("字", 32.10, 34.75, -6.05, -3.60)],
      "KANA": [("→", 35.05, 36.95, -5.35, -4.35), ("カ", 37.70, 39.50, -6.05, -3.60), ("ナ", 40.20, 42.00, -6.10, -3.60)]}
SEG_BOX = {}


rrect = P.rrect


def col(x0, i):
    """x of the i-th key well of a letter row starting at x0."""
    return round(x0 + i * 247.3)


# ---------------------------------------------------------------- body & prints
def body_and_prints():
    emit('<g id="brushed-plate" filter="url(#brushed)">')
    layer("body")
    emit(rrect(PLATE, id="plate", fill=ALU))
    end()
    layer("print-areas")
    emit(rrect(BAND_R, id="band", fill=BAND))
    emit(rrect(LOGO_R, id="logo-panel", fill=BAND))
    p = PANEL_R
    emit(f'<path id="key-panel" d="M{p["x"]},{p["y"]} H{p["x"] + p["w"]} V{p["y"] + p["h"] - p["r"]} '
         f'Q{p["x"] + p["w"]},{p["y"] + p["h"]} {p["x"] + p["w"] - p["r"]},{p["y"] + p["h"]} H{p["x"] + p["r"]} '
         f'Q{p["x"]},{p["y"] + p["h"]} {p["x"]},{p["y"] + p["h"] - p["r"]} Z" fill="{PANEL}"/>')
    end()
    emit("</g>")

    layer("lighting")
    emit(rrect(PLATE, fill="url(#aluLight)"))
    for r in (BAND_R, LOGO_R):
        emit(rrect(r, fill="url(#bandShade)"))
        emit(f'<rect x="{r["x"] - 3}" y="{r["y"] - 3}" width="{r["w"] + 6}" height="{r["h"] + 6}" rx="{r.get("r", 0) + 3}" '
             f'fill="none" stroke="#f2f4f6" stroke-opacity="0.8" stroke-width="4"/>')
        emit(rrect(r, fill="none", stroke="#141010", stroke_opacity="0.75", stroke_width="3"))
    emit(f'<g clip-path="url(#plateClip)"><rect x="0" y="1697" width="{W}" height="80" fill="url(#lip)"/></g>')
    emit(f'<rect x="{PLATE["x"] + 2}" y="{PLATE["y"] + 2}" width="{PLATE["w"] - 4}" height="{PLATE["h"] - 4}" '
         f'rx="{PLATE["r"] - 2}" fill="none" stroke="#f1f3f5" stroke-opacity="0.7" stroke-width="3"/>')
    emit(rrect(PLATE, fill="none", stroke=P.ALU_EDGE, stroke_width="3"))
    end()

    layer("print-lines")
    l = LOGO_R
    emit(f'<rect id="logo-rule" x="{l["x"]}" y="{LOGO_RULE[0]}" width="{l["w"]}" height="{LOGO_RULE[1]}" fill="{ALU}"/>')
    emit(f'<rect id="panel-divider" x="{PANEL_DIV - 3}" y="{PANEL_R["y"]}" width="6" height="{PANEL_R["h"]}" '
         f'fill="{ALU}" fill-opacity="0.9"/>')
    divs = " ".join(f"M{x},772 V888" for x in FN_DIV)
    emit(f'<path id="fn-dividers" d="{divs}" stroke="#cfd1d3" stroke-width="4"/>')
    end()


# ---------------------------------------------------------------- keys
def fn_key(ident, x):
    """Small flat key in the function-key strip."""
    y, w, h = FN_Y, FN_W, FN_H
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    emit(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="12" fill="#070606"/>')
    emit(f'<rect x="{x + 8}" y="{y + 7}" width="{w - 16}" height="{h - 14}" rx="5" fill="{FN_FACE}" filter="url(#capFinish)"/>')
    emit(f'<rect x="{x + 9}" y="{y + 7.5}" width="{w - 18}" height="4" rx="2" fill="#ffffff" fill-opacity="0.18"/>')
    emit(f'<rect x="{x + 8}" y="{y + h - 12}" width="{w - 16}" height="5" rx="2" fill="#000" fill-opacity="0.25"/>')
    emit("</g>")


def keys():
    layer("keys")
    key = P.key
    COND = dict(family=FONT_COND, weight=400)
    SANS = dict(family=FONT_SANS, weight=400)
    kw, kh = 178, 130
    # top-right cluster
    key("bs", 2699, 663, 176, 102, "grey", "BS", size=62, fit=78, **SANS)
    key("shift2", 2946, 663, 176, 102, "orange", "SHIFT", size=62, fit=125, **COND)
    key("off", 3441, 663, 176, 102, "grey", "OFF", size=63, fit=118, **SANS)
    key("on", 3686, 663, 177, 102, "grey", "ON", size=63, fit=87, **SANS)
    # function-key strip
    for ident, x in zip(["def", "f1", "f2", "f3", "f4", "f5", "f6", "kbii"], FN_X):
        fn_key(ident, x)
    # letters
    for i, ch in enumerate("QWERTYUIOP"):
        key(ch.lower(), col(205, i), 956, kw, kh, "black", ch, size=81)
    for i, ch in enumerate("ASDFGHJKL"):
        key(ch.lower(), col(266, i), 1152, kw, kh, "black", ch, size=81)
    key("ctrl", 142, 1349, kw, kh, "grey", "CTRL", size=68, fit=126, **COND)
    for i, ch in enumerate("ZXCVBNM()"):
        ident = {"(": "lpar", ")": "rpar"}.get(ch, ch.lower())
        key(ident, col(390, i), 1349, kw, kh, "black", ch, size=81)
    y, h = 1546, 128
    key("shift", 143, y, kw, h, "orange", "SHIFT", size=68, fit=125, **COND)
    if M16["japanese"]:
        key("sml", 390, y, kw, h, "grey", "カナ", size=62, family=FONT_JP, weight=400)
    else:
        key("sml", 390, y, kw, h, "grey", "SML", size=68, fit=120, **SANS)
    key("rsv", 637, y, kw, h, "grey", ("icon", "updown", 56))
    key("rcl", 885, y, kw, h, "grey", "RCL", size=69, fit=111, **SANS)
    key("space", 1132, y, 426, h, "black", "SPACE", size=66, fit=185, **COND)
    key("down", 1626, y, kw, h, "grey", ("icon", "down", 74))
    key("up", 1873, y, kw, h, "grey", ("icon", "up", 74))
    key("enter", 2120, y, 428, h, "grey", "ENTER", size=66, fit=188, **COND)
    # number block (bigger wells)
    num = [["7", "8", "9", "slash", "cl"], ["4", "5", "6", "aster", "mode"],
           ["1", "2", "3", "minus", "left"], ["0", "dot", "equal", "plus", "right"]]
    for r, row in enumerate(num):
        for i, n in enumerate(row):
            x, y, w, h = NUM_X[i], NUM_Y[r], 194, 144
            if n.isdigit():
                key(n, x, y, w, h, "grey16", n, size=90)
            elif n == "slash":
                key(n, x, y, w, h, "grey16", "/", size=90, fit=42, **SANS)
            elif n == "cl":
                key(n, x, y, w, h, "red", "CL", size=84, fit=109, **SANS)
            elif n == "mode":
                key(n, x, y, w, h, "grey16", "MODE", size=74, fit=141, **COND)
            elif n == "dot":
                key(n, x, y, w, h, "grey16", ("icon", "dot", 46))
            elif n in ("left", "right"):
                key(n, x, y, w, h, "grey16", ("icon", n, 66))
            else:
                key(n, x, y, w, h, "grey16", ("icon", {"aster": "aster", "minus": "bar", "equal": "equal",
                                                         "plus": "plus"}[n], 48))
    end()


NUM_X = [2691, 2939, 3186, 3433, 3680]
NUM_Y = [877, 1093, 1309, 1526]


# ---------------------------------------------------------------- printed text
def above(cx, top, segs, size, color, **kw):
    """Legend centred on cx whose lowest ink sits LEGEND_GAP above `top`."""
    base = top - LEGEND_GAP + P.ink_bottom(segs, size)
    rich(cx, base - 0.35 * size, segs, size, color=color, weight=400, vcap=True, **kw)


def ticks(cx, bottom, height, color, gap=7, width=5):
    emit(f'<path d="M{cx - gap},{bottom - height} V{bottom} M{cx + gap},{bottom - height} V{bottom}" '
         f'stroke="{color}" stroke-width="{width}"/>')


def printed_text():
    layer("print-text")
    # band
    rich(615, 127, "MEMORY SAFE GUARD / AUTO POWER OFF", 56, color=WHITE, weight=400, fit=894, vcap=True,
         family=FONT_COND)
    fn_mid = FN_Y + FN_H / 2
    rich(229, fn_mid, "DEF", 50, color=WHITE, weight=400, anchor="end", vcap=True)
    if M16["japanese"]:
        # level with the key's top, reaching well past it on the right; 漢字 left of the key
        x, top = FN_DIV[-1] + 12, FN_Y + 4
        emit(f'<rect id="kanji-box" x="{x}" y="{top}" width="{FN_X[7] + FN_W + 80 - x}" height="{FN_H + 16}" '
             f'fill="{KANJI_BOX}"/>')
        rich((x + FN_X[7]) / 2, top + (FN_H + 16) / 2, "漢字", 46, color=BAND, family=FONT_JP, weight=400, vcap=True)
    else:
        rich(2223, fn_mid, [("KB", ""), ("II", "")], 50, color=WHITE, weight=400, anchor="end", vcap=True)
    for i, t in enumerate(['!', '"', '#', '$', '%', '&']):
        cx = FN_X[i + 1] + FN_W / 2
        if t == '"':
            ticks(cx, FN_Y - LEGEND_GAP + 4, 26, ORANGE, gap=6, width=5)
        else:
            above(cx, FN_Y + 4, t, 38 if t == "$" else 42, ORANGE)
    above(FN_X[7] + FN_W / 2, FN_Y + 4, "CLICK", 40, ORANGE)
    # logo panel: silver Calc-U logo, white caption
    if not (real := realname.draw(WHITE)):
        logo = dict(family=FONT_LOGO, weight=700, fit=M16["logo_fit"], vcap=True)
        name = M16["name"]
        rich(3288, 208, name, 160, color="url(#logoLines)", **logo)
        rich(3288, 208, name, 160, color="url(#logoSheen)", **logo)
        rich(3288, 208, name, 160, color="none", style="stroke:#2b2622;stroke-width:2.6;stroke-linejoin:round", **logo)
    if M16["japanese"]:  # the caption moves left of a framed 漢字
        if not real:
            rich(3117, 447, "POCKET COMPUTER", 76, color=WHITE, weight=400, fit=655, vcap=True)
        emit(f'<rect id="logo-kanji" x="3600" y="377" width="274" height="140" fill="none" stroke="{TEAL}" '
             f'stroke-width="6"/>')
        rich(3737, 447, "漢字", 112, color=TEAL, family=FONT_JP, weight=400, fit=226, vcap=True)
    elif not real:
        rich(3288, 447, "POCKET COMPUTER", 76, color=WHITE, weight=400, fit=655, vcap=True)
    # grey panel
    rich(3311, 663 + 51, "POWER", 53, color=INK, weight=400, vcap=True)
    above(3686 + 177 / 2, 663 + 6, "BREAK", 55, INK)
    # number block legends
    leg = {(0, 0): "\\", (1, 0): "~", (3, 0): "?", (4, 0): "CA", (1, 1): "{", (2, 1): "}", (3, 1): ":",
           (1, 2): "[", (2, 2): "]", (3, 2): ",", (4, 2): "DEL", (2, 3): "@", (3, 3): ";", (4, 3): "INS"}
    if M16["japanese"]:
        del leg[0, 0]
        above_jp(NUM_X[0] + 97, NUM_Y[0], "¥", 50, RED)
    for (i, r), t in leg.items():
        size = {"~": 76, ",": 64, "\\": 56, "@": 50}.get(t, 54 if len(t) == 1 else 50)
        above(NUM_X[i] + 97, NUM_Y[r], t, size, RED)
    # drawn legends (as printed on the machine; the font glyphs look different)
    def bottom(r):
        return NUM_Y[r] - LEGEND_GAP
    # ' above 1: wedge, round on top, pointed at the bottom; ` above 4: the same turned by 180 deg (a falling drop)
    cx, b, rw = NUM_X[0] + 97, bottom(2), 5.5
    emit(f'<path id="legend-apostrophe" d="M{cx},{b} L{cx - rw},{b - 22} A{rw},{rw} 0 0 1 {cx + rw},{b - 22} Z" fill="{RED}"/>')
    b = bottom(1)
    emit(f'<path id="legend-grave" d="M{cx},{b - 27.5} L{cx + rw},{b - rw} A{rw},{rw} 0 0 1 {cx - rw},{b - rw} Z" fill="{RED}"/>')
    # broken bar above 0
    b = bottom(3)
    emit(f'<path d="M{cx},{b - 34} V{b - 20} M{cx},{b - 14} V{b}" stroke="{RED}" stroke-width="5"/>')
    # _ above the decimal point: underscore under a hairline box (the space marker), small gap between them
    cx, gap = NUM_X[1] + 97, 5
    emit(f'<g id="legend-underscore"><rect x="{cx - 20}" y="{b - 7}" width="40" height="7" fill="{RED}"/>'
         f'<rect x="{cx - 19}" y="{b - 54}" width="38" height="{47 - gap}" fill="none" stroke="{RED}" '
         f'stroke-width="1.6"/></g>')
    if M16["japanese"]:  # above 9: a character cell with a bar
        emit(f'<rect x="{NUM_X[2] + 97 - 17}" y="{NUM_Y[0] - LEGEND_GAP - 40}" width="34" height="40" fill="none" '
             f'stroke="{RED}" stroke-width="2"/><rect x="{NUM_X[2] + 97 - 12}" y="{NUM_Y[0] - LEGEND_GAP - 22.5}" '
             f'width="24" height="5" fill="{RED}"/>')
    # letter block legends
    above(round(390 + 7 * 247.3) + 89, 1349, "<", 54, RED, fit=46)
    above(round(390 + 8 * 247.3) + 89, 1349, ">", 54, RED, fit=46)
    if M16["japanese"]:
        above(1230, 1546, "^", 56, RED)
        japanese_print()
    else:
        above(1132 + 213, 1546, "^", 56, RED)
    end()


# ---------------------------------------------------------------- PC-1600K print
LETTER_ROWS = [(205, 956, 130, "QWERTYUIOP"), (266, 1152, 130, "ASDFGHJKL"), (390, 1349, 130, "ZXCVBNM()")]
# beside a key, right of it: kana at the bottom; a dot at the top where SHIFT gives the small kana
KANA = {"Q": "ヌ", "W": "フ", "E": "ア.", "R": "ウ.", "T": "エ.", "Y": "オ.", "U": "ヤ.", "I": "ユ.", "O": "ヨ.",
        "P": "ワ", "A": "タ", "S": "テ", "D": "イ.", "F": "ス", "G": "カ", "H": "ン", "J": "ナ", "K": "ニ",
        "L": "ラ", "Z": "チ", "X": "ト", "C": "シ", "V": "ハ", "B": "キ", "N": "ク", "M": "マ", "(": "ノ",
        ")": "リ"}
KANA_SIZE = 40


def above_jp(cx, top, text, size, color):
    """Japanese legend centred on cx whose lowest ink sits LEGEND_GAP above `top`."""
    low = min(b[1] for _, b in B.glyph_runs(text, FONT_JP_FILE, size) if b)
    emit(f'<text x="{cx:.1f}" y="{top - LEGEND_GAP + low:.1f}" font-family="{FONT_JP}" font-size="{size}" '
         f'fill="{color}" text-anchor="middle">{text}</text>')


def kana(x, bottom, text, size=KANA_SIZE):
    """Kana left-aligned at x, its lowest ink on `bottom`."""
    low = min(b[1] for _, b in B.glyph_runs(text, FONT_JP_FILE, size) if b)
    emit(f'<text x="{x:.1f}" y="{bottom + low:.1f}" font-family="{FONT_JP}" font-size="{size}" fill="{INK}">'
         f'{text}</text>')


def cell(x, y, mark, line=None):
    """A kana mark in a hairline character cell (top-left x, y): where the mark sits in the cell.
    line: the cell holds a bar instead of a glyph, at this fraction of its height."""
    w, h = 34, 40
    emit(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="none" stroke="{INK}" stroke-width="2"/>')
    if line is not None:
        emit(f'<rect x="{x + 5}" y="{y + h * line - 2.5}" width="{w - 10}" height="5" fill="{INK}"/>')
    else:
        emit(f'<text x="{x + w / 2}" y="{y + h * 0.88:.1f}" font-family="{FONT_JP}" font-size="{h}" fill="{INK}" '
             f'text-anchor="middle">{mark}</text>')


def japanese_print():
    emit('<g id="kana">')
    for x0, y, h, chars in LETTER_ROWS:
        for i, ch in enumerate(chars):
            right = col(x0, i) + 178
            k = KANA[ch]
            kana(right + 6, y + h - 14, k[0])
            if k.endswith("."):
                emit(f'<circle cx="{right + 22}" cy="{y + 16}" r="5" fill="{INK}"/>')
    kana(2431 + 178 + 6, 956 + 40, "ヲ")   # P: SHIFT gives ヲ
    y, h = 1546, 128
    for x, w, k in [(637, 178, "ツ."), (885, 178, "サ"), (1626, 178, "ソ"), (1873, 178, "ヒ"), (2120, 428, "コ")]:
        kana(x + w + 6, y + h - 14, k[0])
        if k.endswith("."):
            emit(f'<circle cx="{x + w + 22}" cy="{y + 16}" r="5" fill="{INK}"/>')
    # number block: kana at the bottom right; kana marks in character cells; 「 」 at the top right
    nw, nh = 194, 144
    low = {(0, 0): "ホ", (1, 0): "ヘ", (3, 0): "¥", (0, 1): "セ", (0, 2): "レ", (1, 2): "ケ", (2, 2): "ム",
           (4, 2): "ロ", (0, 3): "ミ", (1, 3): "モ", (2, 3): "ネ", (3, 3): "ル", (4, 3): "メ"}
    for (i, r), k in low.items():
        kana(NUM_X[i] + nw + 5, NUM_Y[r] + nh - 16, k)
    for (i, r) in [(2, 0), (3, 2)]:   # ー
        cell(NUM_X[i] + nw + 8, NUM_Y[r] + nh - 70, None, line=0.5)
    cell(NUM_X[1] + nw + 8, NUM_Y[1] + 66, "゛")
    cell(NUM_X[2] + nw + 8, NUM_Y[1] + 66, "゜")
    kana(NUM_X[2] + nw + 8, NUM_Y[1] + 44, "「")
    kana(NUM_X[2] + nw + 8, NUM_Y[2] + 44, "」")
    for i, mark in [(2, "、"), (3, "。"), (4, "・")]:
        cell(NUM_X[i] + nw + 8, NUM_Y[3] + 4, mark)
    emit("</g>")
    # Japanese captions (teal) and ローマ字 (red)
    above_jp(2699 + 88, 663, "取消", 50, TEAL)
    above_jp(390 + 89, 1546, "ローマ字", 44, RED)
    above_jp(1405, 1546, "無変換", 50, TEAL)
    for dx, ch in [(-33, "変"), (33, "換")]:   # set wide, as printed
        above_jp(1626 + 89 + dx, 1546, ch, 50, TEAL)
    above_jp(1873 + 89, 1546, "前候補", 50, TEAL)


# ---------------------------------------------------------------- display
def display(lines, cursor, segments):
    layer("display")
    b = BEZEL_R
    emit(f'<rect x="{b["x"] + 4}" y="{b["y"] + 8}" width="{b["w"]}" height="{b["h"]}" rx="{b["r"]}" fill="#000" '
         f'fill-opacity="0.45" filter="url(#soft)"/>')
    emit(rrect(BEZEL_R, id="bezel", fill=BEZEL, filter="url(#brushedCap)"))
    emit(rrect(BEZEL_R, fill="url(#bezelLight)"))
    emit(rrect(BEZEL_R, fill="none", stroke="#1d1d1d", stroke_width="3"))
    emit(f'<rect x="{b["x"] + 3}" y="{b["y"] + 3}" width="{b["w"] - 6}" height="{b["h"] - 6}" rx="{b["r"] - 3}" '
         f'fill="none" stroke="#ffffff" stroke-opacity="0.35" stroke-width="2.5"/>')
    emit(rrect(WINDOW, fill="#1f2a22"))
    emit(rrect(LCD, id="lcd-bg", fill="url(#lcdGrad)"))
    emit(f'<path d="M{LCD["x"]},{LCD["y"]} H{LCD["x"] + LCD["w"]} V{LCD["y"] + 8} H{LCD["x"] + 8} V{LCD["y"] + LCD["h"]} '
         f'H{LCD["x"]} Z" fill="#000" fill-opacity="0.25"/>')
    dots(lines, cursor, segments)
    emit(f'<path d="M{LCD["x"]},{LCD["y"]} H{LCD["x"] + LCD["w"]} V{LCD["y"] + 40} L{LCD["x"]},{LCD["y"] + 90} Z" '
         f'fill="#ffffff" fill-opacity="0.05"/>')
    end()


def dot_x(column):
    return MX0 + column * DOT_PX


def dot_y(row):
    return MY0 + row * DOT_PY


def cut_out(name, shape, x0, x1, y0, y1):
    """The path `shape` in ink, the name's letters cut out of it: the glass shows through."""
    b = shape.split(",")[0][1:]
    emit(f'<mask id="cut-{name}" maskUnits="userSpaceOnUse" x="{float(b) - 20:.1f}" y="{y0 - 20:.1f}" width="140" height="80">'
         f'<path d="{shape}" fill="#fff"/>')
    B.ink_text(x0, x1, y0, y1, name, "#000")
    emit(f'</mask><path d="{shape}" fill="{LCD_INK}" mask="url(#cut-{name})"/>')


def japanese_sign(ch, x0, x1, y0, y1):
    if ch == "-":
        emit(f'<rect x="{x0:.2f}" y="{y0:.2f}" width="{x1 - x0:.2f}" height="{y1 - y0:.2f}" fill="{LCD_INK}"/>')
    elif ch == "→":
        y, t, head = (y0 + y1) / 2, 1.9, 9.5
        emit(f'<path d="M{x0:.2f},{y - t:.2f}H{x1 - head:.2f}V{y0:.2f}L{x1:.2f},{y:.2f}L{x1 - head:.2f},{y1:.2f}'
             f'V{y + t:.2f}H{x0:.2f}z" fill="{LCD_INK}"/>')
    else:
        B.ink_text(x0, x1, y0, y1, ch, LCD_INK, 400, ("PCGothicJP", FONT_JP), 1.2)


def dots(lines, cursor, segments):
    emit('<g id="lcd-dots">')
    on, ghost = [], []
    for ln in range(4):
        text = lines[ln] if ln < len(lines) else ""
        for c in range(COLS // 6):
            glyph = FONT.get(text[c] if c < len(text) else " ", FONT["?"]) + ["00000"]
            if cursor == (ln, c):
                glyph = glyph[:7] + ["11111"]
            for ry, row in enumerate(glyph):
                for rx in range(6):
                    bit = row[rx] if rx < 5 else "0"
                    p = (MX0 + (c * 6 + rx + 0.5) * DOT_PX - DOT / 2, MY0 + (ln * 8 + ry + 0.5) * DOT_PY - DOT / 2)
                    (on if bit == "1" else ghost).append(p)

    def rects(pts, dx=0, dy=0):
        return "".join(f"M{x + dx:.2f},{y + dy:.2f}h{DOT:.2f}v{DOT:.2f}h-{DOT:.2f}z" for x, y in pts)
    emit(f'<path id="lcd-ghost" d="{rects(ghost)}" fill="#000" fill-opacity="0.018"/>')
    emit(f'<path id="lcd-dot-shadow" d="{rects(on, 2.5, 3)}" fill="#3d4530" fill-opacity="0.30" filter="url(#lcdshadow)"/>')
    emit(f'<path id="lcd-on" d="{rects(on)}" fill="{LCD_INK}" fill-opacity="0.93"/>')
    emit("</g>")

    emit('<g id="lcd-segments">')
    y0, y1 = (dot_y(v) for v in SEG_INK)
    for name, (c0, c1) in SEGS.items():
        x0, x1 = dot_x(c0), dot_x(c1)
        SEG_BOX[name] = dict(x=round(x0, 1), y=round(y0, 1), w=round(x1 - x0, 1), h=round(y1 - y0, 1))
        emit(f'<g id="seg-{name}" class="segment" opacity="{P.SEG_OPACITY if name in segments else 0.0}">')
        if name in JP:
            for ch, a, b, top, bottom in JP[name]:
                japanese_sign(ch, dot_x(a), dot_x(b), dot_y(top), dot_y(bottom))
        elif name == "S":
            cut_out(name, f"M{x0:.2f},{y0:.2f}H{x1:.2f}V{y1:.2f}H{x0:.2f}z", dot_x(22.38), dot_x(23.74), y0 + 1.6, y1 - 1.6)
        elif name == "BATT":   # a battery, its terminal at the left
            body, ty0, ty1 = dot_x(150.40), dot_y(-5.45), dot_y(-4.35)
            cut_out(name, f"M{body:.2f},{y0:.2f}H{x1:.2f}V{y1:.2f}H{body:.2f}V{ty1:.2f}H{x0:.2f}V{ty0:.2f}H{body:.2f}z",
                    dot_x(150.80), dot_x(156.85), y0 + 3.6, y1 - 3.4)
        elif set(name) == {"I"}:
            P.roman(x0, x1, y0, y1, len(name))
        else:
            P.word(x0, x1, y0, y1, name)
        emit("</g>")
    emit("</g>")


def main():
    global M16
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", choices=sorted(MODELS), default="1600")
    ap.add_argument("--text", action="append", help="LCD line (up to 4; repeat the option; default: LCD off)")
    ap.add_argument("--cursor", default="none", help="line,column of the cursor, e.g. 3,13 (default: none)")
    ap.add_argument("--segments", default="", help="lit indicators, e.g. DE,G,RUN,BATT, or all")
    realname.option(ap)
    ap.add_argument("--segments-art", action="store_true", help="the indicators' art in place of the faceplate")
    ap.add_argument("--keep-svg", action="store_true", help="keep the SVG next to the PNG")
    ap.add_argument("--no-png", action="store_true", help="write the SVG and layout only")
    ap.add_argument("-o", "--out", required=True, help="SVG path (PNG and layout JSON next to it)")
    a = ap.parse_args()
    realname.choose(a)
    M16 = MODELS[a.model]
    out = a.out
    lines = a.text or []
    cursor = None if a.cursor == "none" else tuple(int(v) for v in a.cursor.split(","))
    segments = B.lit_indicators(ap, "all" if a.segments_art else a.segments, SEGS)
    B.out.clear()
    emit(B.svg_open(W, H))
    P.defs()
    body_and_prints()
    printed_text()
    display(lines, cursor, segments)
    keys()
    emit("</svg>")
    svg = "\n".join(B.out)
    if a.segments_art:
        svg = B.group_art("lcd-segments", PANEL_LCD, P.SEGMENTS_ART_SCALE, ["PCHeros", "PCGothicJP"])
    lcd = dict(PANEL_LCD, cols=COLS, rows=ROWS, matrix_x0=round(MX0, 2), matrix_y0=round(MY0, 2),
               dot_pitch_x=round(DOT_PX, 4), dot_pitch_y=round(DOT_PY, 4), dot_w=DOT, dot_h=DOT)
    B.finish(out, svg, {"size": [W, H], "keys": B.keymap(svg), "lcd": lcd, "segments": SEG_BOX},
             a.keep_svg, a.no_png)


if __name__ == "__main__":
    main()
