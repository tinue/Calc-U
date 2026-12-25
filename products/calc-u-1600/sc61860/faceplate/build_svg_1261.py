#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1261 faceplate (the export model) and of its relatives:
the PC-1260, the PC-1262 and the Japanese PC-1261.

The PC-1261 shares nothing of the PC-140x panel: a wide window with two lines of 24 characters, small grey
keys in three rows of ten with a row of function keys above, a brown numeric block on the right, and one slide
switch for the power and the mode (RSV, PRO, RUN, OFF). Fonts, the output buffer, rich text and the rendering
are in tools/faceplate/svgkit.py.

Geometry: in canvas units, measured on photos of a PC-1261 taken from above, each rectified on the key wells,
which lie on an exact grid (LETTER_X, ROW_Y), and scaled to the plate's 135 x 70 mm. The LCD's cells are fitted
to a photo of 48 lit characters; the indicators are measured on photos taken at an angle, where the unlit dots
and indicators show, tied to the same cells. Seen from above nothing unlit shows, so the art has none of it.
The `-` key is on none of the photos: its place follows from the grid, its `>` from the ROM's key table with
SHIFT [ROM:pc1261/bas-1261.rom@840C].

The other models (--model) have the same body, key wells, window and glass: flat scans of them lie on this grid. The
PC-1260 differs in its name only. The PC-1262 has light keys, a lighter brown, an orange rule and switch panel, and
an outline around the A and Z rows. The Japanese PC-1261 and PC-1260 (1261j, 1260j) have light keys, dark grey number keys on a tinted
area, a bezel without its silver end, no switch panel, no caption GRAD, and its kana right of the keys: with SHIFT
above in red, without below; カナ in the place of SML, and ¥.

Layers (bottom to top):
  case          dark lower case under the plate
  body          aluminium plate, brushed
  print-areas   the grey bands behind the A and Z rows
  lighting      plate shading, bevelled edge
  print-text    the rules between the key rows, the shift symbols, SPC, ON
  display       bezel with logo, window with its captions, LCD background, dots, indicators (off unless lit)
  switch-panel  the dark panel with the switch's print
  mode-switch   the slide switch
  keys          key wells, caps and cap labels; data-x/y/w/h = the key well
  print-japanese  the Japanese PC-1261's kana and ¥

Usage: build_svg_1261.py [--model 1261|1260|1262|1261j|1260j] [--text 'line 1|line 2'] [--cursor ROW,COL]
                         [--segments SHIFT,DEG | all] [--switch run|pro|rsv|off] [--segments-art] [--keep-svg]
                         [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json (key wells by the core's key ids; the dot
grid, two rows of character cells; the indicator boxes by the core's indicator names; the segments' art; the
switch's frame in whole pixels with its position; the lit-LCD palette). Without --text, --cursor and
--segments the LCD is off: the faceplate. --segments-art: every indicator lit on a clear ground, the LCD
rectangle at SEGMENTS_ART_SCALE pixels to a unit, in place of the faceplate.
"""
import argparse
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import realname  # noqa: E402
import svgkit  # noqa: E402
from svgkit import FONT_COND, FONT_JP, FONT_LOGO, FONT_SANS, emit, end, icon, ink_text, layer, rich  # noqa: E402
from lcdfont import FONT  # noqa: E402

W, H = 2592, 1368

# ---------------------------------------------------------------- colours
ALU = "#bcc0c5"
ALU_EDGE = "#8d9298"
BAND = "#8f8b83"            # the grey bands behind the A and Z rows
BEZEL = ("#30241a", "#20170f", "#150e09")
PANEL = "#241b13"           # the switch's panel
SHIFT_INK = "#a25d4b"       # the shift symbols, CA, HELP, P<->NP
PRINT = "#1c1c1c"
WHITE = "#f1f1ef"
LCD = ("#c5c981", "#bbbf76", "#adb16b")
LCD_GRAD_OFFSETS = (0, 0.55, 1)
CAPS = {
    #           face       face-top   skirt      label
    "grey":   ("#b3b0aa", "#c9c7c2", "#827f79", "#161616"),
    "brown":  ("#3b2f1f", "#554732", "#231b11", "#f4f4f2"),
    "orange": ("#cf860c", "#e2a336", "#935c05", "#17110a"),
    "red":    ("#9c1b26", "#b8323c", "#6c1019", "#f6eeee"),
}

# ---------------------------------------------------------------- geometry
PLATE = (16, 14, 2576, 1342)                    # x0, y0, x1, y1
BEZEL_BOX = (86, 48, 2232, 534)
RIM = 2260                                      # the bezel's bright right edge ends here, at the switch's panel
BEZEL_RULE = 157                                # the white line under the logo
FRAME = (168, 173, 2192, 487)                   # the window's bright rim
WINDOW = (184, 187, 2178, 470)                  # the silver mask in it
GLASS = (234, 190, 2141, 420)
SWITCH_PANEL = (2260, 48, 2490, 534)
RULES_X = (87, 2488)                            # the rules under the key rows
BANDS = [(87, 911, 1602, 1077), (87, 1095, 1300, 1259)]

LETTER_X, LETTER_PITCH = 147.8, 152.1           # the ten letter columns' centres
FUNC_X, FUNC_PITCH = 174.9, 219.0               # the function keys'
NUM_X, NUM_PITCH = 1711.6, 228.4                # the numeric block's
ROW_Y, ROW_PITCH = 644.7, 183.3                 # the four rows' centres
LETTER, FUNC, NUM, ENTER = (92, 92.5), (139.5, 92.5), (158.5, 111), (243.7, 92.5)   # wells
ENTER_X = 1441.5

# The LCD: 2 x 24 characters of 5 x 7 dots; a cell every 70 units (6.37 pitches), the lines 90.1 apart. Dots
# fill their pitch but for thin gaps.
CHARS, LINES, CELL_COLUMNS, CELL_ROWS = 24, 2, 5, 7
DOTS_X, DOTS_Y, PITCH, CELL_X, CELL_Y = 424.5, 214.4, 10.99, 70.0, 90.07
DOT = 0.92 * PITCH
# The indicators by the core's names: the words left of the dots, their ink boxes (x0, y0, x1, y1) and what
# they show; the bars above the window's captions, all of one size.
WORDS = {"KANA": ("カナ", (311, 216.5, 350, 241)), "SML": ("SMALL", (272.5, 263, 388, 288)),
         "SHIFT": ("SHIFT", (281, 311, 378.5, 336.5)), "DEF": ("DEF", (300, 359, 359, 384.5))}
WORD_GAP = 6.5                                  # between a word's letters
BARS = {"BUSY": 437, "PRINT": 649, "DEG": 858, "RAD": 996.5, "GRAD": 1135.5, "ERROR": 1348, "BAR": 1489}
BAR_Y, BAR_W, BAR_H = 395, 29.5, 13.5
IND_INK, LCD_DOT_OPACITY, LCD_SEGMENT_OPACITY = "#17222c", 0.92, 0.92
# The window's captions: their ink's left and right; ERROR white in its box.
CAPTIONS = {"BUSY": (411, 495), "PRINT": (617, 712), "DEG": (845, 909), "RAD": (986, 1052), "GRAD": (1112, 1206)}
CAPTION_Y = (435, 458)
ERROR_BOX, ERROR_TEXT = (1305, 426, 1438, 463), (1315, 1429)
GUARD_TEXT = (1565, 435, 2138, 454)

# ---------------------------------------------------------------- models
# What a model has of its own; the others inherit the PC-1261's. `rules`: the printed lines, x0, y0, x1, y1;
# `panel`: the switch's panel, None without; `side`: the bezel's silver end at the right; `well`: a well's edge and floor.
MODELS = {"1261": dict(
    name="Calc-U-1261", japanese=False, alu=ALU, bezel=BEZEL, bezel_box=BEZEL_BOX, side=True, rule=WHITE, caps=CAPS,
    well=("#12100d", "#262320"), bands=BANDS, band=(BAND, 0.54), shift_ink=SHIFT_INK, print=PRINT, panel=PANEL,
    panel_top=None, switch_ink=(WHITE, WHITE), captions=CAPTIONS, frame=None,
    rules=[(RULES_X[0], 897.5 + r * 182, RULES_X[1], 897.5 + r * 182) for r in (-1, 0, 1, 2)])}
MODELS["1260"] = dict(MODELS["1261"], name="Calc-U-1260")
LIGHT_CAPS = dict(CAPS, grey=("#dbd7cd", "#ebe8e0", "#a39d92", "#3d3d40"), orange=("#d09a35", "#e0b45c", "#8f6718", "#46361a"))
MODELS["1262"] = dict(
    MODELS["1261"], name="Calc-U-1262", alu="#cdd0cd", bezel=("#574c42", "#50463c", "#473d34"), rule="#c98a55",
    caps=dict(LIGHT_CAPS, brown=("#574e44", "#6f655a", "#3a322b", "#f6f6f4"), red=("#dc634d", "#e98672", "#a04331", "#fbf3f0")),
    well=("#3b332c", "#2b2520"), bands=[], shift_ink="#8e4f41", print="#4a3d37", panel="#50463c",
    panel_top=("#cd8650", 311.5), switch_ink=("#5a3a22", WHITE),   # above its white line, and below
    frame="M81,895 H1596.5 V1076.5 H1295.5 V1259.5 H81 Z", rules=[(77, 713, 1598, 713)])
MODELS["1261j"] = dict(
    MODELS["1261"], japanese=True, alu="#dbdad3", bezel=("#3c3a36", "#33302c", "#2a2723"), bezel_box=(72, 48, 2256, 534),
    side=False, rule="#5b6cb4", logo_band="#505a68",
    caps=dict(LIGHT_CAPS, brown=("#43484a", "#5a6062", "#292d2f", "#f6f6f4"), red=("#ea5a35", "#f28060", "#ab3a1d", "#fff6f2")),
    well=("#33322e", "#24231f"), bands=[(76, 908, 1598, 1078), (76, 1077, 1285, 1255), (1612, 544, 2529, 1254)],
    band=("#94999a", 0.48), shift_ink="#8f4a40", print="#45413e", panel=None, switch_ink=("#33302e", "#33302e"),
    captions={n: x for n, x in CAPTIONS.items() if n != "GRAD"}, rules=[(77, 713, 1602, 713)])
MODELS["1260j"] = dict(MODELS["1261j"], name="Calc-U-1260")
M = MODELS["1261"]           # selected by build()

# The kana right of the keys: key -> (with SHIFT, without); [] a kana in a frame, · the small kana of the one below;
# the signs in the cells they stand in: ・ the middle dot, 、 。 low signs, ゛ ゜ high ones, 「 」 the brackets, ー the long sound.
KANA_PRINT = {
    "q": ("·", "[ア]"), "w": ("·", "イ"), "e": ("·", "ウ"), "r": ("·", "エ"), "t": ("·", "オ"),
    "y": ("キ", "[カ]"), "u": ("ケ", "ク"), "i": ("[サ]", "コ"), "o": ("ス", "シ"), "p": ("ソ", "セ"),
    "a": ("チ", "[タ]"), "s": ("·", "ツ"), "d": ("ト", "テ"), "f": ("ニ", "[ナ]"), "g": ("ネ", "ヌ"),
    "h": ("[ハ]", "ノ"), "j": ("フ", "ヒ"), "k": ("ホ", "ヘ"), "l": ("ミ", "[マ]"), "eq": ("メ", "ム"),
    "z": ("", "モ"), "x": ("·", "[ヤ]"), "c": ("·", "ユ"), "v": ("·", "ヨ"), "b": ("リ", "[ラ]"),
    "n": ("レ", "ル"), "m": ("ワ", "ロ"), "dot": ("ヲ", "ン"),
    "div": ("・", "、"), "mul": ("「", "」"), "plus": ("゜", "。"), "minus": ("゛", "ー"),
}

SEG_BOX = {}
SEGMENTS_ART_SCALE = 3

# The slide switch: its frame in whole pixels (all of the switch lies in it), the slider's centre by position.
MODE_SWITCH = dict(x=2374, y=156, w=110, h=208)
SLOT = (2393, 170, 2466, 346)
SLIDER_Y = {"rsv": 188, "pro": 234.5, "run": 281, "off": 327.5}
SLIDER_H = 30


# ---------------------------------------------------------------- defs
def defs():
    emit("<defs>")
    emit(f"<style>{svgkit.font_faces()}</style>")
    emit(f"""
{svgkit.PLATE_FILTERS}{svgkit.ALU_LIGHT}<linearGradient id="bezelGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="{M["bezel"][0]}"/><stop offset="0.2" stop-color="{M["bezel"][1]}"/><stop offset="1" stop-color="{M["bezel"][2]}"/>
</linearGradient>
<linearGradient id="sideGrad" x1="0" y1="0" x2="1" y2="0">
  <stop offset="0" stop-color="#e2e6ea"/><stop offset="0.45" stop-color="#b4b9bf"/><stop offset="1" stop-color="#5f6368"/>
</linearGradient>
<linearGradient id="rimGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#8f9399"/><stop offset="0.5" stop-color="#d3d7db"/><stop offset="1" stop-color="#eceff2"/>
</linearGradient>
<linearGradient id="windowGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#a9afb6"/><stop offset="1" stop-color="#c3c8ce"/>
</linearGradient>
<linearGradient id="lcdGrad" x1="0" y1="0" x2="1" y2="0.3">
  <stop offset="{LCD_GRAD_OFFSETS[0]}" stop-color="{LCD[0]}"/>
  <stop offset="{LCD_GRAD_OFFSETS[1]}" stop-color="{LCD[1]}"/>
  <stop offset="{LCD_GRAD_OFFSETS[2]}" stop-color="{LCD[2]}"/>
</linearGradient>
<linearGradient id="lcdShadow" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#000" stop-opacity="0.38"/><stop offset="1" stop-color="#000" stop-opacity="0"/>
</linearGradient>
{svgkit.CAP_SHADE}<linearGradient id="switchGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#5a5248"/><stop offset="0.25" stop-color="#3d372f"/><stop offset="1" stop-color="#1c1813"/>
</linearGradient>
""")
    emit("</defs>")


def rect(box, **attrs):
    x0, y0, x1, y1 = box
    a = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in attrs.items())
    emit(f'<rect x="{x0}" y="{y0}" width="{round(x1 - x0, 2)}" height="{round(y1 - y0, 2)}" {a}/>')


def ink_width(text, cap, stretch, weight, family="PCHeros"):
    """The ink width of a text with capitals `cap` high, stretched `stretch` times in its width."""
    file = svgkit.face(family, weight)[1]
    runs = [(x + b[0], x + b[2]) for x, b in svgkit.glyph_runs(text, file, 100) if b]
    return (max(r[1] for r in runs) - min(r[0] for r in runs)) * cap / cap_height(family, weight) * stretch


def cap_height(family, weight):
    return svgkit.glyph_runs("H", svgkit.face(family, weight)[1], 100)[0][1][3]


def label(cx, cy, text, cap, fill, stretch=1.0, weight=400, family=("PCHeros", FONT_SANS), stroke=0.0, width=None):
    """A text centred on its ink at (cx, cy), its capitals `cap` high, stretched in its width or to `width`."""
    w = width or ink_width(text, cap, stretch, weight, family[0])
    file = svgkit.face(family[0], weight)[1]
    boxes = [b for _, b in svgkit.glyph_runs(text, file, 100) if b]
    k = cap / cap_height(family[0], weight)
    h = (max(b[3] for b in boxes) - min(b[1] for b in boxes)) * k
    ink_text(cx - w / 2, cx + w / 2, cy - h / 2, cy + h / 2, text, fill, weight, family, stroke)


# ---------------------------------------------------------------- body & prints
def body_and_prints():
    x0, y0, x1, y1 = PLATE
    layer("case")
    emit(f'<rect x="{x0 + 4}" y="{y1 - 40}" width="{x1 - x0 - 8}" height="58" rx="14" fill="#141414"/>')
    end()
    emit('<g id="brushed-plate" filter="url(#brushed)">')
    layer("body")
    rect(PLATE, id="plate", rx=24, fill=M["alu"])
    end()
    layer("print-areas")
    for b in M["bands"]:
        rect(b, fill=M["band"][0], fill_opacity=M["band"][1])
    end()
    emit("</g>")
    layer("lighting")
    rect(PLATE, rx=24, fill="url(#aluLight)")
    rect(PLATE, rx=24, fill="none", stroke="#eef1f4", stroke_opacity="0.7", stroke_width="2")
    rect(PLATE, rx=24, fill="none", stroke=ALU_EDGE, stroke_width="1.5")
    end()


def letter_x(i):
    return LETTER_X + i * LETTER_PITCH


def func_x(i):
    return FUNC_X + i * FUNC_PITCH


def num_x(i):
    return NUM_X + i * NUM_PITCH


def row_y(r):
    return ROW_Y + r * ROW_PITCH


# ---------------------------------------------------------------- keys
def key(ident, cx, cy, size, scheme, draw=None):
    """A key well of `size` around (cx, cy), its cap standing in the dark well; draw(x, y, colour) the label."""
    w, h = size
    x, y = round(cx - w / 2, 2), round(cy - h / 2, 2)
    face, face_top, skirt, ink = M["caps"][scheme]
    edge, floor = M["well"]
    big = scheme in ("brown", "red")
    ml, mt, mb = (14, 12, 7) if big else (12, 12, 10)
    bx, by, bw, bh = x + ml, y + mt, w - 2 * ml, h - mt - mb
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    emit(f'<rect x="{x - 1}" y="{y + 1}" width="{w + 2}" height="{h + 2}" rx="13" fill="#ffffff" fill-opacity="0.45"/>')
    emit(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="12" fill="{edge}"/>')
    emit(f'<rect x="{x + 5}" y="{y + 5}" width="{w - 10:.1f}" height="{h - 10:.1f}" rx="8" fill="{floor}"/>')
    emit(f'<rect x="{bx - 2:.1f}" y="{by:.1f}" width="{bw + 5:.1f}" height="{bh + 5:.1f}" rx="5" fill="#000" fill-opacity="0.75" filter="url(#soft2)"/>')
    # the skirt, the bevel towards the light and the face
    emit(f'<rect x="{bx:.1f}" y="{by:.1f}" width="{bw:.1f}" height="{bh:.1f}" rx="4" fill="{skirt}"/>')
    emit(f'<path d="M{bx + 1:.1f},{by + 1:.1f} H{bx + bw - 1:.1f} l-4,8 H{bx + 5:.1f} Z" fill="{face_top}"/>')
    fx, fy, fw, fh = bx + 4, by + 8, bw - 8, bh - 13
    emit(f'<rect x="{fx:.1f}" y="{fy:.1f}" width="{fw:.1f}" height="{fh:.1f}" rx="3" fill="{face}"/>')
    emit(f'<rect x="{fx:.1f}" y="{fy:.1f}" width="{fw:.1f}" height="{fh:.1f}" rx="3" fill="url(#capShade)"/>')
    emit(f'<line x1="{fx + 2:.1f}" y1="{fy + 0.8:.1f}" x2="{fx + fw - 2:.1f}" y2="{fy + 0.8:.1f}" stroke="#fff" stroke-opacity="0.28" stroke-width="1.4"/>')
    if draw:
        draw(fx + fw / 2, fy + fh / 2, ink)
    emit("</g>")


def narrow(text, width, cap=39, stroke=1.6):
    """The function keys' and ENTER's narrow legends."""
    return lambda x, y, ink: label(x, y, text, cap, ink, family=("PCHerosCn", FONT_COND), stroke=stroke, width=width)


def wide(text, cap, stretch=1.24, stroke=1.4):
    """The letters and digits: a wide Helvetica."""
    return lambda x, y, ink: label(x, y, text, cap, ink, stretch, stroke=stroke)


def strokes(d, width):
    """A legend drawn as strokes, `d` a path around the origin."""
    return lambda x, y, ink: emit(f'<path transform="translate({x:.1f} {y:.1f})" d="{d}" fill="none" stroke="{ink}" '
                                  f'stroke-width="{width}"/>')


# SHIFT as engraved, its strokes measured on a close-up of the key: no font has its narrow, evenly thin letters.
SHIFT_LEGEND = ("M-28.6,-9.6 C-28.8,-15 -31,-17.8 -35.6,-17.8 C-40,-17.8 -42.4,-15 -42.4,-10.4 "
                "C-42.4,-1.5 -27.9,-1.5 -27.9,8.8 C-27.9,14.6 -30.6,17.8 -35.4,17.8 C-40.4,17.8 -43,14.4 -43.1,7.6 "
                "M-20.7,-19.5 V19.5 M-7.3,-19.5 V19.5 M-20.7,-0.9 H-7.3 M1,-19.5 V19.5 "
                "M10,19.5 V-17.8 H23.4 M10,0 H23.4 M27,-17.8 H44.8 M35.7,-17.8 V19.5")


def keys():
    layer("keys")
    pic = lambda kind, size: lambda x, y, ink: icon(kind, x, y, size, ink)   # noqa: E731
    arrow = lambda sg: lambda x, y, ink: emit(   # noqa: E731  (thin stem, broad head)
        f'<path d="M{x - 3.5:.1f},{y - 20 * sg:.1f} H{x + 3.5:.1f} V{y + 3 * sg:.1f} L{x + 13:.1f},{y - 1 * sg:.1f} '
        f'L{x:.1f},{y + 21 * sg:.1f} L{x - 13:.1f},{y - 1 * sg:.1f} L{x - 3.5:.1f},{y + 3 * sg:.1f} Z" fill="{ink}"/>')
    func = [("def", "grey", narrow("DEF", 76)), ("shift", "orange", strokes(SHIFT_LEGEND, 3.5)),
            ("down", "grey", arrow(1)), ("up", "grey", arrow(-1)),
            ("left", "grey", pic("left", 37)), ("right", "grey", pic("right", 37)),
            ("brk", "grey", narrow("BRK", 80, stroke=2.6))]
    for i, (n, scheme, draw) in enumerate(func):
        key(n, func_x(i), row_y(0), FUNC, scheme, draw)
    for r, row in enumerate(("QWERTYUIOP", "ASDFGHJKL=", "ZXCVBNM")):
        for i, ch in enumerate(row):
            if ch == "=":
                key("eq", letter_x(i), row_y(r + 1), LETTER, "grey", strokes("M-21,-8 H21 M-21,8 H21", 5))
            else:
                key(ch.lower(), letter_x(i), row_y(r + 1), LETTER, "grey", wide(ch, 35))
    key("spc", letter_x(7), row_y(3), LETTER, "grey")
    key("enter", ENTER_X, row_y(3), ENTER, "grey", narrow("ENTER", 127, 40))
    num = [["7", "8", "9", "cce"], ["4", "5", "6", "div"], ["1", "2", "3", "mul"], ["0", "dot", "plus", "minus"]]
    drawn = {"div": strokes("M-19,25 L19,-25", 6.5), "plus": strokes("M-28,0 H28 M0,-26 V26", 8),
             "minus": strokes("M-28,0 H28", 8), "dot": pic("dot", 56),
             "mul": strokes("M0,-26 V26 M-25,-13 L25,13 M-25,13 L25,-13", 6.5),
             "cce": lambda x, y, ink: (label(x - 23, y, "C", 45, ink, 1.05, stroke=2.0),
                                       label(x + 23, y, "L", 45, ink, 1.05, stroke=2.0))}
    for r, row in enumerate(num):
        for i, n in enumerate(row):
            key(n, num_x(i), row_y(r), NUM, "red" if n == "cce" else "brown", drawn.get(n) or wide(n, 50, 1.26, 2.0))
    end()


# ---------------------------------------------------------------- printed text
def printed_text():
    layer("print-text")
    red, ink = M["shift_ink"], M["print"]
    for x0, y0, x1, y1 in M["rules"]:
        emit(f'<line x1="{x0}" y1="{y0}" x2="{x1}" y2="{y1}" stroke="{ink}" stroke-width="4.5"/>')
    if M["frame"]:
        emit(f'<path d="{M["frame"]}" fill="none" stroke="{ink}" stroke-width="4.5"/>')
    def path(d, cx, cy, width=2.8):
        emit(f'<path transform="translate({cx:.1f} {cy:.1f})" d="{d}" fill="none" stroke="{red}" '
             f'stroke-width="{width}" stroke-linecap="round" stroke-linejoin="miter"/>')
    for i, t, colour, w in ((4, "DEL", red, 74), (5, "INS", red, 62), (6, "ON", ink, 56)):
        label(func_x(i) - 5, 578, t, 29, colour, stroke=0.6, width=w)
    for i, t, w in ((0, "HELP", 99), (1, "SML", 81), (3, "CA", 53)):
        if t == "SML" and M["japanese"]:
            label(num_x(i) - 7, 568.5, "カナ", 28, red, family=("PCGothicJP", FONT_JP), width=62)
            continue
        label(num_x(i) - 7, 568.5, t, 28, red, stroke=0.6, width=w)
    y = 760
    for i, t in enumerate(["!", '"', "#", "$", "%", "&", "?", ":", ",", ";"]):
        x = letter_x(i) - 2
        if t == '"':
            for dx in (-5.5, 5.5):
                emit(f'<path d="M{x + dx - 2.6:.1f},{y - 9} h5.2 l-1.2,19 h-2.8 Z" fill="{red}"/>')
        else:
            small = t in ":,;"
            label(x, y, t, 36 if small else 28, red, weight=700 if small else 400, stroke=0 if small else 0.6)
    path("M-15,10 L0,-9 L15,10", num_x(3) - 6, 755)
    y = 930
    path("M4,-17 Q-9,0 4,17", num_x(0) - 7, y)
    path("M-4,-17 Q9,0 -4,17", num_x(1) - 3, y)
    label(num_x(2) - 7, y, "@", 26, red, stroke=0.6)
    path("M13,-12 L-13,0 L13,12", num_x(3) - 6, y)
    y = 1115
    path("M-17,-9 Q-14,-13 -9,-13 H18 M-7,-13 Q-7,4 -13,14 M7,-13 V8 Q7,15 14,13", num_x(0) - 3, y, 3)
    path("M-23,1 L-18,-1 L-11,13 L-2,-14 H23", num_x(1) - 4, y)
    path("M-13,-12 L13,0 L-13,12", num_x(3) - 6, y)
    label(letter_x(7) - 2, 1127.5, "SPC", 24, ink, stroke=0.6, width=63)
    x, y = ENTER_X - 4, 1128   # P<->NP, 98 wide
    label(x - 41, y, "P", 23, red, stroke=0.6)
    label(x + 30, y, "NP", 23, red, stroke=0.6)
    emit(f'<path d="M{x - 28},{y} l10,-7 v5 h9 v-5 l10,7 l-10,7 v-5 h-9 v5 Z" fill="{red}"/>')
    end()


def japanese_print():
    """The kana right of the keys and ¥, placed by the key wells."""
    layer("print-japanese")
    red, ink = M["shift_ink"], M["print"]

    def lines(d, x, y, colour, width=2.0):
        emit(f'<path transform="translate({x:.1f} {y:.1f})" d="{d}" fill="none" stroke="{colour}" stroke-width="{width}"/>')

    def kana(x, y, text, colour):
        signs = {  # a character cell of 34 x 36, open where its sign stands
            "・": "M-17,-18 h34 v36 h-34 z", "ー": "M-17,-18 h34 v36 h-34 z M-10,0 h20",
            "、": "M-17,2 v-20 h34 v36 h-20", "。": "M-17,2 v-20 h34 v36 h-20",
            "゜": "M-3,-18 h20 v36 h-34 v-20", "゛": "M-3,-18 h20 v36 h-34 v-20",
            "「": "M-19,12 v-26 h16", "」": "M19,-12 v26 h-16"}
        if text == "·":
            emit(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4.6" fill="{colour}"/>')
        elif text in signs:
            lines(signs[text], x, y, colour)
            for d in {"、": ["M-19,10 l8,8"], "゛": ["M-20,-20 l5,8", "M-11,-22 l5,8"]}.get(text, []):
                lines(d, x, y, colour, 4)
            if text == "・":
                emit(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4" fill="{colour}"/>')
            elif text in "。゜":
                emit(f'<circle cx="{x - 15:.1f}" cy="{y + (14 if text == "。" else -14):.1f}" r="5.2" fill="none" '
                     f'stroke="{colour}" stroke-width="2"/>')
        else:
            if text.startswith("["):
                text = text[1]
                lines("M-18,-19 h36 v38 h-36 z", x, y, colour, 1.8)
            emit(f'<text x="{x:.1f}" y="{y + 11.5:.1f}" font-family="{FONT_JP}" font-size="31" fill="{colour}" '
                 f'text-anchor="middle">{text}</text>')

    wells = svgkit.keymap("\n".join(svgkit.out))
    for name, (shifted, plain) in KANA_PRINT.items():
        w = wells[name]
        numeric = w["w"] > LETTER[0]
        x, y = w["x"] + w["w"] / 2 + (105 if numeric else 71), w["y"] + w["h"] / 2
        if shifted:
            kana(x, y - (35 if numeric else 25), shifted, red)
        kana(x, y + (31 if numeric else 28), plain, ink)
    label(num_x(2) - 7, 755, "¥", 26, red, stroke=0.6)
    end()


# ---------------------------------------------------------------- display
def display(text, cursor, segments):
    layer("display")
    x0, y0, x1, y1 = M["bezel_box"]
    emit(f'<rect x="{x0 - 7}" y="{y0 - 5}" width="{x1 - x0 + 14}" height="{y1 - y0 + 9}" rx="6" fill="url(#rimGrad)"/>')
    if M["side"]:
        rect((x1 - 8, y0 - 5, RIM, y1 + 4), fill="url(#sideGrad)")
    rect(M["bezel_box"], rx=5, fill="url(#bezelGrad)")
    if "logo_band" in M:
        rect((x0, y0 + 7, x1, BEZEL_RULE), fill=M["logo_band"])
    emit(f'<path d="M{x0 + 6},{y0 + 9} H{x1 - 4}" stroke="#ffffff" stroke-opacity="0.16" stroke-width="5"/>')
    emit(f'<path d="M{x0 + 4},{y1 - 22} H{x1 - 4}" stroke="#ffffff" stroke-opacity="0.10" stroke-width="4"/>')
    emit(f'<line x1="{x0}" y1="{BEZEL_RULE}" x2="{x1}" y2="{BEZEL_RULE}" stroke="{M["rule"]}" stroke-width="5.5"/>')
    if not realname.draw(WHITE, at=(166, 113)):
        rich(166, 113, M["name"], 62, color=WHITE, family=FONT_LOGO, weight=700, anchor="start", fit=386)
        label(835, 124, "POCKET COMPUTER", 28, WHITE, stroke=0.8, width=414)
    # the window
    rect(FRAME, rx=13, fill="url(#rimGrad)", stroke="#0d0a07", stroke_width="2")
    fx0, fy0, fx1, fy1 = FRAME
    rect((fx0 + 6, fy0 + 6, fx1 - 6, fy1 - 6), rx=9, fill="none", stroke="#6d7177", stroke_width="2.5")
    rect(WINDOW, rx=5, fill="url(#windowGrad)")
    for t, (a, b) in M["captions"].items():
        ink_text(a, b, *CAPTION_Y, t, PRINT, 400, stroke=0.5)
    rect(ERROR_BOX, fill="#141414")
    ink_text(*ERROR_TEXT, *CAPTION_Y, "ERROR", WHITE, 400, stroke=0.5)
    gx0, gy0, gx1, gy1 = GUARD_TEXT
    ink_text(gx0, gx1, gy0, gy1, "MEMORY SAFE GUARD / AUTO POWER OFF", PRINT, 400)
    # the glass, the window's edge around it and its shadow on it
    x0, y0, x1, y1 = GLASS
    rect((x0 - 3, y0 - 2, x1 + 3, y1 + 2), rx=9, fill="#e6e9ec")
    rect(GLASS, id="lcd-bg", rx=7, fill="url(#lcdGrad)")
    emit(f'<rect x="{x0}" y="{y0}" width="{x1 - x0}" height="17" rx="7" fill="url(#lcdShadow)"/>')
    dots(text, cursor)
    indicators(segments)
    end()


def dots(text, cursor):
    on = []
    lines = (text.split("|") if text else []) + [""] * LINES
    for r, line in enumerate(lines[:LINES]):
        for c in range(CHARS):
            glyph = FONT.get(line[c] if c < len(line) else " ", FONT["?"])
            if cursor == (r, c):
                glyph = glyph[:6] + ["11111"]
            on += [(DOTS_X + c * CELL_X + x * PITCH, DOTS_Y + r * CELL_Y + y * PITCH)
                   for y, row in enumerate(glyph) for x, bit in enumerate(row) if bit == "1"]
    d = "".join(f"M{x:.2f},{y:.2f}h{DOT:.2f}v{DOT:.2f}h-{DOT:.2f}z" for x, y in on)
    emit(f'<path id="lcd-on" d="{d}" fill="{IND_INK}" fill-opacity="{LCD_DOT_OPACITY}"/>')


def word(text, box):
    """An indicator's word: bold letters alike scaled to fill the box, WORD_GAP apart."""
    x0, y0, x1, y1 = box
    if not text.isascii():
        ink_text(x0, x1, y0, y1, text, IND_INK, 400, ("PCGothicJP", FONT_JP), stroke=1.8)
        return
    file = svgkit.face("PCHeros", 700)[1]
    widths = [b[2] - b[0] for _, b in svgkit.glyph_runs(text, file, 100)]
    k = (x1 - x0 - (len(text) - 1) * WORD_GAP) / sum(widths)
    for ch, w in zip(text, widths):
        ink_text(x0, x0 + w * k, y0, y1, ch, IND_INK, 700)
        x0 += w * k + WORD_GAP


def indicators(segments):
    emit('<g id="lcd-segments">')
    boxes = {n: (t, b) for n, (t, b) in WORDS.items()}
    boxes |= {n: ("", (x, BAR_Y, x + BAR_W, BAR_Y + BAR_H)) for n, x in BARS.items()}
    for name, (text, (x0, y0, x1, y1)) in boxes.items():
        SEG_BOX[name] = dict(x=x0, y=y0, w=round(x1 - x0, 2), h=round(y1 - y0, 2), caption=text)
        emit(f'<g id="seg-{name}" class="segment" opacity="{LCD_SEGMENT_OPACITY if name in segments else 0}">')
        if text:
            word(text, (x0, y0, x1, y1))
        else:
            rect((x0, y0, x1, y1), fill=IND_INK)
        emit("</g>")
    emit("</g>")


# ---------------------------------------------------------------- the slide switch
def mode_switch(position):
    layer("switch-panel")
    x0, y0, x1, y1 = SWITCH_PANEL
    if M["panel"]:
        rect(SWITCH_PANEL, fill=M["panel"])
    if M["panel_top"]:
        colour, foot = M["panel_top"]
        rect((x0, y0, x1, foot), fill=colour)
        rect((x0, foot, x1, foot + 5), fill=WHITE)
    on_ink, off_ink = M["switch_ink"]
    line = lambda ink: f'fill="none" stroke="{ink}" stroke-width="4"'   # noqa: E731
    for t, (x0, y0, x1, y1), width in (("ON", (2380, 106, 2477, 149), 56), ("OFF", (2381, 372, 2477, 414), 78)):
        ink = on_ink if t == "ON" else off_ink
        emit(f'<rect x="{x0}" y="{y0}" width="{x1 - x0}" height="{y1 - y0}" {line(ink)}/>')
        label((x0 + x1) / 2, (y0 + y1) / 2, t, 28, ink, stroke=0.8, width=width)
    for t, p, width in (("RSV", "rsv", 79), ("PRO", "pro", 79), ("RUN", "run", 79)):
        label(2321, SLIDER_Y[p] + 0.5, t, 27, on_ink, stroke=0.8, width=width)
    on, off = "M2380,128 H2368 V285 H2374 M2368,188 H2374 M2368,235 H2374", "M2368,330 V393 H2381"
    for d, ink in ([(f"{on} {off}", on_ink)] if on_ink == off_ink else [(on, on_ink), (off, off_ink)]):
        emit(f'<path d="{d}" {line(ink)}/>')
    end()
    layer("mode-switch")
    f = MODE_SWITCH
    emit(f'<rect x="{f["x"] + 1}" y="{f["y"] + 1}" width="{f["w"] - 2}" height="{f["h"] - 2}" rx="13" fill="#3a3025"/>')
    emit(f'<rect x="{f["x"] + 8}" y="{f["y"] + 7}" width="{f["w"] - 16}" height="{f["h"] - 14}" rx="8" fill="#120d09"/>')
    x0, y0, x1, y1 = SLOT
    rect(SLOT, rx=3, fill="#4a443c")
    emit(f'<rect x="{x0}" y="{y0}" width="{x1 - x0}" height="9" fill="#000" fill-opacity="0.45"/>')
    y = SLIDER_Y[position] - SLIDER_H / 2
    emit(f'<rect x="{x0 - 5}" y="{y + 4:.1f}" width="{x1 - x0 + 10}" height="{SLIDER_H}" rx="5" fill="#000" fill-opacity="0.55"/>')
    emit(f'<rect x="{x0 - 5}" y="{y:.1f}" width="{x1 - x0 + 10}" height="{SLIDER_H}" rx="5" fill="url(#switchGrad)"/>')
    emit(f'<path d="M{x0 - 1},{y + 2:.1f} H{x1 + 1}" stroke="#ffffff" stroke-opacity="0.35" stroke-width="2"/>')
    end()


def build(text="", cursor=None, segments=frozenset(), position="run", model="1261"):
    """The SVG and its layout."""
    global M
    M = MODELS[model]
    svgkit.out.clear()
    SEG_BOX.clear()
    emit(svgkit.svg_open(W, H))
    defs()
    body_and_prints()
    printed_text()
    display(text, cursor, segments)
    mode_switch(position)
    keys()
    if M["japanese"]:
        japanese_print()
    emit("</svg>")
    svg = "\n".join(svgkit.out)
    x0, y0, x1, y1 = GLASS
    lcd = dict(x=x0, y=y0, w=x1 - x0, h=y1 - y0, dots_x0=DOTS_X, dots_y0=DOTS_Y, dot_pitch=PITCH, dot=round(DOT, 3),
               chars=CHARS, lines=LINES, cell_columns=CELL_COLUMNS, cell_rows=CELL_ROWS, cell_x=CELL_X, cell_y=CELL_Y)
    return svg, {"size": [W, H], "keys": svgkit.keymap(svg), "lcd": lcd, "segments": dict(SEG_BOX),
                 "segments_art": dict(file=f"pc{model}-segments.webp", scale=SEGMENTS_ART_SCALE),
                 "power_switch": dict(MODE_SWITCH, position=position),
                 "palette": dict(ink=IND_INK, dot_opacity=LCD_DOT_OPACITY)}


INDICATORS = (*WORDS, *BARS)


def segments_art(model="1261"):
    """The SVG of the segments' art and the layout: every indicator lit, nothing else, on a clear ground; the
    glass at SEGMENTS_ART_SCALE pixels to a unit."""
    _, layout = build(segments=frozenset(INDICATORS), model=model)
    return svgkit.group_art("lcd-segments", layout["lcd"], SEGMENTS_ART_SCALE, ["PCHeros", "PCGothicJP"]), layout


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", choices=MODELS, default="1261")
    ap.add_argument("--text", default="", help="LCD text, its lines separated by | (default: LCD off)")
    ap.add_argument("--cursor", default="", help="ROW,COL of the cursor (default: none)")
    ap.add_argument("--segments", default="", help="lit indicators, e.g. SHIFT,DEG, or all")
    ap.add_argument("--switch", choices=tuple(SLIDER_Y), default="run", help="the slide switch's position")
    ap.add_argument("--segments-art", action="store_true", help="the segments' art in place of the faceplate")
    realname.option(ap)
    ap.add_argument("--keep-svg", action="store_true")
    ap.add_argument("--no-png", action="store_true")
    ap.add_argument("-o", "--out", required=True)
    a = ap.parse_args()
    realname.choose(a)
    cursor = tuple(int(v) for v in a.cursor.split(",")) if a.cursor else None
    segments = set(INDICATORS) if a.segments == "all" else set(a.segments.split(",")) - {""}
    if segments - set(INDICATORS):
        ap.error(f"no such indicator: {', '.join(sorted(segments - set(INDICATORS)))}")
    svg, layout = segments_art(a.model) if a.segments_art else build(a.text, cursor, segments, a.switch, a.model)
    svgkit.finish(a.out, svg, layout, a.keep_svg, a.no_png)


if __name__ == "__main__":
    main()
