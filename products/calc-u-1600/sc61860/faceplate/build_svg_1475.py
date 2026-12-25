#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1475 faceplate, of the Japanese PC-1475 and of the PC-1470U.

The PC-1475 has the PC-1403's kinds of keys on a plate of its own: a window with two lines of 24 characters, its
indicators above them and its mode bars below, a QWERTY block with SHIFT, DEF and SML in front of it and a second
SHIFT, three rows of function keys and a brown numeric block on the right. Fonts, the output buffer, rich text and
the rendering are in tools/faceplate/svgkit.py; the shapes of the glass's ( ) and 小 are platekit.py's.

Geometry: in canvas units, measured on a photo of a PC-1475 taken from above, rectified on the plate's edges and
printed frames and scaled to the plate's 182 x 72 mm; the key wells lie on exact grids. The glass is measured on
two photos of a lit display, one of them with every dot and indicator on, each rectified on the dot grid. The grid's
place in the window: across it is centred, which puts the bars as far left of their ticks as on the PC-1403H;
its height is that of the photo taken nearly from above, less an estimate of its parallax.

The Japanese PC-1475 (--model 1475j) and the PC-1470U (--model 1470u, of the Japanese universities' co-operative) have
the same key wells, frames and glass, checked on flat scans rectified on the wells. Their own (MODELS) are three keys
for the conversion of Roman letters to kana between BRK and the matrix keys, the Japanese print and the colours; the
PC-1470U's mode keys are AER and BASIC (CAL is SHIFT AER), its areas and function keys are dark, its other keys cream,
a dark band is behind the captions of the upper key row, its window is black with light captions between short rules.
Its indicators are the glass's of the PC-1475, with AER where that one has RSV.

Layers (bottom to top):
  case          dark lower case under the plate
  body          aluminium plate, brushed
  print-areas   the tinted areas: power switch, function keys, the statistics symbols' bands
  lighting      plate shading, bevelled edge
  print-lines   the printed frames and bars
  print-text    printed labels
  display       bezel with logo, orange rule and badge, window with its captions, LCD background, dots,
                indicators (off unless lit)
  power-switch  the POWER slide switch
  keys          key wells, caps and cap labels; data-x/y/w/h = the key well

Usage: build_svg_1475.py [--model 1475|1475j|1470u] [--text 'line 1|line 2'] [--cursor ROW,COL]
                         [--segments SHIFT,DE,G,RUN | all] [--power on|off] [--segments-art]
                         [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json (key wells, the right SHIFT as `shift-right`; the
dot grid, two rows of character cells; the indicator boxes; the segments' art; the power switch's frame; the
lit-LCD palette). Without --text, --cursor and --segments the LCD is off: the faceplate. --segments-art: every
indicator lit on a clear ground, the LCD rectangle at SEGMENTS_ART_SCALE pixels to a unit, in place of the faceplate.
"""
import argparse
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import realname  # noqa: E402
import svgkit  # noqa: E402
from build_svg import word_letters  # noqa: E402
from lcdfont import FONT  # noqa: E402
from platekit import label as ink_label, paren, small_strokes  # noqa: E402
from svgkit import (FONT_COND, FONT_JP, FONT_LOGO, FONT_SANS, emit, end, icon, ink_text, layer,  # noqa: E402
                    rich)

W, H = 2592, 1048

# ---------------------------------------------------------------- colours
ALU = "#bcc0c5"
ALU_EDGE = "#8d9298"
TINT = "#a9aaa9"            # the tinted areas
BEZEL = ("#45352c", "#35281f", "#241a14")
ORANGE = "#f47a2c"          # the bezel's rule and the badge's ground
BADGE_INK = "#3a1510"
SHIFT_INK = "#a4552f"       # the shift symbols
BAR = "#8a4a30"             # the brown bars behind RSV, MATRIX and STAT
BLUE = "#3a72dc"            # x->M, RM, M+
PRINT = "#1e1e1e"
WHITE = "#f1f1ef"
LCD = ("#bfc79c", "#b3bc90", "#a6af85")
LCD_GRAD_OFFSETS = (0, 0.55, 1)
CAPS = {
    #           face       face-top   skirt      label
    "grey":   ("#c1c0bb", "#d3d2cd", "#96958f", "#141414"),
    "brown":  ("#46362a", "#5e4b3c", "#2d2219", "#f4f3ef"),
    "green":  ("#23694b", "#37805f", "#174a34", "#e8f0ea"),
    "orange": ("#f0a01a", "#f7b746", "#bf7a0c", "#8a4a16"),
    "red":    ("#e2403e", "#ee605b", "#ac2826", "#ffffff"),
}
# The characters of the Japanese models' print that are not among svgkit.JAPANESE.
KANJI = "倍精度逆行列転置式乗連立方程残差演算数統計指対次回帰小文べき"

# ---------------------------------------------------------------- models
# What a model has of its own; the PC-1470U's inherit the Japanese PC-1475's.
MODELS = {"1475": dict(
    name="Calc-U-1475", japanese=False, coop=False, tint=TINT, bezel=BEZEL, rule=ORANGE, shift_ink=SHIFT_INK, area_ink=PRINT,
    area_shift_ink=SHIFT_INK, caps=CAPS, function_keys="grey", number_keys="brown", name_y=71, name_w=338)}
MODELS["1475j"] = dict(
    MODELS["1475"], japanese=True, tint="#aab2b4", bezel=("#565452", "#4a4846", "#403e3c"), rule="#96aee2",
    caps=dict(CAPS, brown=("#3b3936", "#4f4c49", "#272523", "#f4f3ef"), orange=("#eaa41f", "#f3b94c", "#b47a10", "#7d4a16")))
MODELS["1470u"] = dict(
    MODELS["1475j"], name="Calc-U-1470U", coop=True, tint="#535456", bezel=("#626365", "#58595b", "#4c4d4f"), rule=None, shift_ink="#8c4a34",
    area_ink="#f1f1ef", area_shift_ink="#dc9a3c", function_keys="dark", number_keys="cream", name_y=92, name_w=345,
    caps=dict(MODELS["1475j"]["caps"], grey=("#ebe4d8", "#f7f2e9", "#bdb6aa", "#3f4043"),
              cream=("#ebe4d8", "#f7f2e9", "#bdb6aa", "#4b4c4f"), dark=("#474747", "#5b5b5b", "#2c2c2c", "#f6f6f4")))
M = MODELS["1475"]           # selected by build()
BAND_TINT = "#b3bbbb"        # the PC-1470U's light bands: the statistics symbols', the matrix and regression keys'

# ---------------------------------------------------------------- geometry
PLATE = (15.6, 15.6, 2574, 1022.4)              # x0, y0, x1, y1
BEZEL_BOX = (246, 33, 1612, 460)
BEZEL_END = 17                                  # the bezel's silver end at either side
RULE = (104, 113)                               # the orange rule; it widens to the badge's ground at the right
BADGE_GROUND = (1200, 1262, 56)                 # the slope's foot and head, the ground's top
RECESS = (333, 124, 1523, 418)
MASK = (363, 140, 1498, 405)                    # the silver mask in the recess
GLASS = (413, 156, 1440, 365)
AREAS = [(55, 43, 224, 442), (1629, 42, 2550, 391)]
BANDS_X, BANDS_Y = (1677, 2196), [(398, 430), (541, 580), (690, 721), (838, 878)]
STAT_CALC_BAND = (654, 966, 1361, 1009)

# Key wells: the QWERTY block's ten columns after the one of SHIFT, DEF and SML; the function keys; the numeric block.
QX, QY = [100 + 141.3 * i for i in range(11)], [511.5 + 126.9 * i for i in range(4)]
FX, FY = [1700 + 143.1 * i for i in range(6)], [81.5 + 115.5 * i for i in range(3)]
NX, NY = [1698.5 + 171.4 * i for i in range(5)], [434 + 149.5 * i for i in range(4)]
SMALL, BIG, ENTER_W = (107, 69), (137, 97), 248.3
POWER_SWITCH = dict(x=94, y=218, w=82, h=86)    # the slide switch's frame, in whole pixels; all of it lies in it

# The LCD: 2 x 24 characters of 5 x 7 dots, a cell every 6 pitches, the lines 67.3 apart.
CHARS, LINES, CELL_COLUMNS, CELL_ROWS = 24, 2, 5, 7
DOTS_X, DOTS_Y, PITCH_X, PITCH_Y, CELL_X, CELL_Y = 440.0, 206.9, 6.82, 8.5, 40.92, 67.3
DOT_W, DOT_H = 0.92 * PITCH_X, 0.93 * PITCH_Y
# The indicators by their names (those of the PC-1403's core, and DBL, RSV and BATT): their ink's left and right.
TOP_INK = (173.0, 194.0)
TOP = {"BUSY": (440.5, 502), "DBL": (521, 566), "DEF": (583, 628), "SHIFT": (654, 725), "KANA": (769, 801),
       "SMALL": (845, 873), "SML": (887, 933), "DE": (990, 1019), "G": (1023, 1037), "RAD": (1040.5, 1086.5),
       "HYP": (1165, 1209.5), "(": (1226, 1234), ")": (1250, 1258), "M": (1293, 1318), "E": (1322.5, 1335.5),
       "BATT": (1361, 1413)}
# Words of the same letters; DE, G and RAD are set as the one word they make lit together.
WORDS = {"DEGRAD": ("DE", "G", "RAD")} | {n: (n,) for n in ("BUSY", "DBL", "DEF", "SHIFT", "SML", "HYP", "E")}
INVERTED = {"M": (3.4, 3.0), "BATT": (3.0, 3.2)}   # light letters in a box: their inset
CAPTIONS_JP = {"KANA": "カナ", "SMALL": "小"}
LETTER_GAP, PAREN_STROKE = 3.8, 3.4
BARS = {"CAL": 527.5, "RSV": 628.5, "RUN": 741.5, "PRO": 824.0, "MATRIX": 1193.0, "STAT": 1274.0, "PRINT": 1355.0}
BAR_Y, BAR_W, BAR_H = 346, 19.2, 10.4
IND_INK, INVERTED_INK, LCD_DOT_OPACITY, LCD_SEGMENT_OPACITY = "#171c2c", "#b9c194", 0.93, 0.92
# The mask's print: the ticks' centres, the captions' ink, BASIC light in its box, the bracket from RUN into it.
TICKS = {"CAL": 531, "RSV": 632, "RUN": 745, "PRO": 827, "MATRIX": 1196, "STAT": 1277, "PRINT": 1358.5}
CAPTIONS = {"CAL": (509, 551), "RSV": (609, 654), "RUN": (721.5, 768.5), "PRO": (803.5, 850), "MATRIX": (1153, 1238),
            "STAT": (1250.5, 1303), "PRINT": (1323.5, 1392.5)}
CAPTION_Y, BASIC_BOX, BASIC_INK = (381.5, 397.5), (868, 373.5, 945, 401), (873.5, 941.5)
TICK_W, TICK_FOOT, BRACKET = 4.6, 375.5, (373, 3)
# The PC-1470U's: AER in RSV's place, short rules between the captions, BASIC's box further right.
COOP_AER = (609, 655)
COOP_RULES, COOP_RULES_Y = (480, 581, 681, 705, 786, 869, 1147, 1244.5, 1311.5, 1407), (370, 401)
COOP_BASIC_BOX, COOP_BASIC_INK = (885, 374, 967, 401), (890, 962)

SEG_BOX = {}
SEGMENTS_ART_SCALE = 3


# ---------------------------------------------------------------- defs
def defs():
    emit("<defs>")
    emit(f"<style>{svgkit.font_faces(extra=KANJI if M['japanese'] else '')}</style>")
    emit(f"""
{svgkit.PLATE_FILTERS}{svgkit.ALU_LIGHT}<linearGradient id="bezelGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="{M["bezel"][0]}"/><stop offset="0.2" stop-color="{M["bezel"][1]}"/><stop offset="1" stop-color="{M["bezel"][2]}"/>
</linearGradient>
<linearGradient id="bezelRim" x1="0" y1="0" x2="1" y2="0">
  <stop offset="0" stop-color="#eef1f4"/><stop offset="0.5" stop-color="#b4b9bf"/><stop offset="1" stop-color="#777c82"/>
</linearGradient>
<linearGradient id="maskGrad" x1="0" y1="0" x2="1" y2="0">
  <stop offset="0" stop-color="#777d80"/><stop offset="0.45" stop-color="#a3a8aa"/><stop offset="1" stop-color="#7b8184"/>
</linearGradient>
<linearGradient id="lcdGrad" x1="0" y1="0" x2="1" y2="0.3">
  <stop offset="{LCD_GRAD_OFFSETS[0]}" stop-color="{LCD[0]}"/>
  <stop offset="{LCD_GRAD_OFFSETS[1]}" stop-color="{LCD[1]}"/>
  <stop offset="{LCD_GRAD_OFFSETS[2]}" stop-color="{LCD[2]}"/>
</linearGradient>
<linearGradient id="lcdShadow" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#000" stop-opacity="0.45"/><stop offset="1" stop-color="#000" stop-opacity="0"/>
</linearGradient>
{svgkit.CAP_SHADE}<linearGradient id="switchGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#3a3a3a"/><stop offset="1" stop-color="#151515"/>
</linearGradient>
""")
    emit("</defs>")


def rect(box, **attrs):
    x0, y0, x1, y1 = box
    a = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in attrs.items())
    emit(f'<rect x="{x0}" y="{y0}" width="{x1 - x0:g}" height="{y1 - y0:g}" {a}/>')


# ---------------------------------------------------------------- body & prints
def coop_areas():
    """The PC-1470U's dark band behind the captions of the upper key row, under the bezel."""
    return [(83, 446, 1675, 502.5), (1629, 396.5, 1675, 502.5)]


def jp(x, y, text, width, colour=PRINT, cap=27, stroke=0.6):
    """A Japanese label around (x, y), its ink `width` wide."""
    ink_label(x, y, text, cap, colour, family="jp", width=width, stroke=stroke)


def body_and_prints():
    x0, y0, x1, y1 = PLATE
    layer("case")
    rect((x0 + 4, y1 - 40, x1 - 4, y1 + 18), rx=14, fill="#141414")
    end()
    emit('<g id="brushed-plate" filter="url(#brushed)">')
    layer("body")
    rect(PLATE, id="plate", rx=26, fill=ALU)
    end()
    layer("print-areas")
    for box in AREAS + coop_areas() * M["coop"]:
        rect(box, fill=M["tint"])
    for box in [*((BANDS_X[0], a, BANDS_X[1], b) for a, b in BANDS_Y),
                *([(222, 966, 642.5, 1009), (654, 966, 1366, 1009)] if M["coop"] else [STAT_CALC_BAND])]:
        rect(box, fill=BAND_TINT if M["coop"] else M["tint"])
    end()
    emit("</g>")
    layer("lighting")
    rect(PLATE, rx=26, fill="url(#aluLight)")
    rect(PLATE, rx=26, fill="none", stroke="#eef1f4", stroke_opacity="0.7", stroke_width="2")
    rect(PLATE, rx=26, fill="none", stroke=ALU_EDGE, stroke_width="1.5")
    end()
    layer("print-lines")
    if M["coop"]:
        rect((114, 471.5, 190, 495.5), fill=M["area_shift_ink"])                 # CAL
        rect((2413, 162.5, 2510, 193.5), fill="#eceeed")                          # TITLE
        rect((936, 468, 1212, 502), fill=M["area_shift_ink"])                    # MATRIX
        for x in (366, 508, 934, 1214, 1498):
            rect((x - 1.3, 466, x + 1.3, 502.5), fill="#e6e8e8")
    else:
        rect((258, 473, 331, 502), fill=BAR)
        rect((934, 468, 1207, 501), fill=BAR)
    if M["japanese"] and not M["coop"]:
        rect((510, 468, 927, 501), fill="#3f3d3b")
    rect((2359, 841, 2531, 875), fill=BAR)
    if not M["coop"]:
        rect((219.5, 966, 643.5, 1008.5), fill="#4a4845" if M["japanese"] else "#2b2522")
    foot = 1010
    d = ["M105,467 H83 V588 H364 V467 H200",                 # MODE
         "M934,467 H1207.5 V588 H934 Z M934,502 H1207.5",    # MATRIX, above
         f"M221,{foot - 3} V721 H643 V{foot - 3}",           # MATRIX, below
         f"M653,{foot} V846.5 H1362 V{foot}",                # STAT CALC
         f"M1675,{foot} V396 H2197.5 V{foot}",               # the numeric block
         f"M2359,{foot} V840 H2531 V{foot} M2359,876 H2531",  # STAT
         f"M652,{foot} H2532.5"]
    if M["coop"]:
        d[:3] = ["M83,502.5 V588 H366 V502.5", "M508,502.5 V588 H927 V502.5", "M934,502.5 V588 H1212 V502.5",
                 f"M221,{foot} V721 H643 V{foot} Z"]
        d[4] = f"M653,{foot} V721 H1367 V{foot}"
    elif M["japanese"]:
        d.append("M510,467 H927 V588 H510 Z")
    emit(f'<path fill="none" stroke="{PRINT}" stroke-width="3" d="{" ".join(d)}"/>')
    end()


def printed_text():
    layer("print-text")
    red, area_ink, japanese, coop = M["shift_ink"], M["area_ink"], M["japanese"], M["coop"]

    def text(x, y, segs, size=28.5, color=None, **kw):
        """A label, the middle of its capitals at y."""
        rich(x, y, segs, size, color=color or red, vcap=True, **dict(dict(weight=400), **kw))

    for t, y in (("POWER", 134), ("ON", 191), ("OFF", 327)):
        text(138, y, t, 30, area_ink)
    if coop:
        text(294, 484, "MODE", 29, WHITE)
        ink_text(119, 186, 474, 493, "CAL", "#5b4526", 400)
        ink_text(1003, 1138, 474, 495.5, "MATRIX", "#5b4526", 400)
        ink_text(2417.5, 2505.5, 167.5, 189, "TITLE", "#3a3b3d", 400)
    else:
        text(152, 467, "MODE", 29, PRINT)
    # the light labels in their bars, by their ink: nearer to the bar's top than to its foot
    # (the right edges allow for the browser's kerning, 2 to 6 units a word)
    for t, *ink in (("RSV", 262, 329, 476, 499), ("MATRIX", 1007, 1135.5, 474, 495.5),
                    ("MATRIX", 360.5, 510.5, 974, 1000), ("STAT", 2406.5, 2489, 846, 868)):
        if japanese and (ink[0] == 360.5 or coop and t != "STAT"):
            continue
        ink_text(*ink, t, WHITE, 400, stroke=0.5)
    text(QX[2] + 53, 484, "ON", 29, WHITE if coop else PRINT)
    # |<- and ->| above the cursor keys
    for bar, tail, head in ((1257, 1299, 1265), (1446, 1403, 1438)):
        s, ink = 1 if tail > head else -1, M["area_shift_ink"] if coop else red
        emit(f'<path d="M{bar},473.5 V493.5 M{tail},483.5 H{head + 12 * s}" fill="none" stroke="{ink}" stroke-width="2.8"/>'
             f'<path d="M{head},483.5 l{16 * s},-5 v10 z" fill="{ink}"/>')
    if japanese:
        japanese_print()
    for i, t in enumerate("!\"#$%&?@:;"):
        x, y = QX[i + 1] + 53, 616.5
        if t == '"':
            emit(f'<path d="M{x - 7},605 h4 l-0.8,15 h-2.4 Z M{x + 3},605 h4 l-0.8,15 h-2.4 Z" fill="{red}"/>')
        else:
            low = t in ":;"      # without a capital's height: larger, and lifted to the row's middle
            text(x - 3 * low, y - 3.5 * low, t, 28 if t == "@" else 36 if low else 33)
    for i, (a, b) in enumerate((("INV", "SQU"), ("TRN", "EQU"), ("DET", "RESID"))):
        if not japanese:
            text(QX[i + 1] + 52, 744, a, 32, PRINT)
            text(QX[i + 1] + 52, 870, b, 32, PRINT)
    text(QX[9] + 52, 746, "STO", 32, PRINT)
    text(QX[10] + 53, 746, "RCL", 32, PRINT)
    for i, t in enumerate(("r", "a", "b", "c", "d") if coop else ("r", "a", "b")):
        if coop:
            text(QX[i + 4] + 120, 918, t, 30, weight=700)
        else:
            text(QX[i + 4] + 50, 870, t, 32, weight=700)
    for i, t in enumerate(("x", "y")):
        x, y = (QX[i + 5], 741.5) if coop else (QX[i + 7], 867.5)
        ink = PRINT if coop else red
        text(x + 45, y, [(t, "ib" if japanese else "i")], 36, ink)
        emit(f'<path d="M{x + 60:.1f},{y - 7.5:g} l-3,9" stroke="{ink}" stroke-width="3.4"/>')
    if not japanese:
        text(1139, 987, "FREQ", 33, PRINT, fit=93)
        text(1280, 987, "STAT CALC", 34, PRINT, family=FONT_COND, fit=146)
    # P<->NP above ENTER
    x, y = 1492, 875
    text(x - 39, y, "P", 27)
    text(x + 22, y, "NP", 27, fit=36)
    emit(f'<path d="M{x - 27},{y} l9,-6.5 v4.5 h9 v-4.5 l9,6.5 l-9,6.5 v-4.5 h-9 v4.5 Z" fill="{red}"/>')

    # the function keys: the shift symbols, and the hexadecimal digits right of them
    red = M["area_shift_ink"]
    rows = [(63, ["archyp", [("sin", ""), ("−1", "^")], [("cos", ""), ("−1", "^")], [("tan", ""), ("−1", "^")], "TAB", "CA"]),
            (178, [[("→", "sab"), ("DEC", "")], [("→", "sab"), ("D.MS", "")], [("e", "i"), ("x", "i^")],
                   [("10", ""), ("x", "i^")], [("→", "sab"), ("r", "i"), ("θ", "")], None]),
            (294, [[("π", "i")], None, None, "%", [("→", "sab"), ("xy", "i")], [("n", "i"), ("!", "")]])]
    centres = [[1750, 1895, 2039, 2183, 2326, 2464], [1750, 1893, 2011, 2161, 2325, None],
               [1718, None, None, 2152, 2325, 2465]]
    for (y, row), xs in zip(rows, centres):
        for x, segs in zip(xs, row):
            if segs:
                italic = not isinstance(segs, str) and any(flags == "i" for _, flags in segs)   # low letters: lifted
                text(x, y - 3 * italic, segs, 32 if italic else 28.5)
    for x, y, t in ((2075, 178, "E"), (2217, 178, "F"), (1783, 294, "A"), (1930, 294, "B"), (2072, 294, "C"), (2216, 294, "D")):
        text(x, y, t, 28.5, area_ink)
    for x, w, index, radicand in ((1862, 22, ("x", "i"), "y"), (2008, 22, ("3", ""), "")):   # the two roots
        text(x - 6, 286, [index], 21)
        emit(f'<path d="M{x + 1},296 l3.5,-2 l5,11 l6,-22 h{w}" fill="none" stroke="{red}" stroke-width="2.2"/>')
        if radicand:
            text(x + 26, 295, [(radicand, "i")], 24)

    # the numeric block
    red = M["shift_ink"]
    sums = [["n", [("Σ", ""), ("x", "i")], [("Σ", ""), ("x", "i"), ("2", "^")], "DRG"],
            [[("Σ", ""), ("xy", "i")], [("Σ", ""), ("y", "i")], [("Σ", ""), ("y", "i"), ("2", "^")], "<"],
            [[("x", "i")], [("S", ""), ("x", "i")], [("σ", ""), ("x", "i")], ">"],
            [[("y", "i")], [("S", ""), ("y", "i")], [("σ", ""), ("y", "i")], "^"]]
    for y, row in zip((414, 560, 710, 857), sums):
        for x, segs in zip((1764, 1937, 2110, 2281), row):
            if segs in ("<", ">", "^"):      # flat chevrons, drawn
                d = {"<": "M10,-9 L-10,0 L10,9", ">": "M-10,-9 L10,0 L-10,9", "^": "M-9,10 L0,-10 L9,10"}[segs]
                emit(f'<path transform="translate({x},{y})" d="{d}" fill="none" stroke="{red}" stroke-width="2.8"/>')
                continue
            text(x, y, segs, 30, weight=700 if segs == "n" else 400)
            if segs in ([("x", "i")], [("y", "i")]):   # the mean's bar
                emit(f'<path d="M{x - 5},{y - 8} h15" stroke="{red}" stroke-width="2.4"/>')
    text(2448, 412, [("x", "ib"), ("→", "sab"), ("M", "b")], 32, BLUE, weight=700)
    text(2448, 561, "RM", 32, BLUE, weight=700)
    text(2445, 712, "M+", 32, BLUE, weight=700)
    end()


def japanese_print():
    """The Japanese models' labels, their places and widths by the scans."""
    y = 484.5                                       # Roman letters to kana
    jp(620, y, "ローマ字", 121, WHITE)
    jp(818, y, "カナ変換", 125, WHITE)
    emit(f'<path d="M700,{y - 1.8} H722 V{y - 6} L737,{y} L722,{y + 6} V{y + 1.8} H700 Z" fill="{WHITE}"/>')
    x = [q + 51 for q in QX]
    jp(x[0], 871, "小文字", 87)
    for i, (a, wa, b, wb) in enumerate((("逆行列", 86, "2乗", 52), ("転置", 54, "連立方程式", 144), ("行列式", 86, "残差", 56))):
        jp(x[i + 1], 744, a, wa)
        jp(x[i + 1], 871, b, wb)
    if M["coop"]:
        jp(x[0] + 4, 744, "タイマー", 100)
        for i, t in ((4, "度数"), (7, "指数"), (8, "対数")):
            jp(x[i], 744, t, 55)
        for i, (t, w) in enumerate((("べき乗", 83), ("逆数", 55), ("3次", 52), ("2次", 51), ("1次", 41))):
            jp(x[i + 4], 871, t, w)
        jp(434, 989, "行列演算", 126)
        jp(1000, 989, "回帰計算", 126)
    else:
        jp(434, 989, "行列演算", 126, WHITE)
        jp(1146, 989, "度数", 54)
        jp(1286, 989, "統計計算", 112)


# ---------------------------------------------------------------- keys
def cap_geom(x, y, w, h):
    ml, mr = (6, 13) if h > 90 else (4.5, 12)
    return x + ml, y + h * 0.06, w - ml - mr, h * 0.83


# The signs of the numeric block, drawn as on the caps, around the cap's centre: strokes (path, width) and dots.
SIGNS = {
    "div": ([("M-38,-1 H9", 8), ("M13,20 L37,-7", 5)], [(-14.5, -18, 6.5), (-14.5, 16, 6.5)]),
    "mul": ([("M-38,-20 L2,18 M2,-20 L-38,18", 8), ("M26,-6 V22 M13.5,1 L38.5,15 M38.5,1 L13.5,15", 5)], []),
    "minus": ([("M-23.5,0 H23.5", 8)], []),
    "plus": ([("M-23.5,0 H23.5 M0,-21 V21", 8)], []),
    "eq": ([("M-23.5,-10.5 H23.5 M-23.5,10.5 H23.5", 7.5)], []),
    "sign": ([("M-36,-8 H-6 M-21,-21 V5", 6), ("M-14,19 L10,-18", 5), ("M6,8 H36", 6)], []),
}


def cap_label(label, x, y, color):
    """A digit, in the caps' wide letters, or a sign of the numeric block."""
    if label in SIGNS:
        strokes, spots = SIGNS[label]
        for d, width in strokes:
            emit(f'<path transform="translate({x:.1f},{y:.1f})" d="{d}" fill="none" stroke="{color}" stroke-width="{width}"/>')
        for dx, dy, radius in spots:
            emit(f'<circle cx="{x + dx:.1f}" cy="{y + dy:.1f}" r="{radius}" fill="{color}"/>')
    else:
        w = 22 if label == "1" else 37
        ink_text(x - w / 2, x + w / 2, y - 19, y + 19, label, color)


def key(ident, x, y, size, scheme, label, font_size=36, family=FONT_SANS, weight=700, fit=None):
    x, y, (w, h) = round(x, 1), round(y, 1), size
    face, face_top, skirt, lcol = M["caps"][scheme]
    cx, cy, cw, ch = cap_geom(x, y, w, h)
    fh = ch * 0.90
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    emit(f'<rect x="{x + 4:.1f}" y="{y + 6:.1f}" width="{w}" height="{h}" rx="12" fill="#000" fill-opacity="0.35" filter="url(#soft)"/>')
    emit(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="11" fill="#14110f"/>')
    emit(f'<rect x="{x + 0.8:.1f}" y="{y + 0.8:.1f}" width="{w - 1.6:.1f}" height="{h - 1.6:.1f}" rx="10.5" fill="none" stroke="#ffffff" stroke-opacity="0.14" stroke-width="1.4"/>')
    emit(f'<rect x="{cx + 2:.1f}" y="{cy + 3:.1f}" width="{cw + 4:.1f}" height="{ch + 6:.1f}" rx="6" fill="#000" fill-opacity="0.6" filter="url(#soft2)"/>')
    emit(f'<rect x="{cx:.1f}" y="{cy:.1f}" width="{cw:.1f}" height="{ch:.1f}" rx="5" fill="{skirt}"/>')
    emit(f'<rect x="{cx:.1f}" y="{cy:.1f}" width="{cw:.1f}" height="{fh:.1f}" rx="5" fill="{face}"/>')
    emit(f'<rect x="{cx + 1:.1f}" y="{cy + 0.8:.1f}" width="{cw - 2:.1f}" height="{ch * 0.08:.1f}" rx="3" fill="{face_top}"/>')
    emit(f'<rect x="{cx:.1f}" y="{cy:.1f}" width="{cw:.1f}" height="{fh:.1f}" rx="5" fill="url(#capShade)"/>')
    emit(f'<line x1="{cx + 4:.1f}" y1="{cy + 0.8:.1f}" x2="{cx + cw - 4:.1f}" y2="{cy + 0.8:.1f}" stroke="#fff" stroke-opacity="0.35" stroke-width="1.2"/>')
    lx, ly = cx + cw / 2, cy + fh / 2
    if callable(label):
        label(lx, ly, lcol)
    elif ident in SIGNS or ident.isdigit():
        cap_label(ident, lx, ly, lcol)
    elif isinstance(label, tuple):
        icon(label[1], lx, ly, font_size, lcol)
    else:
        rich(lx, ly, label, font_size, color=lcol, family=family, weight=weight, fit=fit, vcap=True)
    emit("</g>")


def dakuten_label(x, y, colour):
    """The voicing marks, the comma and the ring of the Japanese models' second kana key."""
    for dx in (-31, -20):
        emit(f'<path transform="translate({x + dx:.1f},{y - 15:.1f})" d="M0,0 q7,1 11,11 q-1,4 -5,1 q-6,-6 -6,-12 z" fill="{colour}"/>')
    emit(f'<circle cx="{x + 24:.1f}" cy="{y - 9:.1f}" r="6" fill="none" stroke="{colour}" stroke-width="4"/>')
    emit(f'<path transform="translate({x:.1f},{y + 7:.1f})" d="M-5,0 a5,5 0 0 1 10,0 q0,8 -8,13 l-1,-2 q4,-3 4,-6 q-5,0 -5,-5 z" '
         f'fill="{colour}"/>')


def kana_keys():
    """The keys of the Japanese models between BRK and the matrix keys."""
    key("kana", QX[3], QY[0], SMALL, "grey", lambda x, y, c: jp(x, y, "カナ", 60, c, 32, 1.4))
    key("dakuten", QX[4], QY[0], SMALL, "grey", dakuten_label)
    key("chouon", QX[5], QY[0], SMALL, "grey",
        lambda x, y, c: emit(f'<path d="M{x - 18:.1f},{y + 1:.1f} h36" stroke="{c}" stroke-width="5.5"/>'))


def keys():
    layer("keys")
    cond = dict(font_size=40, family=FONT_COND, weight=400)
    # the QWERTY block and the row above it
    for ident, col, scheme, label, kw in (
            ("aer", 0, "green", "AER", cond) if M["coop"] else ("cal", 0, "green", "CAL", cond), ("basic", 1, "green", "BASIC", dict(cond, fit=74)),
            ("brk", 2, "grey", "BRK", cond), ("down", 6, "grey", ("icon", "down"), dict(font_size=30)),
            ("up", 7, "grey", ("icon", "up"), dict(font_size=30)), ("left", 8, "grey", ("icon", "left"), dict(font_size=29)),
            ("right", 9, "grey", ("icon", "right"), dict(font_size=29)),
            ("shift-right", 10, "orange", "SHIFT", dict(cond, fit=70))):
        key(ident, QX[col], QY[0], SMALL, scheme, label, **kw)
    if M["japanese"]:
        kana_keys()
    key("shift", QX[0], QY[1], SMALL, "orange", "SHIFT", **dict(cond, fit=70))
    key("def", QX[0], QY[2], SMALL, "grey", "DEF", **cond)
    key("sml", QX[0], QY[3], SMALL, "grey", "SML", **cond)
    for r, row in enumerate(("QWERTYUIOP", "ASDFGHJKL,", "ZXCVBNM")):
        for i, ch in enumerate(row):
            key("comma" if ch == "," else ch.lower(), QX[i + 1], QY[r + 1], SMALL, "grey", [(ch, "u")] if ch == "," else ch,
                64 if ch == "," else 39)
    key("spc", QX[8], QY[3], SMALL, "grey", "SPC", **cond)
    key("enter", QX[9], QY[3], (ENTER_W, SMALL[1]), "grey", "ENTER", **cond)
    # the function keys
    arrow = ("→", "sab")
    narrow = dict(font_size=33, fit=74)
    rows = [[("hyp", "hyp", {}), ("sin", "sin", {}), ("cos", "cos", {}), ("tan", "tan", {}), ("fse", "FSE", {}),
             ("cce", "C·CE", dict(font_size=40, family=FONT_COND, fit=57))],
            [("hex", [arrow, ("HEX", "c")], narrow), ("deg", [arrow, ("DEG", "c")], narrow), ("ln", "ln", {}),
             ("log", "log", {}), ("recip", [("1/", ""), ("x", "ib")], dict(font_size=39)),
             ("updown", ("icon", "updown"), dict(font_size=27))],
            [("exp", "EXP", {}), ("pow", [("y", "ib"), ("x", "ib^")], dict(font_size=44)),
             ("sqrt", ("icon", "sqrt"), dict(font_size=27)), ("sq", [("x", "ib"), ("2", "^")], dict(font_size=42)),
             ("lpar", "(", {}), ("rpar", ")", {})]]
    for y, row in zip(FY, rows):
        for x, (ident, label, kw) in zip(FX, row):
            key(ident, x, y, SMALL, "red" if ident == "cce" else M["function_keys"], label, **dict(dict(font_size=37), **kw))
    # the numeric block
    for y, row in zip(NY, (("7", "8", "9", "div", "del"), ("4", "5", "6", "mul", "bs"), ("1", "2", "3", "minus", "ins"),
                           ("0", "sign", "dot", "plus", "eq"))):
        for x, ident in zip(NX, row):
            key(ident, x, y, BIG, M["number_keys"], ("icon", "dot") if ident == "dot" else ident.upper(), 40 if ident == "dot" else 51)
    end()


# ---------------------------------------------------------------- display
# The badge's letters, as strokes in a box of width w and height 1 (y down), their corners rounded by r.
def _letter(ch, w, r):
    top, bottom = f"H{w - r} Q{w},0 {w},{r}", f"V{1 - r} Q{w},1 {w - r},1"
    loop = f"M{r},0 {top} {bottom} H{r} Q0,1 0,{1 - r} V{r} Q0,0 {r},0 Z"
    return {"D": f"M0,0 {top} {bottom} H0 Z", "O": loop, "0": loop,
            "U": f"M0,0 V{1 - r} Q0,1 {r},1 H{w - r} Q{w},1 {w},{1 - r} V0",
            "B": f"M0,0 H{w - r} Q{w},0 {w},{r} Q{w},0.47 {w - r},0.47 H0 M{w - r},0.47 Q{w},0.47 {w},{0.47 + r} {bottom} H0 V0",
            "L": f"M0,0 V{1 - r} Q0,1 {r},1 H{w}", "E": f"M{w},0 H{r} Q0,0 0,{r} V{1 - r} Q0,1 {r},1 H{w} M0,0.48 H{w * 0.9:.3f}",
            "P": f"M0,1 V0 {top} V{0.58 - r} Q{w},0.58 {w - r},0.58 H0",
            "R": f"M0,1 V0 {top} V{0.55 - r} Q{w},0.55 {w - r},0.55 H0 M{w * 0.55:.3f},0.55 L{w},1",
            "C": f"M{w},0 H{r} Q0,0 0,{r} V{1 - r} Q0,1 {r},1 H{w}", "I": "M0,0 V1",
            "S": f"M{w},0 H{r} Q0,0 0,{r} V{0.48 - r} Q0,0.48 {r},0.48 H{w - r} Q{w},0.48 {w},{0.48 + r} {bottom} H0",
            "N": f"M0,1 V0 L{w},1 V0",
            "2": f"M0,0 {top} V{0.46 - r} Q{w},0.46 {w - r},0.46 H{r} Q0,0.46 0,{0.46 + r} V1 H{w}"}[ch]


def badge_word(text, x0, x1, y0, y1, stroke, gap, corner):
    """A word of the badge: slanted, its stroked letters filling x0..x1 at the foot, y0..y1."""
    slant = 0.25
    h = y1 - y0 - stroke
    narrow = 0.0
    n = len(text) - text.count("I")
    lw = (x1 - x0 - stroke * len(text) - gap * (len(text) - 1)) / n
    x = x0 + stroke / 2
    for ch in text:
        w = narrow if ch == "I" else lw
        # the letter's box is h high: its units are h in both directions
        emit(f'<path transform="matrix(1 0 {-slant} 1 {x + slant * h:.2f} {y0 + stroke / 2:.2f}) scale({h:.2f})" '
             f'd="{_letter(ch, round(w / h, 3), corner)}" fill="none" stroke="{BADGE_INK}" stroke-width="{stroke / h:.4f}" '
             f'stroke-linejoin="round"/>')
        x += w + stroke + gap


def rule_and_badge():
    """The bezel's coloured rule and the badge on its end."""
    x0, _, x1, _ = BEZEL_BOX
    r0, r1 = RULE
    foot, head, top = BADGE_GROUND
    emit(f'<path id="badge-ground" d="M{x0},{r0} H{foot - 4} Q{foot + 7},{r0} {foot + 14},{r0 - 7} L{head - 3},{top + 2} '
         f'Q{head - 1},{top} {head + 3},{top} H{x1} V{r1} H{x0} Z" fill="{M["rule"]}"/>')
    if M["japanese"]:
        for x, t in ((1321, "倍"), (1407, "精"), (1492, "度")):
            jp(x, 84.5, t, 69, "#33323a", 43, 2.6)
        return
    badge_word("DOUBLE", 1346, 1436.5, 61, 82.4, 4.4, 2.0, 0.2)
    badge_word("PRECISION", 1312, 1430.5, 86, 107.4, 4.4, 2.0, 0.2)
    badge_word("20", 1438.5, 1502, 60, 107, 7.6, 1.0, 0.24)


def silver_mask():
    """The print around the glass: ticks down to the mode captions, the bracket from RUN into BASIC's box."""
    rect(MASK, rx=3, fill="url(#maskGrad)")
    for name, (a, b) in CAPTIONS.items():
        ink_text(a, b, *CAPTION_Y, name, "#141414", 400)
    rect(BASIC_BOX, fill="#141414")
    ink_text(*BASIC_INK, *CAPTION_Y, "BASIC", "#c3c8c9", 400)
    for x in TICKS.values():
        rect((x - TICK_W / 2, GLASS[3], x + TICK_W / 2, TICK_FOOT), fill="#141414")
    rect((TICKS["RUN"] - TICK_W / 2, BRACKET[0], BASIC_BOX[0] + 2, BRACKET[0] + BRACKET[1]), fill="#141414")


def black_mask():
    """The PC-1470U's: black, the captions light between short rules."""
    ink = "#a4abad"
    rect(MASK, rx=3, fill="#0f1112")
    for name, (a, b) in CAPTIONS.items():
        ink_text(*(COOP_AER if name == "RSV" else (a, b)), *CAPTION_Y, "AER" if name == "RSV" else name, ink, 400)
    rect(COOP_BASIC_BOX, fill=ink)
    ink_text(*COOP_BASIC_INK, *CAPTION_Y, "BASIC", "#141414", 400)
    for x in COOP_RULES:
        rect((x - 1.1, COOP_RULES_Y[0], x + 1.1, COOP_RULES_Y[1]), fill=ink)


def display(text, cursor, segments):
    layer("display")
    x0, y0, x1, y1 = BEZEL_BOX
    e = BEZEL_END
    emit(f'<rect x="{x0 - e + 5}" y="{y0 + 5}" width="{x1 - x0 + 2 * e}" height="{y1 - y0 + 4}" rx="9" fill="#000" fill-opacity="0.35" filter="url(#soft)"/>')
    rect((x0 - e, y0 - 1, x1 + e, y1 + 1), rx=10, fill="url(#bezelRim)", stroke="#6f7276", stroke_width="1.2")
    rect(BEZEL_BOX, rx=4, fill="url(#bezelGrad)")
    emit(f'<path d="M{x0 + 5},{y0 + 9} H{x1 - 5}" stroke="#ffffff" stroke-opacity="0.12" stroke-width="3"/>')
    emit(f'<path d="M{x0 + 5},{y1 - 14} H{x1 - 5}" stroke="#ffffff" stroke-opacity="0.09" stroke-width="3"/>')
    if M["rule"]:
        rule_and_badge()
    if not realname.draw(WHITE, at=(343, M["name_y"])):
        rich(343, M["name_y"], M["name"], 56, color=WHITE, family=FONT_LOGO, weight=700, anchor="start", fit=M["name_w"])
    ink_text(1088.5, 1511, 431, 444.5, "MEMORY SAFE GUARD/AUTO POWER OFF", WHITE, 400)
    # the window: the recess, the mask with its print, the glass
    rect(RECESS, rx=8, fill="#120d0a", stroke="#6a5a50", stroke_width="1.6")
    (black_mask if M["coop"] else silver_mask)()
    x0, y0, x1, y1 = GLASS
    if not M["coop"]:
        rect((x0 - 2, y0 - 2, x1 + 2, y1 + 2), rx=7, fill="#d5d9db")
    rect(GLASS, id="lcd-bg", rx=6, fill="url(#lcdGrad)")
    emit(f'<rect x="{x0}" y="{y0}" width="{x1 - x0}" height="14" rx="6" fill="url(#lcdShadow)"/>')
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
            on += [(DOTS_X + c * CELL_X + x * PITCH_X, DOTS_Y + r * CELL_Y + y * PITCH_Y)
                   for y, row in enumerate(glyph) for x, bit in enumerate(row) if bit == "1"]
    d = "".join(f"M{x:.2f},{y:.2f}h{DOT_W:.2f}v{DOT_H:.2f}h-{DOT_W:.2f}z" for x, y in on)
    emit(f'<path id="lcd-on" d="{d}" fill="{IND_INK}" fill-opacity="{LCD_DOT_OPACITY}"/>')


def indicators(segments):
    emit('<g id="lcd-segments">')
    y0, y1 = TOP_INK
    top = {n: TOP[n] for parts in WORDS.values() for n in parts}
    letters, base = word_letters(top, y0, y1, WORDS, LETTER_GAP)
    boxes = {n: (x0, y0, x1, y1) for n, (x0, x1) in (TOP | top).items()}
    boxes |= {n: (x - BAR_W / 2, BAR_Y, x + BAR_W / 2, BAR_Y + BAR_H) for n, x in BARS.items()}
    if M["coop"]:
        boxes = {"AER" if n == "RSV" else n: b for n, b in boxes.items()}
    for name, (x0, a, x1, b) in boxes.items():
        SEG_BOX[name] = dict(x=round(x0, 2), y=a, w=round(x1 - x0, 2), h=round(b - a, 2),
                             caption="" if a == BAR_Y else CAPTIONS_JP.get(name, name))
        emit(f'<g id="seg-{name}" class="segment" opacity="{LCD_SEGMENT_OPACITY if name in segments else 0}">')
        if a == BAR_Y:
            rect((round(x0, 2), a, round(x1, 2), b), fill=IND_INK)
        elif name in INVERTED:
            ix, iy = INVERTED[name]
            rect((x0, a, x1, b), fill=IND_INK)
            # letter by letter, evenly apart: a browser kerns the T's of BATT
            weight, gap = (700, 0) if name == "M" else (400, 1.6)
            widths = [g[2] - g[0] for _, g in svgkit.glyph_runs(name, svgkit.face("PCHeros", weight)[1], 100)]
            k = (x1 - x0 - 2 * ix - gap * (len(name) - 1)) / sum(widths)
            x = x0 + ix
            for ch, w in zip(name, widths):
                ink_text(x, x + w * k, a + iy, b - iy, ch, INVERTED_INK, weight)
                x += w * k + gap
        elif name == "SMALL":
            small_strokes(x0, x1, a, b, IND_INK)
        elif name == "KANA":
            ink_text(x0, x1, a, b, "カナ", IND_INK, 400, ("PCGothicJP", FONT_JP), 1.4)
        elif name in "()":
            paren(x0, x1, a + 0.6, b - 0.9, PAREN_STROKE, IND_INK, name == "(")
        else:
            for ch, ox, sx, sy in letters[name]:
                emit(f'<text transform="matrix({sx:.5f} 0 0 {sy:.5f} {ox:.2f} {base:.2f})" font-family="{FONT_SANS}" '
                     f'font-size="100" font-weight="700" fill="{IND_INK}">{ch}</text>')
        emit("</g>")
    emit("</g>")


def power_switch(position):
    layer("power-switch")
    x, y, w, h = (POWER_SWITCH[k] for k in "xywh")
    emit(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="7" fill="#0c0c0c"/>')
    emit(f'<rect x="{x + 8}" y="{y + 8}" width="{w - 16}" height="{h - 16}" rx="4" fill="#1b1b1b"/>')
    sh = (h - 20) / 2
    sy = y + 10 if position == "on" else y + h - 10 - sh
    emit(f'<rect x="{x + 10}" y="{sy}" width="{w - 20}" height="{sh}" rx="3" fill="url(#switchGrad)"/>')
    emit(f'<rect x="{x + 10}" y="{sy}" width="{w - 20}" height="3" fill="#ffffff" fill-opacity="0.15"/>')
    end()


def build(text="", cursor=None, segments=frozenset(), power="on", model="1475"):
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
    power_switch(power)
    keys()
    emit("</svg>")
    svg = "\n".join(svgkit.out)
    x0, y0, x1, y1 = GLASS
    lcd = dict(x=x0, y=y0, w=x1 - x0, h=y1 - y0, dots_x0=DOTS_X, dots_y0=DOTS_Y, dot_pitch_x=PITCH_X, dot_pitch_y=PITCH_Y,
               dot_w=round(DOT_W, 3), dot_h=round(DOT_H, 3), chars=CHARS, lines=LINES, cell_columns=CELL_COLUMNS,
               cell_rows=CELL_ROWS, cell_x=CELL_X, cell_y=CELL_Y)
    return svg, {"size": [W, H], "keys": svgkit.keymap(svg), "lcd": lcd, "segments": dict(SEG_BOX),
                 "segments_art": dict(file=f"pc{model}-segments.webp", scale=SEGMENTS_ART_SCALE),
                 "power_switch": dict(POWER_SWITCH, position=power),
                 "palette": dict(ink=IND_INK, dot_opacity=LCD_DOT_OPACITY)}


def indicator_names(model):
    return [*TOP, *("AER" if n == "RSV" and MODELS[model]["coop"] else n for n in BARS)]


def segments_art(model="1475"):
    """The SVG of the segments' art and the layout: every indicator lit, nothing else, on a clear ground; the
    glass at SEGMENTS_ART_SCALE pixels to a unit."""
    _, layout = build(segments=frozenset(indicator_names(model)), model=model)
    return svgkit.group_art("lcd-segments", layout["lcd"], SEGMENTS_ART_SCALE, ["PCHeros", "PCGothicJP"]), layout


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", choices=MODELS, default="1475")
    ap.add_argument("--text", default="", help="LCD text, its lines separated by | (default: LCD off)")
    ap.add_argument("--cursor", default="", help="ROW,COL of the cursor (default: none)")
    ap.add_argument("--segments", default="", help="lit indicators, e.g. SHIFT,DE,G,RUN, or all")
    ap.add_argument("--power", choices=("on", "off"), default="on")
    ap.add_argument("--segments-art", action="store_true", help="the segments' art in place of the faceplate")
    realname.option(ap)
    ap.add_argument("--keep-svg", action="store_true")
    ap.add_argument("--no-png", action="store_true")
    ap.add_argument("-o", "--out", required=True)
    a = ap.parse_args()
    realname.choose(a)
    cursor = tuple(int(v) for v in a.cursor.split(",")) if a.cursor else None
    known = set(indicator_names(a.model))
    segments = known if a.segments == "all" else set(a.segments.split(",")) - {""}
    if segments - known:
        ap.error(f"no such indicator: {', '.join(sorted(segments - known))}")
    svg, layout = segments_art(a.model) if a.segments_art else build(a.text, cursor, segments, a.power, a.model)
    svgkit.finish(a.out, svg, layout, a.keep_svg, a.no_png)


if __name__ == "__main__":
    main()
