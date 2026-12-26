#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1440 / PC-1416G / PC-1416GS / PC-1417G / PC-1445 faceplate.

The assembler models in the PC-1401's body: CAP-X (PC-1440, and PC-1416G and PC-1416GS for schools) and CASL (PC-1445,
and PC-1417G for schools). All have one line of 24 characters; the CASL models a wider window with a glass of its own.
The school models have the PC-1430's numeric block or one like it, the two others the PC-1401's with logic keys, A to F
and conversions between number systems over it.

Coordinate system: the PC-1401's, 2576 x 1150, and its key wells (build_svg.py). Everything else is measured on flat
scans, each laid on that grid of key wells: the print within 4 units. The PC-1416GS is the PC-1416G with its name: photos
show no other difference. Its close-up, with every dot and indicator to be seen unlit, gives the right half of the
glass's indicators. The shapes, print and keys shared with the PC-1430 are build_svg_1430.py's.

Layers (bottom to top): case, body, print-areas (the tinted areas), lighting, print-lines, print-text, display (bezel
with the language's name, window with its captions, glass, dots, indicators), keys (data-x/y/w/h = the key well),
switch-power.

Usage: build_svg_1440.py [--model 1440|1416g|1416gs|1417g|1445] [--list] [--text '>'] [--cursor ROW,COL]
           [--segments DEF,DE,G,RUN | all] [--switch power=on|off] [--segments-art] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json. Without --text, --cursor and --segments the LCD is off:
the faceplate.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_svg_1430 as base  # noqa: E402
import platekit as kit  # noqa: E402
from build_svg_1430 import (BH, BR_X, BR_Y, BW, H, INK, KH, KW, LEFT_X, MATH, RG_X, RG_Y, W, WHITE,  # noqa: E402
                            arrow_keys, bracket, cap, comma, digit, function_labels, mean, narrow, over, root,
                            semicolon, sum_of, swap, symbols, two_dots)
from svgkit import emit, end, layer  # noqa: E402

KANJI = "命令"

BLUE_KEY = "#62b4e4"        # x->M, RM, M+ on the keys
LIGHT_BLUE = "#bfd6ea"      # PC-1440: the strips of the CAP-X words
STRIP, STRIP_INK = "#77766a", "#d8c65c"   # PC-1445: the strips of the CASL words
base.CAPS |= {
    #           face       face-top   skirt      legend
    "khaki":   ("#958863", "#aa9d78", "#6b6143", "#17140c"),
    "slate":   ("#6b6b62", "#82827a", "#4a4a43", "#f6f5f1"),
    "warm":    ("#aaa399", "#c0b9af", "#7d776e", "#161616"),
}

# ---------------------------------------------------------------- models
#   plate, tint, panel   as in build_svg_1430.py
#   print                the shift symbols
#   word                 the language, on the bezel's blue ground; band = that ground
#   bezel, mask, lcd     the bezel, the window's ground, the glass
#   window               NARROW, or WIDE for the CASL models
#   captions, ticks, bars, basic   the mask's print and the glass's bars under it (words with their ink's ends)
#   keys, big            cap schemes
NARROW = dict(
    base.WINDOW, rim=(258, 40, 1569, 501), bezel=(274, 50, 1549, 484), frame=(362, 152, 1458, 444), mask=(393, 173, 1436, 421),
    glass=(467, 192, 1363, 376), text=(502.4, 251.5), pitch=(6.1, 10.37), dot=(5.5, 9.5), cell=35.0, slogan=(1460, 470),
    name=(360, 104), band=((1228, 147), (1264, 84)), line=(134, 141), bar=(23, 342, 11), top_y=(208.5, 228),
    power=(162, 162, 222, 360), switch=(120, 247, 84, 88),
    # BUSY to SHIFT on the PC-1416G's scan, the rest on the PC-1416GS's close-up; ( ) M see marks().
    top={"BUSY": (505, 564), "DEF": (603, 643), "SHIFT": (680, 748), "HYP": (1032, 1080), "DE": (1104, 1130),
         "G": (1133.5, 1148), "RAD": (1152.5, 1197), "(": (1238, 1246), ")": (1266, 1274), "M": (1284, 1306),
         "E": (1320.5, 1332.5)})
WIDE = dict(
    rim=(212, 42, 1583, 502), bezel=(228, 54, 1562, 484), frame=(264, 158, 1532, 446), mask=(292, 178, 1504, 424),
    glass=(361, 188, 1439, 374), text=(386.7, 248), pitch=(7.28, 10.45), dot=(6.6, 9.6), cell=43.05, slogan=(1503, 472),
    name=(287, 99), band=((1184, 141), (1246, 76)), line=(134, 141), bar=(23, 339.5, 11), top_y=(203, 222.5),
    power=(131, 121, 181, 324), switch=(90, 211, 82, 88),
    top={"BUSY": (402, 462), "DEF": (497, 539), "SHIFT": (592, 664), "HYP": (982, 1033), "DE": (1067, 1094),
         "G": (1097.5, 1113), "RAD": (1117, 1165), "(": (1238, 1246), ")": (1270, 1278), "M": (1296, 1320),
         "E": (1354, 1367)})
MODELS = {"1440": dict(
    name="Calc-U-1440", plate="#d5d7d1", tint=None, panel="#9ca5a1", panel_ink="#4a4a48", print="#9a5a4c", word="CAP-X",
    band_colour="#7f9fd6", bezel=("#3a3937", "#2f2e2c", "#262523"), mask=("#89918f", "#9aa2a0"), window=NARROW,
    lcd=("#a8b9a4", "#9dac99", "#909e8d"), keys="khaki", big="black", slogan_ink=WHITE,
    power=(171, 167, 222, 356), switch=(130, 249, 82, 84),
    captions={"CAL": (556, 604), "RUN": (624, 676), "PRO": (695, 747), "CAP-X": (765, 842), "STAT": (1181, 1234),
              "PRINT": (1262, 1337)}, caption_y=402, tick=11, basic=None,
    ticks={"CAL": 581, "RUN": 650, "PRO": 722, "CAP-X": 791, "STAT": 1215, "PRINT": 1286},
    bars={"CAL": 587, "RUN": 656, "PRO": 728, "CAP-X": 797, "STAT": 1217, "PRINT": 1287})}
MODELS["1416g"] = dict(
    {k: v for k, v in MODELS["1440"].items() if k not in ("power", "switch")}, name="Calc-U-1416G",
    plate="#aeb9bc", tint="#98a2a5",
    panel="#99a3a6", panel_ink="#3a3c3e",
    print="#874a40", bezel=("#4e4e4d", "#454544", "#3b3b3a"), mask=("#4f5552", "#626965"), lcd=("#aec0ab", "#a3b39f", "#97a593"),
    keys="warm", slogan_ink="#b9bab7",
    captions={"RUN": (624, 676), "PRO": (695, 747), "CAP-X": (763, 837), "STAT": (1184, 1236), "PRINT": (1255, 1325)},
    caption_y=397, tick=6, basic=(524, 382, 607, 411),
    ticks={k: v for k, v in MODELS["1440"]["ticks"].items() if k != "CAL"},
    bars={k: v for k, v in MODELS["1440"]["bars"].items() if k != "CAL"})
MODELS["1416gs"] = dict(MODELS["1416g"], name="Calc-U-1416GS")
MODELS["1417g"] = dict(
    MODELS["1416g"], name="Calc-U-1417G", word="CASL", plate="#a8b3b4", tint="#939d9e", panel="#949fa0", print="#8a453b",
    band_colour="#6d8dc0", bezel=("#4b4d4b", "#424442", "#393a39"), mask=("#49575a", "#5a686c"), window=WIDE,
    captions={"RUN": (463, 516), "PRO": (528, 580), "CASL": (594, 652), "STAT": (1286, 1339), "PRINT": (1356, 1428)},
    caption_y=398, tick=6, basic=(364, 384, 446, 412),
    ticks={"RUN": 488, "PRO": 554, "CASL": 618, "STAT": 1314, "PRINT": 1378},
    bars={"RUN": 491, "PRO": 557, "CASL": 622, "STAT": 1316, "PRINT": 1381})
MODELS["1445"] = dict(
    MODELS["1440"], name="Calc-U-1445", word="CASL", plate="#bdbdb8", panel="#3e3d3e", panel_ink=WHITE, print="#8a5d5c",
    band_colour="#86a2dc", bezel=("#434244", "#383739", "#2d2c2e"), mask=("#6a7680", "#7b8790"),
    window=dict(WIDE, slogan=(1531, 472)),
    power=WIDE["power"], switch=WIDE["switch"],
    lcd=("#b0c2ac", "#a5b5a1", "#98a795"), keys="slate",
    captions={"LOGIC": (395, 458), "RUN": (472, 516), "PRO": (537, 580), "CASL": (597, 647), "SIGN": (1229, 1276),
              "PRINT": (1347, 1418)}, caption_y=400, tick=10,
    ticks={"LOGIC": 427, "RUN": 492, "PRO": 558, "CASL": 622, "SIGN": 1251, "PRINT": 1382},
    bars={"LOGIC": 427, "RUN": 491, "PRO": 557, "CASL": 622, "SIGN": 1251, "PRINT": 1382})


# ---------------------------------------------------------------- display
def marks(model, w, bars):
    """The indicators: those seen unlit on the scans; ( ) and M, as on the PC-1403, where there are keys for them."""
    left_out = {"1440": (), "1445": (), "1417g": ("(", ")")}.get(model, ("(", ")", "M"))
    y0, y1 = w["top_y"]
    kinds = {"(": "lparen", ")": "rparen", "M": "inverted"}
    out = {n: kit.Mark((x0, y0, x1, y1), kinds.get(n, "word")) for n, (x0, x1) in w["top"].items() if n not in left_out}
    bw, by, bh = w["bar"]
    return out | {n: kit.Mark((x - bw / 2, by, x + bw / 2, by + bh), "bar") for n, x in bars.items()}


def casl(x, y, h, colour):
    """CASL in its slanted letters of heavy stems and thin strokes."""
    k = h / 100
    for left, d in ((0, "M12,0 H78 V38 H50 V10 H36 V90 H66 V100 H0 V12 Z"),
                    (92, "M44,0 H86 V100 H54 V68 H24 L10,100 H-4 Z M54,58 V22 L30,58 Z"),
                    (192, "M10,0 H84 V10 H40 V42 H62 L70,52 V88 L58,100 H0 V64 H30 V90 H38 V56 H16 L6,46 V8 Z"),
                    (288, "M0,0 H34 V90 H62 V100 H0 Z")):
        emit(f'<path transform="matrix({1.1 * k:.4f} 0 {-0.34 * k:.4f} {k:.4f} {x + (1.1 * left + 34) * k:.2f} {y - h / 2:.2f})" '
             f'd="{d}" '
             f'fill="{colour}" fill-rule="evenodd"/>')


def display(model, m, g, state):
    w = m["window"]
    x0, _, x1, _ = w["bezel"]

    def decoration():
        """The blue line, and the blue ground of the language's name it runs into."""
        (fx, fy), (hx, hy) = w["band"]
        kit.rect((x0, w["line"][0], fx + 6, w["line"][1]), fill=m["band_colour"])
        kit.path(f"M{fx},{w['line'][0]} L{hx},{hy} H{x1} V{fy} H{fx} Z", fill=m["band_colour"])
        dark = "#25282e"
        if m["word"] == "CASL":
            casl(1262, 109.5, 45, dark)
        else:
            kit.label(1373, 116, "CAP-X", 39, dark, width=174, stroke=2.6)

    base.window(w, m["bezel"], m["mask"], m["name"], w["name"][1], w["name"][0], decoration)
    kit.label(*w["slogan"], "MEMORY SAFE GUARD / AUTO POWER OFF", 14, m["slogan_ink"], anchor="end", width=450, stroke=0.4)
    words = {("sign" if t == "SIGN" else t): v for t, v in m["captions"].items()}
    base.captions(words, m["ticks"], w["glass"][3], m["caption_y"], tick=m["tick"], basic=m["basic"])
    kit.glass(g, state)


# ---------------------------------------------------------------- print
def line(d, colour="#4a4c4a", width=2.6):
    kit.path(d, colour, width)


def framed_arrows(red):
    """LAST ANS. and PLAY BACK over the arrow keys, in frames."""
    line("M849,507 H1143 V636 H849 Z M1150,507 H1442 V636 H1150 Z")
    kit.label(994, 523, "LAST ANS.", 16, INK, width=130)
    kit.label(1292, 523, "PLAY BACK", 16, INK, width=142)
    kit.label(1187, 536, "DEL", 16, red, width=44)
    kit.label(1406, 536, "INS", 16, red, width=40)


def quote_box(x, y, colour):
    """An apostrophe in an open box: SHIFT and this key give the apostrophe."""
    kit.path("M-6,-15 H-12 V15 H12 V-15 H6 M0,-15 V-4", colour, 2.4, at=(x, y))


def keywords(rows, colour, ys=(805, 939)):
    for y, row in zip(ys, rows):
        for x, t in zip(LEFT_X, row):
            if t:
                over(x, KW, y, t, colour)


def super_word(x, y, word, sup, cap_, colour, sup_colour=None, **kw):
    kit.words(x, y, [(word, dict(kw)), (sup, dict(cap=0.62, up=0.55, colour=sup_colour or colour,
                                                   **(MATH if sup == "x" else {})))], cap_, colour, stretch=1.12)


def print_1440(m):
    red, blue_ink = m["print"], "#5a6a80"
    kit.rect((251, 505, 396, 635), fill=LIGHT_BLUE)
    kit.rect((271, 513, 378, 546), fill="#a85b48")
    kit.label(324.5, 530, "CAP-X", 21, "#f3dcd4", width=96)
    line("M118,500 H91 V636 H396 V500 H226")
    kit.label(172, 502, "MODE", 20, INK, width=94)
    over(LEFT_X[2], KW, 531, "ON", INK)
    over(LEFT_X[6], KW, 532, "DEL", red)
    over(LEFT_X[7], KW, 532, "INS", red)
    symbols([*base.SYMBOLS[:8], ":", ";"], 669, red)
    for strip in ((100, 781, 1447, 820), (100, 916, 1146, 955)):
        kit.rect(strip, fill=LIGHT_BLUE)
    line("M91,770 H1596 V908 H1297 V1042 H91 Z")
    keywords([["HJ", "JNZ", "JC", "JSR", "SFT", "READ", "WRITE", None, "LAI"], [None, "ADD", "SUB", "LD", "ST", "AND", "EOR"]],
             blue_ink, (801, 935))
    base.p_np(1448, 934, red)
    for strip in ((1575, 74, 2206, 101), (1575, 195, 1757, 221)):
        kit.rect(strip, fill=LIGHT_BLUE)
    for i, t in enumerate(("START", "END", "RESV", "CONST")):
        over(RG_X[i], KW, 87, t, blue_ink, cap=18)
    over(RG_X[0], KW, 208, "ADCON", blue_ink, cap=18)
    kit.sign("caret", RG_X[4] + 58, 90, 19, red)
    over(RG_X[5], KW, 89, "CA", red, cap=17)
    x = RG_X[1] + 56
    kit.label(x - 24, 211, "F", 17, red, stretch=1.1)
    swap(x, 211, 24, 11, red)
    kit.label(x + 24, 211, "E", 17, red, stretch=1.1)
    over(RG_X[2], KW, 211, "EXP", red, cap=17)
    base.pi(RG_X[3] + 57, 211, red, 19)
    kit.sign("lt", RG_X[4] + 57, 211, 20, red)
    kit.sign("gt", RG_X[5] + 57, 211, 20, red)
    # The third row: before SHIFT dark, after it brown.
    super_word(1663, 332, "e", "x", 19, red, **dict(MATH, stretch=1.0))
    kit.label(1707, 332, "ln", 18, INK, stretch=1.12)
    super_word(1811, 332, "10", "x", 17, red)
    kit.label(1864, 332, "log", 18, INK, stretch=1.05)
    kit.words(1961, 332, [("x", MATH), base.SQUARED], 19, red)
    root(2008, 332, 20, INK, 1.0)
    for i, t in enumerate(("sin", "cos", "tan")):
        super_word(RG_X[3 + i] + 58, 332, t, "−1", 17, INK, red)
    # STAT: the frame around the statistics keys and its symbols, dark and brown.
    kit.path("M2208,382 H2504 V462 H2208 Z", fill=m["plate"])
    line("M2208,382 H2504 V1085 M2354,382 V462 M2208,382 V462 H2504 M2328,462 V1085 M2328,619 H2504 M2328,775 H2504 "
         "M2328,932 H2504")
    kit.rect((2328, 1054, 2504, 1085), fill="#a85b48")
    line("M2328,1054 H2504 V1085 H2328 Z")
    kit.label(2411, 1070, "STAT", 18, "#f3dcd4", width=63)
    kit.label(2232, 446, "n", 19, INK, stretch=1.15)
    sum_of(2308, 446, "xy", 18, red)
    sum_of(2392, 446, "x", 18, INK)
    sum_of(2461, 446, "x", 18, red, True)
    sum_of(2366, 602, "y", 18, INK)
    sum_of(2459, 602, "y", 18, red, True)
    kit.words(2414, 757, [("(", {}), ("x", MATH), (",", {}), ("y", MATH), (")", {})], 20, INK, gap=0.2)
    kit.label(2376, 916, "DATA", 18, INK, width=63)
    kit.label(2468, 916, "CD", 18, red, width=36)
    for y, c in ((453, "y"), (613, "x")):
        mean(BR_X[0] + 69, y, c, 19, red)
        kit.words(BR_X[1] + 75, y, [("s", dict(stretch=1.1)), (c, MATH)], 18, red)
        kit.words(BR_X[2] + 71, y, [("σ", dict(MATH, stretch=1.1)), (c, MATH)], 18, red)
    for i, c in enumerate("rab"):
        kit.label(BR_X[i] + 70, 773, c, 19, red, stretch=1.1)
    for i, c in enumerate("xy"):
        kit.label(BR_X[i] + 67, 925, c, 20, red, **MATH)
        kit.path(f"M{BR_X[i] + 83},914 l-2,7", red, 3)
    over(BR_X[2], BW, 926, "DRG", red, cap=18.5)


def language_key(m, x, cx, word):
    """The brown and blue ground around BASIC: SHIFT and BASIC start the assembler."""
    kit.rect((x, 505, 250, 547), fill="#a2513f")
    kit.rect((x, 547, 250, 634), fill=m["band_colour"])
    line(f"M{x},505 H250 V635 H{x} Z")
    kit.label(cx, 526, word, 22, "#f0cfc6", width=112 if word == "CAP-X" else 82, stroke=0.5)


def print_1416g(m):
    red = m["print"]
    language_key(m, 74, 174, "CAP-X")
    over(LEFT_X[2], KW, 536, "ON", INK)
    two_dots(LEFT_X[3] + 57, 532, red)
    framed_arrows(red)
    symbols(base.SYMBOLS, 674, red)
    keywords(base.KEYWORDS, red, (809, 945))
    base.p_np(1448, 945, red)
    over(BR_X[1], BW, 930, "DRG", red, cap=19)
    function_labels([["archyp", "NCR", "ABS", None, None, "CA"], *base.FUNCTION_LABELS[1:]], red, (94, 213, 333))
    base.statistics_print(red, "#4a4c4a", (2388, 316, 2476, 350), ("#a2513f", "#f0cfc6"), 17)


def print_1417g(m):
    red = m["print"]
    kit.label(126, 398, "ALL RESET", 18, m["panel_ink"], width=134)
    language_key(m, 97, 171, "CASL")
    over(LEFT_X[2], KW, 531, "ON", INK)
    two_dots(LEFT_X[3] + 57, 528, red)
    quote_box(LEFT_X[4] + 56, 529, red)
    framed_arrows(red)
    symbols(base.SYMBOLS, 670, red)
    keywords(base.KEYWORDS, red)
    base.p_np(1441, 939, red, 18)
    function_labels([["archyp", "NCR", "FACT", "DMS", "TAB", "CA"], ["ASN", "ACS", "ATN", "EXP", "TEN", None],
                     ["RND", "√", "CUR", "POL", "REC", None]], red, (87, 209, 329))
    line("M2350,187 H2503 V907 H2323 V428 H2503 M2350,187 V428 M2350,309 H2503 M2323,591 H2503 M2323,749 H2503")
    kit.rect((2351, 188, 2502, 221), fill="#a2513f")
    kit.label(2426, 204, "STAT", 18, "#f0cfc6", width=57)
    kit.label(2382, 330, "n", 21, INK, stretch=1.1)
    sum_of(2456, 330, "x", 20, red)
    mean(2353, 457, "x", 20, INK)
    sum_of(2450, 457, "x", 20, red, True)
    kit.label(2353, 614, "S", 20, INK, stretch=1.1)
    kit.label(2472, 616, "σ", 20, red, **MATH)
    kit.label(2381, 770, "DATA", 19, INK, width=72)
    kit.label(2463, 770, "CD", 19, red, width=42)
    for y, t in ((456, "ABS"), (613, "INT")):
        over(BR_X[3], BW, y, t, red, cap=19)
    kit.words(BR_X[3] + 72, 768, [("(", {}), ("−", dict(stretch=1.3)), (")", {})], 19, red, gap=0.25)
    over(BR_X[1], BW, 928, "DRG", red)


def print_1445(m):
    red, yellow, dark = m["print"], STRIP_INK, "#4a4a44"
    kit.rect((249, 549, 398, 636), fill="#8f8c7e")
    kit.rect((249, 513, 389, 549), fill="#d3c04e")
    line("M116,510 H96 V638 H400 V510 H226", dark)
    kit.label(171, 512, "MODE", 20, INK, width=88)
    kit.label(320, 532, "CASL", 20, "#3a3820", width=80)
    over(LEFT_X[2], KW, 531, "ON", INK)
    over(LEFT_X[4], KW, 531, "EOF", INK)
    symbols([*base.SYMBOLS[:8], ":", ";"], 669, red)
    for y0, y1 in ((778, 818), (913, 951)):
        kit.rect((95, y0, 1593, y1), fill=STRIP)
        line(f"M95,{y0} H1593 M95,{y1} H1593", dark, 2.4)
    line("M95,778 H1593 V1060 H95 Z", dark)
    keywords([["LD", "ST", "LEA", "ADD", "SUB", "AND", "OR", "EOR", "CPA", "CPL"],
              ["SLA", "SRA", "SLL", "SRL", "PUSH", "POP", "CALL", "RET"]], yellow, (798, 933))
    base.p_np(1441, 933, yellow, 18)
    function_labels([["sin", "cos", "tan", None, "sign", "CA"], [None, None, None, "√"], [None, "ln", None, "log", "EXP"]],
                    yellow, (91, 211, 330))
    kit.sign("caret", RG_X[3] + 56, 91, 21, yellow)
    for i, t in enumerate(("sin", "cos", "tan")):
        super_word(RG_X[i] + 56, 212, t, "−1", 17, yellow)
    kit.sign("lt", RG_X[4] + 58, 212, 20, yellow)
    kit.sign("gt", RG_X[5] + 57, 212, 20, yellow)
    super_word(RG_X[0] + 56, 330, "e", "x", 20, yellow, **dict(MATH, stretch=1.0))
    super_word(RG_X[2] + 54, 330, "10", "x", 17, yellow)
    x = RG_X[5] + 57
    kit.label(x - 25, 330, "F", 17, yellow, stretch=1.1)
    swap(x, 330, 23, 11, yellow)
    kit.label(x + 25, 330, "E", 17, yellow, stretch=1.1)
    for y0, y1, words in ((433, 470, ("START", "END", "DS")), (588, 628, ("DC", "IN", "OUT")),
                          (743, 784, ("EXIT", "JPZ", "JMI")), (902, 942, ("JNZ", "JZE", "JMP"))):
        kit.rect((1606, y0, 2147, y1), fill=STRIP)
        line(f"M1606,{y0} H2147 M1606,{y1} H2147", dark, 2.4)
        for bx, t in zip(BR_X, words):
            over(bx, BW, (y0 + y1) / 2, t, yellow, dx=-3)
    line("M1807,1060 H1606 V433 H2147 V1060 H2127 M1947,1060 H1987", dark)
    kit.label(1877, 1071, "NEG", 20, INK, width=64)
    kit.label(2057, 1071, "DRG", 20, red, width=62)
    blue = "#6f86c0"
    kit.label(2386, 452, "x", 29, blue, **MATH)
    arrow(2415, 453, 20, blue)
    kit.label(2443, 452, "M", 21, blue, stretch=1.15)
    kit.label(2414, 610, "RM", 21, blue, width=60)
    kit.label(2415, 766, "M+", 21, blue, width=62)
    line("M2167,597 H2230 V624 H2167 Z", "#4c4c4a", 2.4)
    kit.label(2272, 611, "命令", 27, "#4c4c4a", family="jp", width=60)
    base.pi(2238, 767, red, 21)
    quote_box(2236, 921, red)


def arrow(x, y, w, colour):
    """A short solid arrow to the right."""
    a = w / 2
    kit.path(f"M{-a},-2.2 H{a * 0.1:.2f} V-7 L{a},0 L{a * 0.1:.2f},7 V2.2 H{-a} Z", fill=colour, at=(x, y))


# ---------------------------------------------------------------- keys
def to_base(text):
    """-> HEX and its like."""
    def legend(x, y, ink):
        arrow(x - 27, y, 21, ink)
        kit.label(x + 13, y, text, 30, ink, family="cond", weight=700, width=51)
    return legend


def capital(text, width):
    return kit.text_legend(text, 27, stroke=1.2, width=width)


def x_to_m(x, y, ink):
    kit.label(x - 30, y + 1, "x", 37, ink, **MATH)
    arrow(x - 4, y, 20, ink)
    kit.label(x + 28, y, "M", 31, ink, weight=700, width=36)


def m_plus(size, m_width, plus, stroke):
    """M+, its plus as high as the M."""
    def legend(x, y, ink):
        gap = 0.2 * plus
        kit.label(x - (plus + gap) / 2, y, "M", size, ink, width=m_width, stroke=stroke)
        kit.sign("plus", x + (m_width + gap) / 2, y, plus, ink)
    return legend


def divide(x, y, ink):
    kit.sign("div", x - 16, y, 46, ink)
    kit.sign("slash", x + 32, y + 5, 34, ink)


def multiply(x, y, ink):
    kit.sign("times", x - 18, y, 48, ink)
    kit.sign("ast", x + 28, y + 6, 28, ink)


def plus_minus(x, y, ink):
    kit.sign("plus", x - 28, y - 6, 26, ink)
    kit.sign("slash", x + 1, y, 36, ink)
    kit.sign("minus", x + 27, y + 10, 32, ink)


SIGN = {n: (n, kit.sign_legend(n, s)) for n, s in (("plus", 48), ("minus", 48), ("eq", 50), ("dot", 72))}
STAR, SLASH = ("mul", base.star(42)), ("div", kit.sign_legend("slash", 48))


def block(rows, m):
    """The numeric block: rows of a digit or (id, legend[, legend colour])."""
    for y, row in zip(BR_Y, rows):
        for x, k in zip(BR_X, row):
            ident, legend, *ink = (k, digit(k)) if isinstance(k, str) else k
            cap(ident, x, y, BW, BH, (*base.CAPS[m["big"]][:3], ink[0]) if ink else m["big"], legend)


def number_system_keys(m, first, last):
    """AND to BIN, the brackets and A to F; `first` the key left of C.CE."""
    s, bold = m["keys"], m["keys"] == "slate"
    for i, (t, w) in enumerate((("AND", 78), ("OR", 58), ("NOT", 76), ("XOR", 80))):
        cap(t.lower(), RG_X[i], RG_Y[0], KW, KH, s, kit.text_legend(t, 30, family="cond", weight=700, width=w * 0.9) if bold
            else capital(t, w))
    cap(first[0], RG_X[4], RG_Y[0], KW, KH, s, first[1])
    cap("cce", RG_X[5], RG_Y[0], KW, KH, "red", kit.text_legend("C·CE", 30, family="cond", weight=700, width=62))
    for i, t in enumerate(("HEX", "DEC", "OCT", "BIN")):
        cap(t.lower(), RG_X[i], RG_Y[1], KW, KH, s, to_base(t))
    cap("lpar", RG_X[4], RG_Y[1], KW, KH, s, bracket(True))
    cap("rpar", RG_X[5], RG_Y[1], KW, KH, s, bracket(False))
    for x, t in zip(RG_X, "ABCDEF"):
        cap(f"hex-{t.lower()}", x, RG_Y[2], KW, KH, last, kit.text_legend(t, 30, weight=700, stretch=1.05))


def keys(model, m):
    s = m["keys"]
    down, up, left, right = arrow_keys(s)
    bold = dict(weight=700) if model == "1445" else {}
    basic = ("basic", "green", narrow("BASIC", 72))
    def_, brk = ("def", s, narrow("DEF", 58, **bold)), ("brk", s, narrow("BRK", 62, **bold))
    shift = ("shift", "yellow", narrow("SHIFT", 70))
    comma_key = ("comma", comma())
    if model == "1440":
        base.left_block([("cal", "green", narrow("CAL", 58)), basic, brk, def_, down, up, left, right, None, shift], s, comma_key)
        number_system_keys(m, ("stat", kit.icon_legend("updown", 24)), "black")
        block([("7", "8", "9", ("div", divide), ("xm", x_to_m, BLUE_KEY)),
               ("4", "5", "6", ("mul", multiply), ("rm", kit.text_legend("RM", 34, weight=700, width=74), BLUE_KEY)),
               ("1", "2", "3", SIGN["minus"], ("mplus", m_plus(32, 35, 34, 3.6), BLUE_KEY)),
               ("0", ("sign", plus_minus), SIGN["dot"], SIGN["plus"], SIGN["eq"])], m)
        return
    if model == "1445":
        base.left_block([("logic", "green", narrow("LOGIC", 76)), basic, brk, def_, down, up, left, right,
                         ("hash", s, kit.text_legend("#", 30, weight=700, stretch=1.1)), shift], s, comma_key, bold)
        number_system_keys(m, ("bit", kit.text_legend("bit", 28, weight=700, width=46)), "black")
        block([("7", "8", "9", ("div", divide), ("del", kit.text_legend("DEL", 36, stroke=2.6, width=98))),
               ("4", "5", "6", ("mul", multiply), ("bs", kit.text_legend("BS", 36, stroke=2.6, width=70))),
               ("1", "2", "3", SIGN["minus"], ("ins", kit.text_legend("INS", 36, stroke=2.6, width=86))),
               ("0", ("sign", plus_minus), SIGN["dot"], SIGN["plus"], SIGN["eq"])], m)
        return
    base.left_block([basic, def_, brk, ("semicolon", s, semicolon), (comma_key[0], s, comma_key[1]),
                     down, up, left, right, shift],
                    s, ("eq", kit.sign_legend("eq", 34)))
    if model != "1417g":
        base.school_block([[("hyp", "hyp"), ("npr", "NPR"), ("int", "INT"), ("tab", "TAB"), ("fse", "F↔E")],
                           *base.FUNCTIONS[1:]], m["big"], s, "red")
        return
    for y, row in zip(RG_Y, ((("hyp", "hyp"), ("npr", "NPR"), ("rcp", "RCP"), ("deg", "DEG"), ("fse", "F↔E")),
                             (("sin", "SIN"), ("cos", "COS"), ("tan", "TAN"), ("ln", "LN"), ("log", "LOG"), ("mdf", "MDF")),
                             (("pi", "π"), ("squ", "SQU"), ("cub", "CUB"), ("pow", "∧"), ("lpar", "("), ("rpar", ")")))):
        for x, (ident, t) in zip(RG_X, row):
            cap(ident, x, y, KW, KH, s, base.function_key(t))
    cap("cl", RG_X[5], RG_Y[0], KW, KH, "red", kit.text_legend("CL", 28, stretch=1.1, stroke=1.6))
    word = lambda t, w: narrow(t, w, cap=39, stroke=1.4)  # noqa: E731
    block([("7", "8", "9", SLASH, ("const", word("CONST", 97))),
           ("4", "5", "6", STAR, ("rcm", word("R·CM", 97), BLUE_KEY)),
           ("1", "2", "3", SIGN["minus"], ("mplus", m_plus(44, 45, 44, 3.4), BLUE_KEY)),
           ("0", SIGN["dot"], ("exp", base.exponent), SIGN["plus"], ("enter-num", word("ENTER", 97)))], m)


# ---------------------------------------------------------------- the plate
AREAS = {
    "1440": [(83, 65, 262, 423), (1570, 66, 2506, 186), (1570, 193, 2506, 306), (1570, 314, 2506, 428)],
    "1416g": [(74, 46, 262, 430), (1570, 48, 2496, 187), (1570, 194, 2496, 309), (1570, 316, 2496, 429)],
    "1417g": [(48, 57, 214, 493), (1603, 60, 2504, 185), (1603, 191, 2349, 308), (1603, 313, 2349, 426)],
    "1445": [(46, 59, 201, 421), (1592, 62, 2518, 427)],
}
TINTS = {"1416g": [(72, 779, 1594, 912), (72, 912, 1292, 1050)], "1417g": [(98, 778, 1593, 914), (98, 914, 1293, 1046)]}
PRINTS = {"1440": print_1440, "1416g": print_1416g, "1417g": print_1417g, "1445": print_1445}


def draw(model, state):
    m = MODELS[model]
    body = "1416g" if model == "1416gs" else model
    w = m["window"]
    state.text = [t.upper() for t in state.text]   # the keyboard has no small letters
    g = kit.Glass(w["glass"], w["text"], w["pitch"], w["dot"], 24, cell_pitch=(w["cell"], 0), marks=marks(model, w, m["bars"]),
                  colours=m["lcd"], radius=3)
    base.window_defs(m["bezel"], m["mask"], g, KANJI)
    kit.plate(base.PLATE, m["plate"], radius=22, areas=[(a, m["panel"]) for a in AREAS[body]]
              + [(a, m["tint"]) for a in TINTS.get(body, ())])
    layer("print-text")
    x, *ys = m.get("power", w["power"])
    for y, t in zip(ys, ("POWER", "ON", "OFF")):
        kit.label(x, y, t, 19.5, m["panel_ink"], stretch=1.1, stroke=0.6 if model == "1445" else 0)
    PRINTS[body](m)
    if model == "1417g":
        # The reset switch behind its hole.
        emit('<circle cx="132" cy="454" r="25" fill="#23211f"/><circle cx="133" cy="455" r="18" fill="#4c4844"/>'
             '<circle cx="131" cy="452" r="8" fill="#6b6660"/>')
    end()
    layer("display")
    display(model, m, g, state)
    end()
    layer("keys")
    keys(model, m)
    end()
    power = kit.Switch("power", m.get("switch", w["switch"]), ("on", "off"))
    base.power_switch(power, state)
    return kit.Plate((W, H), g, [power])


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
