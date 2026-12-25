#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1450 / EL-5520 / PC-1460 / PC-1425 faceplates and their Japanese models.

The body is the PC-1475's plate (182 x 72 mm) with a one-line glass: a QWERTY block with SHIFT (or LOCK), DEF and SML
in front of it, three rows of function keys and a brown numeric block. The PC-1450 (EL-5520 in the USA) has 16
characters and the PC-1401's functions, the PC-1460 24 characters and a MATRIX mode, the PC-1425 the statistics
keyboard in white caps. The Japanese PC-1460 and PC-1425 add three kana keys and blue areas behind them.
The kit (caps, labels, glass, switch, command line) is tools/faceplate/platekit.py.

Geometry: in canvas units, 4.05 to a pixel of the flat scans of pocket.free.fr (640 px for the 182 mm). The key wells
lie on exact grids fitted to the PC-1450's scan; the others' lie on the same grids within 3 units. The print is
measured on the scans, the dots' and indicators' height in the window on the PC-1401's and the PC-1403's glass
(build_svg.GLASSES), because the scans show it with its parallax: the lines appear about 13 units too high.

The glasses: the PC-1460's and the PC-1425's is the PC-1403's (24 cells, five bars at the left, three at the right,
the same RAM bits), its indicators named as the emulator's core names them. The PC-1425 prints other captions under
the bars: STAT stands where the PC-1403 has its BAR1, RUN and PRO where it has PRO and BAR5; the bar between CAL and
RUN (BAR3) and two at the right (BAR6, BAR7) have no caption. The PC-1450's has the PC-1401's 16 cells, and KANA,
SMALL and SML between HYP and DEG, as its ROM lights them.

Layers (bottom to top): case, body, print-areas, lighting (the kit's plate), print-lines, print-text, display (bezel,
window with its captions, #lcd-bg, #lcd-on, #lcd-segments), switch-power, keys (data-x/y/w/h = the key well).

Usage: build_svg_1450.py --model 1450|el5520|1460|1460j|1425|1425j [--text 'line'] [--cursor 0,COL]
                         [--segments SML,DE,G,RUN | all] [--switch power=off] [--segments-art] [--list]
                         [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json (the kit's). Without --text, --cursor and --segments
the LCD is off: the faceplate.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from svgkit import emit, end, icon, ink_text, layer  # noqa: E402

W, H = 2592, 1034
KANJI = "乱数最大印合計平均小偏差値統挿入分布関文実行表力欠測替削除ァィ　"   # with the wide space

# ---------------------------------------------------------------- geometry
PLATE = (3, 6, 2589, 1025)
QX, QY = [90.3 + 142.62 * i for i in range(11)], [510.3 + 128.2 * i for i in range(4)]
FX, FY = [1701 + 142.5 * i for i in range(6)], [82 + 114.2 * i for i in range(3)]
NX, NY = [1702 + 171.1 * i for i in range(5)], [433 + 149.3 * i for i in range(4)]
SMALL, BIG, ENTER_W = (104, 68), (131, 96), 246
POWER = kit.Switch("power", (88, 214, 78, 86), ("on", "off"))
RIM, BEZEL = (225, 25, 1626, 457), (237, 29, 1614, 446)
RECESS, MASK, WINDOW = (406, 130, 1441, 406), (431, 156, 1425, 385), (504, 166, 1354, 344)

# ---------------------------------------------------------------- colours
PRINT, WHITE, BAR = "#262422", "#f1f1ef", "#85492f"
BLUE_AREA, MINT, TEAL = "#a9b8d2", "#a6d2c0", "#4fc4b4"
CAPS = {
    #          face      its edge   skirt     legend
    "metal":  ("#bbbcb8", "#d0d1cd", "#8f908c", "#161616"),
    "olive":  ("#b0a78c", "#c6bea6", "#857d64", "#1b1a17"),
    "white":  ("#e6e1da", "#f3f0eb", "#aca69e", "#353c47"),
    "cream":  ("#eae5d9", "#f6f2ea", "#aea898", "#2c3558"),
    "brown":  ("#46362a", "#5e4b3c", "#2d2219", "#f4f3ef"),
    "black":  ("#38383a", "#4e4e50", "#222224", "#f4f3ef"),
    "umber":  ("#5b4f47", "#726459", "#3a322c", "#f4f3ef"),
    "slate":  ("#525456", "#696b6d", "#343638", "#f4f3ef"),
    "green":  ("#2a5a47", "#3f7560", "#193b2e", "#e8f0ea"),
    "orange": ("#eba42c", "#f4bb57", "#b97a14", "#6e4a1c"),
    "red":    ("#e8543c", "#f27a62", "#b23a26", "#ffffff"),
    "darkred": ("#c02c2a", "#d24a44", "#871b1a", "#ffffff"),
}
STEEL = "#4da0e6"            # x->M, RM, M+ on the caps

# ---------------------------------------------------------------- the glasses
def _marks(y, words, bars, bar_y):
    """The indicators: the top row's by their ink's left and right at the height y, the bars by their centres."""
    kinds = {"KANA": dict(kind="kana", text="カナ"), "SMALL": dict(kind="small", text="小"), "(": dict(kind="lparen"),
             ")": dict(kind="rparen"), "M": dict(kind="inverted")}
    marks = {n: kit.Mark((x0, y[0], x1, y[1]), **kinds.get(n, {})) for n, (x0, x1) in words.items()}
    return marks | {n: kit.Mark((x - 10.5, bar_y, x + 10.5, bar_y + 10.9), "bar") for n, x in bars.items()}


# The PC-1403's top row, set by the PC-1460's SML and DEG.
_TOP_24 = {"BUSY": (526.0, 585.0), "DEF": (594.3, 633.4), "SHIFT": (694.1, 759.3), "HYP": (767.3, 809.0),
           "KANA": (914.6, 946.4), "SMALL": (954.3, 981.2), "SML": (989.6, 1040.2), "DE": (1048.0, 1074.2),
           "G": (1078.2, 1090.9), "RAD": (1096.0, 1139.2), "(": (1229.0, 1236.4), ")": (1256.5, 1263.9),
           "M": (1274.1, 1296.1), "E": (1304.5, 1318.4)}
_TOP_16 = {"BUSY": (542.7, 610.1), "DEF": (620.0, 667.2), "SHIFT": (724.1, 801.8), "HYP": (815.7, 870.1),
           "KANA": (904.0, 938.0), "SMALL": (949.0, 978.0), "SML": (989.0, 1045.0), "DE": (1055.0, 1087.7),
           "G": (1090.6, 1107.6), "RAD": (1110.9, 1165.3), "(": (1219.8, 1228.0), ")": (1247.2, 1254.8),
           "M": (1269.6, 1292.1), "E": (1300.4, 1314.9)}
_COLOURS = ("#bfc79c", "#b3bc90", "#a6af85")
# bars: their centres; ticks: the print's, 1 right of them. captions: the ink's left and right; basic: the dark box;
# bracket: from RUN's tick into it.
GLASSES = {
    "1450": dict(
        glass=dict(origin=(540, 232), pitch=(7.77, 10.36), dot=(6.9, 9.5), chars=16, cell_pitch=(49.35, 0)),
        top=_TOP_16, top_y=(191.3, 211.8), bar_y=318,
        bars={"CAL": 581, "RUN": 643.5, "PRO": 703.5, "STAT": 1219, "PRINT": 1280},
        captions={"CAL": (561, 604), "RUN": (622, 668), "PRO": (683, 730), "STAT": (1194, 1245), "PRINT": (1260, 1326)},
        basic=(741.5, 821)),
    "1460": dict(
        glass=dict(origin=(524, 228.2), pitch=(5.81, 9.83), dot=(5.25, 9.05), chars=24, cell_pitch=(33.6, 0)),
        top=_TOP_24, top_y=(188.7, 207.4), bar_y=315.5,
        bars={"BAR1": 547, "CAL": 608, "RUN": 668, "PRO": 729, "BAR5": 790, "MATRIX": 1184, "STAT": 1244, "PRINT": 1303},
        captions={"CAL": (588, 632), "RUN": (648, 694), "PRO": (707, 755), "MATRIX": (1117, 1201), "STAT": (1221, 1271),
                  "PRINT": (1286, 1351)},
        basic=(769, 846.5)),
}
GLASSES["1425"] = GLASSES["1460"] | dict(
    bars={"STAT": 547, "CAL": 608, "BAR3": 668, "RUN": 729, "PRO": 790, "BAR6": 1184, "BAR7": 1244, "PRINT": 1303},
    captions={"STAT": (525, 575), "CAL": (589, 632), "RUN": (711, 757), "PRO": (770, 818), "PRINT": (1270, 1335)},
    basic=(824, 901))

# ---------------------------------------------------------------- models
#   plate, light, dark   the plate, its light tint (print areas) and its dark one (function keys)
#   frames     the BASIC keywords' and the MATRIX keys' areas framed (PC-1460), else plain areas (PC-1450)
#   power      the tint around the POWER switch; functions: that of the function keys, or None
#   keys, big  the caps' schemes; cce that of C-CE; ink the shift symbols' colour
#   bezel      its colour's three stops; ribs: the second colour of its horizontal ribs, or None; bevel, mask
#   left       the key before Q: SHIFT or LOCK; fse its legend; kana: the Japanese keys and print
MODELS = {"1450": dict(
    name="Calc-U-1450", glass="1450", stat=False, plate="#c1c6c7", light="#b0afa6", dark="#949285", frames=False,
    power="#949285", functions="#949285", keys="metal", big="brown", cce="red", ink="#8f4526",
    bezel=("#3b2b1c", "#30231a", "#241910"), ribs=None, bevel="#57454a", mask=("#5b666a", "#68757a"),
    left="SHIFT", fse="F↔E", kana=False)}
MODELS["el5520"] = MODELS["1450"] | dict(
    name="Calc-U-5520", plate="#cfcec7", light="#bbb7a8", dark="#9e9a89", power="#9e9a89", functions="#9e9a89",
    cce="darkred", bezel=("#33241d", "#281b15", "#1c120d"))
MODELS["1460"] = MODELS["1450"] | dict(
    name="Calc-U-1460", glass="1460", plate="#c9cac8", light="#b6b1a5", frames=True, power="#b6b1a5", functions="#b6b1a5",
    bezel=("#51473a", "#463d31", "#3b3328"), ribs="#332b20", left="LOCK", fse="FSE")
MODELS["1460j"] = MODELS["1460"] | dict(
    name="Calc-U-1460", plate="#cfcdc7", light="#c2cbc2", power="#c4c7c1", functions=None, keys="olive", big="black",
    bezel=("#5a5b58", "#4e504d", "#434542"), ribs="#393b38", bevel="#6a6664", kana=True)
MODELS["1425"] = MODELS["1460"] | dict(
    name="Calc-U-1425", glass="1425", stat=True, plate="#c5c9c7", dark="#8a887b", power=None, keys="white", big="umber",
    bezel=("#54443a", "#483a31", "#3c2f27"), ribs=None, bevel="#6d5a55", left="SHIFT", ink="#8a4a2f",
    legend="#2f7a80")
MODELS["1425j"] = MODELS["1425"] | dict(
    name="Calc-U-1425", plate="#c2c7c2", dark="#9a9e9c", keys="cream", big="slate", kana=True,
    bezel=("#646462", "#595957", "#4e4e4c"), bevel="#77746c", legend="#2c3f70")


# ---------------------------------------------------------------- labels
def m(text, **o):
    """A part of a label in italic mathematics."""
    return text, dict(family="math", **o)


def sup(text, family="sans"):
    return text, dict(family=family, cap=0.68, up=0.55, gap=0.1)


def put(x, y, what, cap, colour, **kw):
    """A label: a text, a list of the kit's word parts, or a drawing function (x, y, cap, colour)."""
    if callable(what):
        what(x, y, cap, colour)
    elif isinstance(what, str):
        kit.label(x, y, what, cap, colour, **kw)
    else:
        kit.words(x, y, what, cap, colour, **kw)


def arrows(x0, x1, y, size, colour, heads="right"):
    """A flat arrow from x0 to x1 with filled heads `size` high: right, left, both or down (x0 = x, x1 = the length)."""
    if heads == "down":
        emit(f'<path d="M{x0 - size * 0.16:.1f},{y - x1 / 2:.1f} h{size * 0.32:.1f} V{y + x1 / 2 - size:.1f} h{size * 0.3:.1f} '
             f'L{x0:.1f},{y + x1 / 2:.1f} L{x0 - size * 0.46:.1f},{y + x1 / 2 - size:.1f} h{size * 0.3:.1f} Z" fill="{colour}"/>')
        return
    head = 0.6 if heads == "both" else 0.85
    a, b = x0 + (size * 0.5 if heads == "both" else 0), x1 - size * 0.5
    emit(f'<path d="M{a:.1f},{y:.1f} H{b:.1f}" stroke="{colour}" stroke-width="{size * 0.24:.2f}"/>')
    emit(f'<path d="M{x1:.1f},{y:.1f} l{-size * head:.1f},{-size / 2:.1f} v{size:.1f} Z" fill="{colour}"/>')
    if heads == "both":
        emit(f'<path d="M{x0:.1f},{y:.1f} l{size * head:.1f},{-size / 2:.1f} v{size:.1f} Z" fill="{colour}"/>')


def barred(letter, bold=False):
    """x or y with the mean's bar."""
    def draw(x, y, cap, colour):
        kit.label(x, y, letter, cap * 1.12, colour, family="math", weight=700 if bold else 400)
        emit(f'<path d="M{x - 0.32 * cap:.1f},{y - 0.42 * cap:.1f} h{0.85 * cap:.1f}" stroke="{colour}" '
             f'stroke-width="{0.11 * cap:.1f}"/>')
    return draw


def primed(letter, bold=False):
    def draw(x, y, cap, colour):
        kit.label(x - 0.2 * cap, y, letter, cap * 1.12, colour, family="math", weight=700 if bold else 400)
        emit(f'<path d="M{x + 0.45 * cap:.1f},{y - 0.6 * cap:.1f} l{-0.16 * cap:.1f},{0.42 * cap:.1f}" stroke="{colour}" '
             f'stroke-width="{0.14 * cap:.1f}"/>')
    return draw


def root(index, radicand=""):
    """The n-th root's sign, its index and a small radicand."""
    def draw(x, y, cap, colour):
        x -= 0.15 * cap
        kit.label(x - 0.68 * cap, y - 0.18 * cap, index, cap * 0.7, colour, family="sans" if index.isdigit() else "math")
        wide = 1.15 if radicand else 1.35
        emit(f'<path d="M{x - 0.45 * cap:.1f},{y + 0.15 * cap:.1f} l{0.18 * cap:.1f},{-0.1 * cap:.1f} '
             f'l{0.24 * cap:.1f},{0.5 * cap:.1f} '
             f'l{0.3 * cap:.1f},{-1.1 * cap:.1f} h{wide * cap:.1f}" fill="none" stroke="{colour}" stroke-width="{0.11 * cap:.1f}"/>')
        if radicand:
            kit.label(x + 0.78 * cap, y + 0.1 * cap, radicand, cap * 0.85, colour, family="math")
    return draw


def chevron(d):
    def draw(x, y, cap, colour):
        kit.path({"<": "M9,-8 L-9,0 L9,8", ">": "M-9,-8 L9,0 L-9,8", "^": "M-8,9 L0,-9 L8,9"}[d], colour, 2.7,
                 at=(x, y), scale=round(cap / 18, 3))
    return draw


def quotes(x, y, cap, colour):
    for dx in (-6, 3):
        emit(f'<path d="M{x + dx:.1f},{y - 9:.1f} h4.4 l-0.9,14 h-2.6 Z" fill="{colour}"/>')


def low(text):
    """: and ; are print without a capital's height."""
    def draw(x, y, cap, colour):
        kit.label(x, y - 2, text, cap * 1.2, colour, weight=700)
    return draw


def to(*parts, wide=20):
    """An arrow in front of a label."""
    def draw(x, y, cap, colour):
        w = 0
        for p in parts:
            t, o = p if isinstance(p, tuple) else (p, {})
            w += kit.ink_width(t, cap, o.get("family", "sans")) + 2
        a = x - (wide + 3 + w) / 2
        arrows(a, a + wide, y, 0.62 * cap, colour)
        kit.words(a + wide + 5, y, [p if isinstance(p, tuple) else (p, {}) for p in parts], cap, colour, anchor="start")
    return draw


def fe(cap_width):
    """F<->E."""
    def draw(x, y, cap, colour, **kw):
        w = cap_width
        kit.label(x - w / 2, y, "F", cap, colour, anchor="start", **kw)
        kit.label(x + w / 2, y, "E", cap, colour, anchor="end", **kw)
        arrows(x - 0.2 * w, x + 0.18 * w, y, 0.62 * cap, colour, "both")
    return draw


SX, SY, GX, GY = ([("S", {}), m("x")], [("S", {}), m("y")], [("σ", {}), m("x")], [("σ", {}), m("y")])
SUM = lambda *p: [("Σ", {}), *p]  # noqa: E731
SUM_X, SUM_Y, SUM_XY = SUM(m("x")), SUM(m("y")), SUM(m("x"), m("y"))
SUM_X2, SUM_Y2 = SUM(m("x"), sup("2")), SUM(m("y"), sup("2"))
XY = [("(", {}), m("x"), (",", dict(up=-0.32, cap=0.8)), m("y"), (")", {})]


# ---------------------------------------------------------------- body & prints
def areas(M):
    a = []
    if M["power"]:
        a.append(((37, 26, 224, 384 if not M["frames"] else 391), M["power"]))
    if M["stat"]:
        a += [((1680, 41, 2538, 383), M["dark"]), ((1825, 40, 2393, 71), MINT), ((1680, 156, 2538, 186), MINT),
              ((1680, 270, 2538, 300), MINT), ((63, 716, 225, 759), MINT), ((1074, 843, 1354, 881), MINT),
              ((227, 973, 1354, 1012), MINT), ((1376, 973, 1622, 1013), MINT),
              ((2210, 688, 2346, 726) if M["kana"] else (2199, 684, 2372, 723), MINT),
              ((2382, 838, 2516, 875) if M["kana"] else (2371, 836, 2543, 874), MINT)]
    else:
        f = M["functions"]
        if f:
            a += [((1628, 28, 2532, 156.5), f), ((1628, 161.5, 2388, 271), f), ((1628, 276, 2532, 386), f)]
            if not M["frames"]:
                a.append(((2391, 161.5, 2532, 274), f))
        t = M["light"]
        if M["frames"]:
            a.append(((926, 458, 1209, 592), t))
        else:
            a += [((33, 388, 1207.5, 590), t), ((1212, 440, 1490, 590), t), ((1494.5, 388, 1678, 590), t)]
        a += [((213, 712 if not M["frames"] else 722, 1678, 841 if not M["frames"] else 847), t),
              ((213, 840, 1351, 967 if not M["frames"] else 975), t)]
    if M["kana"]:
        a += [((493, 499, 923, 594), BLUE_AREA), ((62, 857, 214, 1012) if M["stat"] else (65, 859, 206, 987), BLUE_AREA)]
    return a


def lines(M):
    layer("print-lines")
    # STAT's frame, the statistics symbols' white boxes under ( and ) and beside the numeric block
    if not M["stat"]:
        kit.rect((2250, 342, 2532, 421), fill=M["plate"])
        kit.rect((2390.5, 157, 2532, 187), fill=BAR)
    if M["frames"] and not M["stat"]:
        kit.rect((926, 458, 1209, 497), fill=BAR)
    if M["kana"]:
        kit.rect((493, 458, 923, 498), fill="#4d4945")
    d = ["M162,489 H71 V589.5 H356.5 V489 H270"]            # MODE
    if M["stat"]:
        d += ["M225,1013 V715 H61 V844 H225 M61,760 H225",                           # DISTRIBUTION
              "M225,1013 H1356 V800 H1072 V884 H1356 M225,929 H1356"]                  # its functions
    else:
        d += ["M2390.5,157 H2532 V869 H2362 V421 M2390.5,157 V274 H2532 M2390.5,187 H2532",
              "M2250,342 H2532 M2250,342 V421 H2532 M2391,342 V421 M2362,571.5 H2532 M2362,721 H2532"]
        if M["frames"]:
            d += ["M926,458 H1209 V592 H926 Z M926,497 H1209", "M212,722 H1678 V848 H1351 V976 H212 Z"]
    kit.path(" ".join(d), PRINT, 2.8)
    end()


def text(M):
    layer("print-text")
    red, soft = M["ink"], "#33322f"
    jp = dict(family="jp")

    def row(xs, y, items, cap=18, colour=red, **kw):
        for x, t in zip(xs, items):
            if t:
                put(x, y, t, cap, colour, **kw)

    for t, y, w in (("POWER", 133, 111), ("ON", 190, 42), ("OFF", 326, 55)):
        kit.label(128, y, t, 21, soft, width=w)
    kit.label(216, 490, "MODE", 19, soft, width=84)
    qx = [x + 50 for x in QX]
    kit.label(qx[2] + 1, 490, "ON", 19, soft, width=40)
    if M["stat"] and M["kana"]:
        kit.label(1567, 486, "削　除", 24, red, width=68, **jp)
    elif M["stat"]:
        kit.label(1567, 486, "DEL", 19, red, width=64)
    else:
        kit.label(1279, 489, "DEL", 19, red, width=53)
        kit.label(1425, 489, "INS", 19, red, width=45)
        if M["frames"]:
            kit.label(1067, 477, "MATRIX", 20, WHITE, width=109)
    signs = "!\"#$%&?@:;" if not M["stat"] else "\";:#?$&<>@"
    for x, c in zip(qx[1:], signs):
        put(x + 1, 614, {'"': quotes, ":": low(c), ";": low(c), "<": chevron(c), ">": chevron(c)}.get(c, c), 21, red)
    if M["kana"]:
        ink = ((618, 121), (799, 122)) if M["stat"] else ((636, 92), (781, 93))
        for (x, w), t in zip(ink, ("ローマ字", "カナ変換")):
            kit.label(x, 478, t, 25 if M["stat"] else 21, WHITE, width=w, stroke=0.6, **jp)
        a = (690, 725) if M["stat"] else (697, 721)
        arrows(*a, 478, 14, WHITE)
        kit.label(136, 876 if M["stat"] else 878, "小文字", 24, soft, width=82 if M["stat"] else 68, **jp)
    y0, y1 = (748, 878) if M["frames"] else (745, 873)
    if M["stat"]:
        row([qx[i] + 1 for i in range(1, 8)], y0, ("sin", "cos", "tan", "log", "ln", "nPr", "nCr"), 21)
        kit.words(qx[8] + 4, y0, [m("y"), sup("x", "math"), ("(", {}), ("Λ", dict(cap=0.8)), (")", {})], 21, red)
        put(qx[9] + 3, y0, root("x", "y"), 21, red)
        put(qx[10] + 1, y0, "!", 21, red)
        row([qx[i] + 1 for i in range(1, 6)], y1, ([("sin", {}), sup("−1")], [("cos", {}), sup("−1")], [("tan", {}), sup("−1")],
                                                  [("10", {}), sup("x", "math")], [m("e", cap=1.1), sup("x", "math")]), 21)
        kit.label(qx[7] + 1, 862, "B", 22, soft)
        kit.label(qx[8] - 1, 862, "P", 22, soft)
        chi = [m("χ", cap=1.15, stroke=0.7, gap=0), sup("2")]
        P, X = [("(", {}), ("p", {}), (")", {})], [("(", {}), m("x", stroke=0.5), (")", {})]
        row([qx[i] + 1 for i in range(1, 9)], 992, ([("N", {})] + P, [("N", {})] + X, [("t", {})] + P, [("t", {})] + X,
                                                    chi + P, chi + X, [("F", {})] + P, [("F", {})] + X), 23, soft)
        if M["kana"]:
            kit.label(1493, 992, "実　行", 28, soft, width=90, **jp)
            kit.label(143, 738, "分布関数", 27, soft, width=130, **jp)
        else:
            kit.label(1499, 992, "EXECUTE", 23, soft, width=182)
            kit.label(143, 738, "DISTRIBUTION", 24, soft, family="cond", width=146)
    else:
        words = [("INPUT", 86), ("IF", 24), ("THEN", 76), ("GOTO", 82), ("FOR", 58), ("TO", 37), ("STEP", 74), ("NEXT", 74),
                 ("LIST", 61), ("RUN", 62)]
        for x, (t, w) in zip(qx[1:], words):
            kit.label(x + 1, y0, t, 19, red, width=w)
        words = [("PRINT", 85), ("USING", 90), ("GOSUB", 105), ("RETURN", 122), ("DIM", 55), ("END", 58), ("CSAVE", 94),
                 ("CLOAD", 101)]
        for x, (t, w) in zip(qx[1:], words):
            kit.label(x + 1, y1, t, 19, red, width=w)
    kit.label(1458, y1, "P", 19, red)
    kit.label(1520, y1, "NP", 19, red, width=36)
    arrows(1471, 1497, y1, 13, red, "both")
    (stat_functions if M["stat"] else functions)(M, row)
    (stat_numbers if M["stat"] else numbers)(M, row)
    end()


def functions(M, row):
    """The scientific models' labels above the function keys, the hexadecimal digits right of them."""
    black = "#24221f"
    row((1748, 1893, 2036, 2179, 2324, 2462), 62, ("archyp", [("sin", {}), sup("−1")], [("cos", {}), sup("−1")],
                                                 [("tan", {}), sup("−1")], "TAB", "CA"), 17)
    row((1751, 1894, 2025, 2165, 2322), 179, (to("DEC"), to("D.MS"), [m("e", cap=1.15), sup("x", "math")],
                                            [("10", {}), sup("x", "math")], to(m("r"), ("θ", {}), wide=18)), 17)
    row((1739, 1880, 2026, 2170, 2321, 2464), 294, ([m("π", cap=1.15)], root("x", "y"), root("3"), [m("Δ"), ("%", {})],
                                                  to(m("x"), m("y"), wide=18), [m("n", cap=1.15), ("!", {})]), 17)
    for x, y, t in ((2056, 179, "E"), (2199, 179, "F"), (1767, 294, "A"), (1918, 294, "B"), (2064, 294, "C"), (2206, 294, "D")):
        kit.label(x, y, t, 17, black)
    kit.label(2463, 172, "STAT", 17, WHITE, width=59)


def numbers(M, row):
    """The scientific models' labels in and around the numeric block."""
    red, black = M["ink"], "#24221f"
    xs = (1766, 1937, 2108, 2278)
    row(xs, 410, (barred("y"), SY, GY), 17)
    row(xs, 565, (barred("x"), SX, GX, chevron("<")), 17)
    row(xs, 716, ("r", "a", "b", chevron(">")), 18)
    row(xs, 862, (primed("x"), primed("y"), "DRG", chevron("^")), 17)
    for x, y, t, c in ((2270, 402, "n", black), (2353, 402, SUM_XY, red), (2425, 402, SUM_X, black), (2496, 402, SUM_X2, red),
                       (2394, 549, SUM_Y, black), (2492, 549, SUM_Y2, red), (2448, 699, XY, black)):
        put(x, y, t, 18, c)
    kit.label(2405, 849, "DATA", 17, black, width=58)
    kit.label(2501, 849, "CD", 17, red, width=35)


def stat_functions(M, row):
    """The PC-1425's labels above the function keys."""
    ink = "#4d4a3f"
    xs = (1753, 1895, 2038, 2183, 2324, 2466)
    row(xs, 56, (None, to("Y", wide=22), SUM_XY, SUM_Y, SUM_Y2, "CA"), 20, ink)
    row(xs, 172, (barred("y"), SY, GY, "r", "a", "b"), 20, ink)
    if M["kana"]:
        for x, t, w in ((1751, "ファイル", 122), (1892, "印　字", 74), (2039, "合計/平均", 138), (2181, "最　小", 76),
                        (2322, "偏差値", 90)):
            kit.label(x, 285, t, 24, ink, family="jp", width=w)
    else:
        for x, t, w in ((1752, "FILE", 69), (1894, "PRINT", 95), (2040, "TOTAL", 113), (2183, "MIN", 63), (2324, "D.V.", 55)):
            kit.label(x, 285, t, 21, ink, width=w)


def stat_numbers(M, row):
    """The PC-1425's labels around the numeric block."""
    red, soft, blue = M["ink"], "#33463f", "#4a58ae"
    kit.label(2281, 405, "(", 23, red)
    kit.label(2286, 556, ")", 23, red)
    kit.words(2430, 407, [m("x", cap=1.2, stroke=0.5)], 20, blue)
    arrows(2440, 2456, 408, 11, blue)
    kit.label(2472, 407, "M", 20, blue, width=22)
    kit.label(2454, 557, "RM", 20, blue, width=45)
    kit.label(2454, 708, "M+", 20, blue, width=46)
    fe(78)(1942, 860, 20, red)
    kit.label(2113, 860, "DRG", 20, red, width=76)
    kit.label(2287, 860, "TAB", 20, red, width=66)
    if M["kana"]:
        kit.label(2278, 707, "欠測値", 28, soft, family="jp", width=100)
        kit.label(2449, 856, "入　替", 27, soft, family="jp", width=84)
    else:
        kit.label(2286, 704, "MISSING DATA", 24, soft, family="cond", width=148)
        kit.label(2457, 855, "TRANSPOSE", 24, soft, family="cond", width=152)


# ---------------------------------------------------------------- keys
def legend(what, cap, colour=None, **kw):
    """A cap's legend for the kit's key(): put() a little below the cap's middle, as printed."""
    return lambda x, y, ink: put(x, y + 2, what, cap, colour or ink, **kw)


def beside(x_shift, what, cap, **kw):
    return lambda x, y, ink: put(x + x_shift, y + 2, what, cap, ink, **kw)


def both(*legends):
    def draw(x, y, ink):
        for one in legends:
            one(x, y, ink)
    return draw


def arrow_word(word, width):
    """->HEX, ->DEG: the arrow and a bold narrow word."""
    def draw(x, y, ink):
        arrows(x - 37, x - 19, y + 3, 14, ink)
        kit.label(x + 12, y + 2, word, 26, ink, family="cond", weight=700, width=width)
    return draw


def dakuten(x, y, ink):
    """The key of the voicing marks and the comma."""
    for dx in (0, 9):
        emit(f'<path d="M{x - 32 + dx:.1f},{y - 14:.1f} l6,11" stroke="{ink}" stroke-width="4.6" stroke-linecap="round"/>')
    kit.label(x + 1, y - 2, ",", 34, ink, weight=700)
    emit(f'<circle cx="{x + 24:.1f}" cy="{y - 7:.1f}" r="6.5" fill="none" stroke="{ink}" stroke-width="3.6"/>')


def sqrt(x, y, ink):
    icon("sqrt", x, y + 1, 27, ink)


def x_to_m(x, y, ink):
    kit.label(x - 31, y + 2, "x", 33, ink, family="math", weight=700, width=30)
    arrows(x - 13, x + 6, y + 4, 15, ink)
    kit.label(x + 27, y + 2, "M", 30, ink, weight=700, width=36)


def slashed(sign_, extra):
    """/ and * right below the numeric block's division and multiplication signs."""
    def draw(x, y, ink):
        kit.sign(sign_, x - 16, y + 3, 44, ink)
        kit.sign(extra, x + 26, y + 11, 27, ink)
        kit.sign(extra, x + 26.8, y + 11, 27, ink)
    return draw


def plus_minus(x, y, ink):
    kit.path("M-14,0 H14 M0,-14 V14", ink, 5.4, at=(x - 26, y - 2))
    kit.path("M-14,19 L15,-17", ink, 5.2, at=(x - 1, y + 3))
    kit.path("M-14,0 H14", ink, 5.4, at=(x + 28, y + 12))


DIGIT_W = {"1": 20}


def keys(M):
    layer("keys")
    small, big = CAPS[M["keys"]], CAPS[M["big"]]
    cond = lambda t, w, cap=26, **o: legend(t, cap, **dict(dict(family="cond", width=w, stroke=0.5), **o))  # noqa: E731
    bold = lambda t, cap=26, **o: legend(t, cap, weight=700, **o)  # noqa: E731

    def key(ident, x, y, what, scheme=small, size=SMALL):
        # the legends of the right-hand blocks stand right of their caps' middle, most so in the last column
        right = 0 if x < FX[0] - 1 else 2 if size == SMALL else 4 if x > NX[4] - 1 else 3
        kit.key(ident, (x, y, *size), scheme, lambda a, b, ink: what(a + right, b, ink))

    shift = cond("SHIFT", 68)
    stat, kana = M["stat"], M["kana"]
    key("stat" if stat else "cal", QX[0], QY[0], cond("STAT" if stat else "CAL", 58, 28, stroke=1.0), CAPS["green"])
    key("basic", QX[1], QY[0], cond("BASIC", 73, 28, stroke=0.8), CAPS["green"])
    key("brk", QX[2], QY[0], cond("BRK", 56))
    if kana:
        key("kana", QX[3], QY[0], legend("カナ", 29, family="jp", width=60, stroke=0.8))
        key("dakuten", QX[4], QY[0], dakuten)
        key("chouon", QX[5], QY[0], kit.sign_legend("minus", 34))
    for i, n, size in ((6, "down", 31), (7, "up", 31), (8, "left", 28), (9, "right", 28)):
        key(n, QX[i], QY[0], kit.icon_legend(n, size))
    if stat:
        key("ins", QX[10], QY[0], legend("挿入", 27, family="jp", width=59, stroke=0.4) if kana else cond("INS", 52))
    else:
        key("shift-right" if M["left"] == "SHIFT" else "shift", QX[10], QY[0], shift, CAPS["orange"])
    lock = M["left"] == "LOCK"
    key("lock" if lock else "shift", QX[0], QY[1], cond("LOCK", 64) if lock else shift, CAPS["orange"])
    key("def", QX[0], QY[2], cond("DEF", 53))
    key("sml", QX[0], QY[3], cond("SML", 67))
    for r, letters in enumerate(("QWERTYUIOP", "ASDFGHJKL,", "ZXCVBNM")):
        for i, ch in enumerate(letters):
            if ch == ",":
                key("comma", QX[i + 1], QY[r + 1], lambda x, y, ink: kit.label(x, y - 16, ",", 48, ink, weight=700))
            else:
                key(ch.lower(), QX[i + 1], QY[r + 1], bold(ch, 25, stretch=1.18))
    key("spc", QX[8], QY[3], cond("SPC", 59))
    key("enter", QX[9], QY[3], cond("ENTER", 96), size=(ENTER_W, SMALL[1]))

    rows = stat_rows(M, cond) if stat else science_rows(M, cond, bold)
    for y, line in zip(FY, rows):
        for x, (ident, what) in zip(FX, line):
            scheme = CAPS["orange"] if ident == "shift-right" else CAPS[M["cce"]] if ident == "cce" else small
            key(ident, x, y, what, scheme)

    if stat:
        green = "#7fc7a8"
        column = [("table", cond("TABLE", 100, 40, colour=green, stroke=1.6)),
                  ("data-down", both(lambda x, y, ink: arrows(x - 45, 40, y + 2, 17, green, "down"),
                                     lambda x, y, ink: kit.label(x + 12, y + 2, "DATA", 40, green, family="cond", width=76,
                                                                  stroke=1.6))),
                  ("data-right", both(lambda x, y, ink: arrows(x - 28, x + 28, y - 18, 15, green),
                                      lambda x, y, ink: kit.label(x, y + 14, "DATA", 27, green, width=98, stroke=1.0)))]
        if kana:
            jp = dict(family="jp", stroke=0.8)
            column = [("table", legend("表", 42, green, **jp)),
                      ("data-down", both(lambda x, y, ink: arrows(x - 39, 40, y + 2, 15, green, "down"),
                                         lambda x, y, ink: kit.label(x + 14, y + 3, "入力", 36, green, width=70, **jp))),
                      ("data-right", both(lambda x, y, ink: arrows(x - 28, x + 28, y - 18, 15, green),
                                          lambda x, y, ink: kit.label(x, y + 15, "入 力", 30, green, width=82, **jp)))]
    else:
        column = [("xm", lambda x, y, ink: x_to_m(x, y, STEEL)), ("rm", bold("RM", 31, colour=STEEL, width=71)),
                  ("mplus", bold("M+", 31, colour=STEEL, width=72))]
    signs = [("div", slashed("div", "slash")), ("mul", slashed("times", "ast")), ("minus", kit.sign_legend("minus", 46)),
             ("plus", kit.sign_legend("plus", 45))]
    for r, digits in enumerate(("789", "456", "123")):
        for i, ch in enumerate(digits):
            key(ch, NX[i], NY[r], bold(ch, 37, width=DIGIT_W.get(ch, 36)), big, BIG)
        key(signs[r][0], NX[3], NY[r], signs[r][1], big, BIG)
        key(column[r][0], NX[4], NY[r], column[r][1], big, BIG)
    key("0", NX[0], NY[3], bold("0", 37, width=39), big, BIG)
    key("sign", NX[1], NY[3], plus_minus, big, BIG)
    key("dot", NX[2], NY[3], kit.sign_legend("dot", 62), big, BIG)
    key("plus", NX[3], NY[3], signs[3][1], big, BIG)
    key("eq", NX[4], NY[3], kit.sign_legend("eq", 46), big, BIG)
    end()


def science_rows(M, cond, bold):
    B = dict(weight=700)
    MB = dict(family="math", weight=700)
    fse = (lambda x, y, ink: fe(72)(x, y + 2, 25, ink, **B)) if M["fse"] == "F↔E" else bold("FSE", 25, width=72)
    return [
        [("hyp", bold("hyp", 26, width=65)), ("sin", bold("sin", 26, width=52)), ("cos", bold("cos", 26, width=66)),
         ("tan", bold("tan", 26, width=55)), ("fse", fse), ("cce", legend("C·CE", 28, family="cond", weight=700, width=56))],
        [("hex", arrow_word("HEX", 50)), ("deg", arrow_word("DEG", 50)), ("ln", bold("ln", 26, width=32)),
         ("log", bold("log", 26, width=54)),
         ("recip", both(beside(-13, "1/", 26, width=32, **B), beside(20, "x", 30, width=27, **MB))),
         ("stat", kit.icon_legend("updown", 24))],
        [("exp", bold("EXP", 25, width=68)),
         ("pow", both(beside(-10, "y", 31, width=26, **MB),
                      lambda x, y, ink: kit.label(x + 13, y - 7, "x", 21, ink, width=18, **MB))),
         ("sqrt", sqrt),
         ("sq", both(beside(-8, "x", 33, width=29, **MB), lambda x, y, ink: kit.label(x + 17, y - 6, "2", 16, ink, width=13, **B))),
         ("lpar", bold("(", 27)), ("rpar", bold(")", 27))],
    ]


def stat_rows(M, cond):
    ink = M["legend"]
    MB = dict(family="math", weight=700)
    pic = lambda draw, cap: (lambda x, y, _: put(x, y + 2, draw, cap, ink))  # noqa: E731
    B = dict(stroke=1.0)
    x_, two = m("x", weight=700, cap=1.15, up=0), ("2", dict(cap=0.62, up=0.5, stroke=0.8))
    to_x = both(lambda x, y, _: arrows(x - 30, x - 8, y + 2, 13, ink),
                lambda x, y, _: kit.label(x + 14, y + 2, "X", 26, ink, width=27, stroke=0.8))
    if M["kana"]:
        jp = lambda t, w, cap=28: legend(t, cap, ink, family="jp", width=w, stroke=0.9)  # noqa: E731
        rnd, top, sort, srch = jp("乱数", 61), jp("最大", 61), jp("ソート", 68), jp("サーチ", 71)
    else:
        rnd, top, sort, srch = (cond(t, w, 29, colour=ink) for t, w in (("RND", 63), ("MAX", 67), ("SORT", 61), ("SRCH", 63)))
    return [
        [("shift-right", cond("SHIFT", 68)), ("to-x", to_x), ("stat-n", legend("n", 34, ink, width=27, **B)),
         ("sum-x", pic([("Σ", B), x_], 26)), ("sum-x2", pic([("Σ", B), x_, two], 26)),
         ("cce", legend("C·CE", 28, family="cond", weight=700, width=56))],
        [("mean-x", pic(barred("x", True), 29)), ("s-x", pic([("S", B), x_], 26)),
         ("sigma-x", pic([("σ", dict(cap=1.2, **B)), x_], 26)),
         ("x-est", pic(primed("x", True), 28)), ("y-est", pic(primed("y", True), 28)), ("rnd", rnd)],
        [("sqrt", sqrt),
         ("sq", both(beside(-7, "x", 31, width=27, **MB),
                     lambda x, y, k: kit.label(x + 17, y - 5, "2", 16, k, stroke=0.8, width=14))),
         ("pct", legend("%", 27, width=35, **B)), ("max", top), ("sort", sort), ("srch", srch)],
    ]


# ---------------------------------------------------------------- display
def statistics(M):
    """The PC-1425's rule and its tab: STATISTICS in square letters, or 統計."""
    x1 = BEZEL[2]
    emit(f'<path id="tab" d="M{BEZEL[0]},119 H1291 Q1300,119 1304,112 L1325,72 Q1328,67 1335,67 '
         f'H{x1} V126 H{BEZEL[0]} Z" fill="{TEAL}"/>')
    if M["kana"]:
        for x, ch in ((1404, "統"), (1524, "計")):
            kit.label(x, 98, ch, 45, "#4a4745", family="jp", stroke=2.4)
        return
    x0, y0, w, gap = 1352, 81, 17, 9
    shapes = {"S": "M17,0 H4 Q0,0 0,4 V12 Q0,16 4,16 H13 Q17,16 17,20 V29 Q17,33 13,33 H0", "T": "M-1,0 H18 M8.5,0 V33",
              "A": "M0,33 V4 Q0,0 4,0 H13 Q17,0 17,4 V33 M0,20 H17", "I": "M0,0 V33",
              "C": "M17,0 H4 Q0,0 0,4 V29 Q0,33 4,33 H17"}
    x = 0
    for ch in "STATISTICS":
        kit.path(shapes[ch], "#33302c", 7, at=(x0 + x, y0))
        x += (0 if ch == "I" else w) + gap


def display(M, g, state):
    layer("display")
    x0, y0, x1, y1 = RIM
    kit.rect((x0 + 4, y0 + 6, x1 + 4, y1 + 5), rx=9, fill="#000", fill_opacity="0.3", filter="url(#soft)")
    kit.rect(RIM, rx=9, fill="url(#rimGrad)", stroke="#74787c", stroke_width="1.2")
    kit.rect(BEZEL, rx=3, fill="url(#bezelGrad)")
    bx0, by0, bx1, by1 = BEZEL
    if M["ribs"]:
        kit.rect(BEZEL, rx=3, fill="url(#ribs)")
        kit.rect((396, 66, 784, 119), fill="url(#bezelGrad)")
        kit.rect((1004, 410, 1452, 428), fill="url(#bezelGrad)")
    kit.rect((bx0, by0, bx1, by0 + 14), fill="#000", fill_opacity="0.4")
    kit.rect((bx0, by1 - 16, bx1, by1), fill="#000", fill_opacity="0.25")
    kit.rect((bx0, by1 - 15, bx1, by1 - 10), fill="#ffffff", fill_opacity="0.28")
    if M["stat"]:
        statistics(M)
    if not realname.draw(WHITE, at=(410, 97 if not M["frames"] else 93)):
        kit.label(410, 97 if not M["frames"] else 93, M["name"], 40, WHITE, family="geo", width=352, anchor="start")
    kit.label(1444, 420, "MEMORY SAFE GUARD / AUTO POWER OFF", 13, WHITE, width=430, anchor="end", stroke=0.4)
    # the window: a bevelled recess, lit from above, the mask with its print, the glass
    a0, b0, a1, b1 = RECESS
    m0, n0, m1, n1 = MASK
    kit.rect(RECESS, rx=5, fill="#15100d", stroke=M["bevel"], stroke_width="1.6")
    emit(f'<path d="M{a0 + 3},{b0 + 3} H{a1 - 3} L{m1},{n0} H{m0} Z" fill="{M["bevel"]}"/>')
    emit(f'<path d="M{a1 - 3},{b0 + 3} V{b1 - 3} L{m1},{n1} V{n0} Z" fill="{M["bevel"]}" fill-opacity="0.35"/>')
    kit.rect(MASK, fill="url(#maskGrad)")
    x0, y0, x1, y1 = WINDOW
    G, black = GLASSES[M["glass"]], "#121212"
    foot, c0, c1 = 354, 359.5, 376
    ticks = {n: x + 1 for n, x in G["bars"].items() if n in G["captions"]}
    for t, (a, b) in G["captions"].items():
        ink_text(a, b, c0, c1, t, black, 400)
        kit.rect((ticks[t] - 1.9, y1, ticks[t] + 1.9, foot), fill=black)
    a, b = G["basic"]
    kit.rect((a, 354, b, 380.5), fill=black)
    ink_text(a + 5, b - 5, c0, c1, "BASIC", "#aeb8b8", 400)
    kit.rect((ticks["RUN"] - 1.9, foot - 1, a + 2, foot + 2), fill=black)
    kit.rect((x0 - 4, y0 - 3, x1 + 3, y1 + 4), rx=6, fill="#1a1f1c")
    kit.glass(g, state)
    end()


# ---------------------------------------------------------------- the picture
def draw(model, state):
    M = MODELS[model]
    G = GLASSES[M["glass"]]
    g = kit.Glass(box=WINDOW, colours=_COLOURS, marks=_marks(G["top_y"], G["top"], G["bars"], G["bar_y"]), **G["glass"])
    ribs = (f'<pattern id="ribs" width="40" height="12.3" patternUnits="userSpaceOnUse"><rect width="40" height="5.6" '
            f'fill="{M["ribs"]}"/></pattern>') if M["ribs"] else ""
    kit.defs(g, bezel=M["bezel"], japanese=KANJI, extra=ribs + "\n"
             + kit.gradient("rimGrad", ("#e9edf0", "#b9bec2", "#dfe3e6"), (0, 0, 1, 0)) + "\n"
             + kit.gradient("maskGrad", (M["mask"][0], M["mask"][1], M["mask"][0]), (0, 0, 1, 0.2)))
    kit.plate(PLATE, M["plate"], radius=34, areas=areas(M), foot=7)
    lines(M)
    text(M)
    display(M, g, state)
    kit.slide_switch(POWER, state.switch.get("power", "on"))
    keys(M)
    return kit.Plate(size=(W, H), glass=g, switches=[POWER])


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
