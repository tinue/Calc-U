#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1100 faceplate, and of its sisters EL-6300 and PA-500.

The PC-1100 is an organizer with BASIC in a wallet, drawn opened: above the calculator with its glass of two lines of 16
characters, below in the wallet's flap a membrane keyboard. The EL-6300 is the same machine under another name, its
BASIC field marked COMP. The Japanese PA-500 has other keys: function keys under signs, a row of blank keys A to D, and
on its flap an alphabet in the order of the letters beside a block of keys for kana typed in Roman letters.

Geometry: in the pixels of the flat scans of a PC-1100 and a PA-500, 570 x 640, scaled to a canvas 2592 wide; the
scans' slight shear is taken out, the keys lie on exact grids. The calculator's half is the same part on both. The glass: the
characters' pitch from both scans' lit text, the dots of a cell and the row of indicators from photos of a PC-1100
taken from near, on which the unlit ones show as well.

Layers (bottom to top):
  case          (empty)
  body          the calculator's front (a group of the kit's plate)
  lighting      its shading and edge
  shell         the wallet's flap with the keyboard's foil, the hinge's rims, the connector's bulge
  panels        the grounds of the keys, the memo panel, the coloured fields of the switches, IN and OUT
  print-text    printed labels
  display       bezel, window, LCD background, dots, indicators (off unless lit)
  switch-*      the slide switches: the operation mode and POWER
  keys          the calculator's keys and the flap's; data-x/y/w/h = the key, of the angled SHIFT and ENTER the
                part with the legend

Usage: build_svg_1100.py [--model 1100|el6300|pa500] [--text 'line 1|line 2'] [--cursor ROW,COL]
                         [--segments TEL,SML | all] [--switch mode=cal-run|pro|write|read] [--switch power=on|off]
                         [--segments-art] [--list] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json (platekit.py: run). Without --text, --cursor and
--segments the LCD is off: the faceplate.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from svgkit import FONT_SANS, emit, end, layer  # noqa: E402

KANJI = "ュジペ書込呼出計算電源入切停止印力残量修正記号削除挿円年月日小文〒"

K = 2592 / 570              # canvas units to a pixel of the scans
W, H = 2592, 2910

# ---------------------------------------------------------------- models
MODELS = {"1100": dict(
    name="Calc-U-1100", japanese=False, basic="BASIC",
    plate="#1d1a1f", ground="#312d34", memo="#38343c", flap="#322e36", flap_light="#443f49", foil="#26222a",
    bezel=("#7a7572", "#6d6864", "#5c5753"), field="#c1935a", power="#5d78d6", rim="#c9c6cc",
    cap=("#2b282d", "#454148", "#121013", "#efece6"), tile=("#dfd9d4", "#f2eeea", "#a39c98", "#2c2830"), band="#c9c3be",
    blue="#5f7ad8")}
MODELS["el6300"] = dict(MODELS["1100"], name="Calc-U-6300", basic="COMP")
MODELS["pa500"] = dict(
    MODELS["1100"], name="Calc-U-500", japanese=True,
    plate="#0d0e0e", ground="#292b2a", memo="#2e3336", flap="#17181a", flap_light="#33363a", foil="#17191a",
    bezel=("#6b6b61", "#5f6057", "#54554d"), power="#7bb9ab", rim="#f1f1ee",
    cap=("#242524", "#3d3e3d", "#0f100f", "#efece6"), tile=("#b5b3ac", "#cbc9c2", "#7c7a74", "#1f1f1f"), band="#62a0a5",
    blue="#6684c4")
M = MODELS["1100"]          # the model being drawn: draw()

WHITE = "#efece6"
# C-CE; the other keys: MODELS. Face, light edge, gap, legend
RED = ("#e9505a", "#f47b80", "#7c1f26", "#ffffff")

# ---------------------------------------------------------------- geometry (scan pixels)
FRONT = (6.5, 2, 565.5, 291.5)
GLASS = (52, 59, 308.5, 117)
CHAR_P, DOT_P, LINE_P = 15.22, (2.4, 2.7), 22.4
TEXT = (60.2, 73.2)
KEY_X, KEY_P, KEY_W = 360.6, 49.8, 32.8
DIGIT_Y = [125.6 + 40.4 * r for r in range(4)]
DIGIT_H, SMALL_H = 23.4, 18.8
MEMO_X, MEMO_Y, MEMO_W, MEMO_H = [41.6 + 49.8 * c for c in range(4)], (181.4, 232), 32.4, 22


def u(*v):
    """Scan pixels to canvas units."""
    return tuple(x * K for x in v)


def box(x, y, w, h):
    return u(x, y, x + w, y + h)


def line(points, colour, width, **kw):
    kit.path("M" + " L".join(f"{x * K:.2f},{y * K:.2f}" for x, y in points), colour, width, **kw)


def text(x, y, s, cap, colour, **kw):
    if "width" in kw:
        kw["width"] *= K
    kit.label(x * K, y * K, s, cap * K, colour, **kw)


def spot(x, y, r, colour):
    emit(f'<circle cx="{x * K:.2f}" cy="{y * K:.2f}" r="{r * K:.2f}" fill="{colour}"/>')


def triangle(x, y, to, w, h, colour):
    s = {"left": -1, "right": 1}[to]
    kit.path(f"M{-s * w / 2:.2f},{-h / 2:.2f} L{s * w / 2:.2f},0 L{-s * w / 2:.2f},{h / 2:.2f} Z", None, fill=colour,
             at=(x * K, y * K), scale=round(K, 4))


def chevron(x, y, to, w, h, colour, width):
    s = {"up": -1, "down": 1}[to]
    line([(x - w / 2, y - s * h / 2), (x, y + s * h / 2), (x + w / 2, y - s * h / 2)], colour, width)


# ---------------------------------------------------------------- the glass
def make_glass():
    yc = 65.4

    def word(x0, x1):
        return kit.Mark(u(x0, yc - 2.9, x1, yc + 2.9), weight=400)

    def sign(x0, x1, **kw):
        return kit.Mark(u(x0, yc - 3.7, x1, yc + 3.7), "inverted", **kw)
    arrow = "M100,50 L62,22 V42 H0 V58 H62 V78 Z"
    back = "M0,50 L38,22 V42 H100 V58 H38 V78 Z"
    marks = {"LEFT": kit.Mark(u(61.4, yc - 4, 76.6, yc + 4), "path", d=back),
             "TEL": sign(86.9, 102.6), "SCDL": sign(105, 127.7), "NOTE": sign(140.1, 162.6),
             "SHIFT": word(171.4, 195), "SML": word(208.6, 226.8), "BUSY": word(229.2, 252), "M": word(254.4, 260.8),
             "E": word(272.2, 276.8), "RIGHT": kit.Mark(u(283.4, yc - 4, 298.6, yc + 4), "path", d=arrow)}
    return kit.Glass(u(*GLASS), u(*TEXT), u(*DOT_P), (0.9 * DOT_P[0] * K, 0.9 * DOT_P[1] * K), 16, 2,
                     cell_pitch=u(CHAR_P, LINE_P), marks=marks)


# ---------------------------------------------------------------- the body
def shell():
    layer("shell")
    # the wallet's flap: the hinge's fold, narrower than the board, then the board with the foil
    flap = "M14,293 H561 Q565,296 564.5,305 V336 Q568.5,340 568.5,352 V628 Q568.5,638 558,638 H13 Q3,638 3,628 V352 " \
           "Q3,340 7,336 V305 Q6.5,296 14,293 Z"
    kit.path(flap, None, fill="url(#flapGrad)", scale=round(K, 4), filter="url(#leather)")
    kit.path("M14,293 H561 Q565,296 564.5,305 V336 H7 V305 Q6.5,296 14,293 Z", None, fill="url(#foldGrad)", scale=round(K, 4))
    line([(8, 346), (563, 346)], "#ffffff", 5, stroke_opacity=0.08)
    line([(9, 632), (562, 632)], "#ffffff", 6, stroke_opacity=0.07)
    # the foil in its frame
    kit.rect(u(23.8, 356.4, 547.6, 616), rx=22, fill="#000000", fill_opacity=0.55)
    kit.rect(u(26.6, 359.4, 545, 613.6), rx=12, fill=M["foil"])
    kit.rect(u(23.8, 356.4, 547.6, 616), rx=22, fill="none", stroke="#ffffff", stroke_opacity=0.13, stroke_width=2.5)
    end()


def connector():
    """The 11-pin connector's bulge at the left, behind the front."""
    kit.rect(u(1, 98, 12, 260.5), rx=8, fill="#0b0a0c")
    kit.rect(u(1, 98, 2.4, 260.5), rx=4, fill="#4a464e")


def panels():
    layer("panels")
    x0, y0, x1, y1 = FRONT
    for y, o in ((y0 + 1.5, 1), (y1 - 3.4, 1)):
        line([(x0 + 3, y), (x1 - 3, y)], M["rim"], 6, stroke_opacity=o)
        line([(x0 + 3, y + 1.6), (x1 - 3, y + 1.6)], "#000000", 4, stroke_opacity=0.6)
    # the ground of the keys: the right column and the step under ENTER; the glossy rest stays the plate
    kit.path("M344,6 H554.6 V286 H250.4 V232 H344 Z", None, fill=M["ground"], scale=round(K, 4))
    for y in (44.2, 118.6):
        line([(344, y), (554.6, y)], "#0d0c0e", 4)
        line([(344, y + 0.9), (554.6, y + 0.9)], "#ffffff", 2, stroke_opacity=0.1)
    # the memo panel in its groove, its right edge bulging
    edge = "M{0},{1} H{2} V{3} Q{4},{5} {4},{6} Q{4},{7} {2},{8} V{9} H{0} Z"
    kit.path(edge.format(23.5, 155.8, 237.8, 175.5, 248, 195, 212, 229, 248.5, 272), "#4a474c", 0.6, fill="#111012",
             scale=round(K, 4))
    kit.path(edge.format(29, 159.4, 234.8, 176.6, 245, 196, 212, 228, 247, 267), None, fill=M["memo"], scale=round(K, 4))
    # the switches' fields
    kit.rect(u(345.6, 21, 460.7, 40.7), fill=M["field"])
    line([(403.2, 34), (403.2, 41)], M["ground"], 11)
    kit.rect(u(464.4, 21, 542.6, 40.7), fill=M["power"])
    # IN and OUT: recessed buttons
    for x in (277, 326.6):
        for r, c in ((6.7, "#3d3a40"), (5.9, "#121113"), (3.6, "#3a373c"), (2.7, "#1b191c"), (1.2, "#5a565c")):
            spot(x, 171.2, r, c)
    end()


def labels():
    jp = M["japanese"]
    layer("print-text")
    gold, blue = M["field"], M["power"]
    # the operation mode's positions: memo WRITE and READ, CAL·RUN and PRO of BASIC
    for a, b, c in ((347.6, 384.6, 384.6), (457.6, 421.6, 421.6)):
        line([(a, 16), (b, 16), (b, 20.6)], gold, 5)
        line([(b, 15.6), (c, 20.6)], gold, 9)
    for x in (396.8, 409.2):
        line([(x, 15.6), (x, 20.6)], gold, 9)
    if jp:
        for x, s in ((357.6, "書込"), (392.4, "呼出"), (415.2, "計算"), (450.4, "書込")):
            text(x, 9.8, s, 7.6, gold, family="jp")
        text(359.4, 31, "メモ", 10.4, "#2a2118", family="jp")
        text(480.6, 31, "電源", 10.4, "#14302b", family="jp")
        text(511.8, 9.6, "切", 7.4, blue, family="jp")
        text(524.4, 9.6, "入", 7.4, blue, family="jp")
        text(477.4, 50.2, "入", 8.4, WHITE, family="jp")
        text(276, 157.8, "入力", 8.8, WHITE, family="jp")
        text(326.4, 157.8, "出力", 8.8, WHITE, family="jp")
        text(205.4, 172.6, "メモリー", 7.6, "#8b8985", family="jp")
        memo_signs()
        for x, s in zip(MEMO_X, "ABCD"):
            text(x + 11.6 if s == "A" else x + 12.4, 223.6, s, 7.6, "#8b8985", weight=400)
    else:
        for x, s, w in ((358.7, "WRITE", 21.4), (391.7, "READ", 17.4), (418.6, "CAL·RUN", 30), (451.5, "PRO", 13)):
            text(x, 10, s, 6.5, gold, family="cond", width=w)
        text(361, 30.6, "MEMO", 7, "#33261a", family="cond", width=24)
        text(480.6, 30.6, "POWER", 7, "#1a2452", family="cond", width=28)
        text(506, 10, "OFF", 6.5, blue, family="cond", width=11.6)
        text(524, 10, "ON", 6.5, blue, family="cond", width=8.4)
        text(476, 49.2, "ON", 6.6, WHITE, weight=700, width=12)
        text(277, 156.4, "IN", 6, WHITE, weight=700, width=7.6)
        text(326.4, 156.4, "OUT", 6, WHITE, weight=700, width=16.8)
        text(475.8, 82.7, "MEMORY", 6, M["power"], width=38, stroke=1)
        for a, b in ((409, 454.4), (497, 543)):
            line([(a, 82.6), (b, 82.6)], M["power"], 5)
        text(107.6, 171.6, "MEMO", 5.8, "#94877a", width=26.6)
        line([(58, 179.4), (58, 171.6), (92, 171.6)], "#94877a", 3)
        line([(123.4, 171.6), (158, 171.6), (158, 179.4)], "#94877a", 3)
        line([(107.8, 176.4), (107.8, 179.6)], "#94877a", 3)
    text(445, 30.6, M["basic"], 7, "#33261a", family="cond", width=23.8)
    for x in (511.6, 524):
        spot(x, 15.6, 1.1, blue)
    end()


def memo_signs():
    """The signs over the PA-500's TEL, schedule and memo keys: a telephone, a book, a pencil."""
    c, k = "#8b8985", round(K, 4)
    kit.path("M45,173 Q45,167.4 54,167.2 Q63,167.4 63,173 L58.4,173.6 Q58.6,170.6 57,170.6 H51 Q49.4,170.6 49.6,173.6 Z",
             None, fill=c, scale=k)
    kit.path("M51.4,171.8 H56.6 Q57.4,174.6 60.6,178.8 H47.4 Q50.6,174.6 51.4,171.8 Z", None, fill=c, scale=k)
    spot(54, 175.4, 1.7, M["memo"])
    kit.path("M97.6,166.6 V177.8 Q101,176.6 103.8,179.4 Q107,177.2 110.8,178.6 V167.2 Q107,165.8 103.8,168 Q101,165.6 97.6,166.6 "
             "M103.8,168 V179.4", c, 0.9, scale=k)
    for y in (170, 172.6, 175.2):
        kit.path(f"M99.2,{y - .6} L102.4,{y + .6} M105.2,{y + .8} L109.4,{y}", c, 0.8, scale=k)
    kit.path("M143.4,172.8 L149.4,168 H163.8 V177.6 H149.4 Z M149.4,168 V177.6 M152,171.2 H163.8 M152,174.4 H163.8", c, 0.9,
             scale=k)
    kit.path("M143.4,172.8 L146,170.8 V174.8 Z", None, fill=c, scale=k)


def display(g, st):
    layer("display")
    x0, y0, x1, y1 = u(21.5, 8, 337.6, 143)
    kit.rect((x0 - 5, y0 - 3, x1 + 5, y1 + 8), rx=14, fill="#000000", fill_opacity=0.8)
    kit.rect((x0, y0, x1, y1), rx=12, fill="url(#bezelGrad)", stroke="#8e8984", stroke_width=2.5)
    kit.rect((x0, y0, x1, y0 + 5 * K), rx=12, fill="#2c292c", fill_opacity=0.75)
    line([(24, 14.4), (335, 14.4)], "#ffffff", 3, stroke_opacity=0.35)
    line([(24, 141.6), (335, 141.6)], "#e8e2e0", 4, stroke_opacity=0.45)
    line([(22, 39.4), (337, 39.4)], "#f4f1ec", 6.5)
    # the window: a deep black frame with a grey one around the glass
    kit.rect(u(36.4, 46, 320.9, 128), rx=8, fill="#0c0a0e")
    line([(41, 124.8), (316.4, 124.8)], "#b9b6bd", 3, stroke_opacity=0.8)
    kit.rect(u(43.6, 54, 314.2, 122.4), rx=5, fill="url(#innerGrad)")
    kit.rect(u(50.6, 57.6, 309.8, 117.6), rx=8, fill="#1f2024")
    if not realname.draw("#ffffff", at=(36.2 * K, 29.4 * K)):
        kit.label(36.2 * K, 29.4 * K, M["name"], 10.6 * K, "#ffffff", family="geo", anchor="start", stretch=1.1)
    if M["japanese"]:
        text(277, 28.8, "POCKET DB", 13, "#9a8559", family="sans", width=86.6)
    text(256.8, 137.1, "MEMORY SAFE GUARD / AUTO POWER OFF", 4.5, "#ffffff", width=126.6, stroke=0.8)
    kit.glass(g, st, shadow=20)
    end()


# ---------------------------------------------------------------- the calculator's keys
def cap(ident, x, y, w, h, legend, scheme=None):
    """A low key of the black front: a dark gap, the face with a light upper edge."""
    x0, y0, x1, y1 = box(x, y, w, h)
    face, light, gap, ink = scheme or M["cap"]
    emit(f'<g id="key-{ident}" class="key" data-x="{x0:.1f}" data-y="{y0:.1f}" data-w="{x1 - x0:.1f}" data-h="{y1 - y0:.1f}">')
    kit.rect((x0, y0, x1, y1), rx=9, fill="#080709")
    kit.rect((x0, y0, x1, y1), rx=9, fill="none", stroke="#ffffff", stroke_opacity=0.1, stroke_width=2)
    kit.rect((x0 + 8, y0 + 8, x1 - 8, y1 - 10), rx=5, fill=gap)
    kit.rect((x0 + 8, y0 + 7, x1 - 8, y1 - 14), rx=5, fill=light)
    kit.rect((x0 + 9, y0 + 9.5, x1 - 9, y1 - 14), rx=5, fill=face)
    legend(x + w / 2, y + h / 2 - 0.5, ink)
    emit("</g>")


def sign(name, size, dx=0, dy=0):
    return lambda x, y, ink: kit.sign(name, (x + dx) * K, (y + dy) * K, size * K, ink)


def both(*legends):
    return lambda x, y, ink: [f(x, y, ink) for f in legends]


def word(s, cap_, **kw):
    return lambda x, y, ink: text(x, y, s, cap_, ink, **kw)


def calculator_keys():
    jp = M["japanese"]
    cx = [KEY_X + KEY_P * c for c in range(4)]
    cond = dict(family="cond", weight=700)
    # BRK, C-CE and the row under them
    cap("brk", cx[2], 54.8, KEY_W, SMALL_H,
        word("停止", 9.6, family="jp", stroke=1.2) if jp else word("BRK", 7.6, width=17.6, **cond))
    cap("cce", cx[3], 54.8, KEY_W, SMALL_H, word("C·CE", 7.4, width=22, **cond), RED)
    if jp:
        row = [("print", word("印字", 10.4, family="jp", stroke=1.2)),
               ("right-panel", lambda x, y, ink: triangle(x, y, "right", 11.4, 9, ink)),
               ("up-panel", lambda x, y, ink: chevron(x, y, "up", 23.6, 5, ink, 5)),
               ("srch", both(search_jp, lambda x, y, ink: chevron(x, y + 4.4, "down", 23.4, 4.6, ink, 5)))]
    else:
        row = [("pct", word("%", 7.6, weight=700, width=10.6)), ("rcm", word("R·CM", 7.8, width=23.6, **cond)),
               ("mminus", both(word_left("M", -5.6), sign("minus", 8.6, 5.2))),
               ("mplus", both(word_left("M", -5.6), sign("plus", 8.6, 5.2)))]
    for x, (n, f) in zip(cx, row):
        cap(n, x, 88, KEY_W, SMALL_H, f)
    for r, digits in enumerate(("789", "456", "123")):
        for c, d in enumerate(digits):
            cap(d, cx[c], DIGIT_Y[r], KEY_W, DIGIT_H, word(d, 10.8, weight=700, stretch=1.22))
    cap("div", cx[3], DIGIT_Y[0], KEY_W, DIGIT_H, both(sign("div", 12.6, -4.4), sign("slash", 6.6, 9, 2.6)))
    cap("mul", cx[3], DIGIT_Y[1], KEY_W, DIGIT_H, both(sign("times", 12.8, -4.6), sign("ast", 6.6, 8.2, 2)))
    cap("minus", cx[3], DIGIT_Y[2], KEY_W, DIGIT_H, sign("minus", 12.8))
    cap("0", cx[0], DIGIT_Y[3], KEY_W, DIGIT_H, word("0", 10.8, weight=700, stretch=1.22))
    cap("dot", cx[1], DIGIT_Y[3], KEY_W, DIGIT_H, sign("dot", 17))
    cap("eq", cx[2], DIGIT_Y[3], KEY_W, DIGIT_H, sign("eq", 13))
    cap("plus", cx[3], DIGIT_Y[3], KEY_W, DIGIT_H, sign("plus", 13))
    cap("enter", 260.8, DIGIT_Y[3], 83, DIGIT_H, both(word_at("入", -12), word_at("力", 12)) if jp else
        word("ENTER", 11, width=42.4, **cond))
    memo_keys(jp, cond)


def word_left(s, dx):
    return lambda x, y, ink: text(x + dx, y, s, 7.6, ink, family="sans", weight=700)


def word_at(s, dx, size=14):
    return lambda x, y, ink: text(x + dx, y, s, size, ink, family="jp", stroke=1.4)


def search_jp(x, y, ink):
    text(x, y - 2.6, "サーチ", 7, ink, family="jp", width=17.4, stroke=1.4)


def memo_keys(jp, cond):
    if jp:
        def schedule(x, y, ink):
            text(x - 5.8, y - 4.6, "スケ", 8, ink, family="jp", width=11, stroke=1.2)
            text(x, y + 4.4, "ジュール", 8, ink, family="jp", width=24.4, stroke=1.2)
        rows = [[("tel", word("TEL", 12, width=23)), ("scdl", schedule), ("note", word("メモ", 12, family="jp", stroke=1.4)),
                 ("m-ck", word("残量", 11.8, family="jp", stroke=1.6))],
                [(f"fn-{c}", lambda x, y, ink: None) for c in "abcd"]]
    else:
        def search(x, y, ink):
            text(x, y - 3.4, "SRCH", 7.8, ink, width=22.4, **cond)
            chevron(x, y + 5, "down", 24, 5.6, ink, 5)
        rows = [[("tel", word("TEL", 8.4, width=16.6, **cond)), ("scdl", word("SCDL", 8.4, width=22, **cond)),
                 ("note", word("NOTE", 8.4, width=21.6, **cond)), ("print", word("PRINT", 8.4, width=24, **cond))],
                [("m-ck", word("M·CK", 8.4, width=22.4, **cond)),
                 ("up-panel", lambda x, y, ink: chevron(x, y, "up", 25, 7, ink, 5)), ("srch", search),
                 ("right-panel", lambda x, y, ink: triangle(x, y, "right", 11.8, 9.6, ink))]]
    for y, row in zip(MEMO_Y, rows):
        for x, (n, f) in zip(MEMO_X, row):
            cap(n, x, y, MEMO_W, MEMO_H, f)


# ---------------------------------------------------------------- the flap's keys
def tile(ident, x, y, w, h, legend, face=None, band=None, shape=None):
    """A printed key of the foil: a metallic field with a light upper edge. `band` a tinted strip (its inset, its
    height) at the top for the sign with SHIFT; `shape` an outline in scan pixels in place of the rectangle."""
    top, light, dark, ink = M["tile"]
    x0, y0, x1, y1 = box(x, y, w, h)
    emit(f'<g id="key-{ident}" class="key" data-x="{x0:.1f}" data-y="{y0:.1f}" data-w="{x1 - x0:.1f}" data-h="{y1 - y0:.1f}">')
    d = shape or f"M{x},{y} h{w} v{h} h-{w} Z"
    k = round(K, 4)
    kit.path(d, None, fill=face or top, scale=k)
    if not face:
        kit.path(d, None, fill="url(#tileGrad)", scale=k)
    if band:
        i, bh = band
        kit.rect(box(x + i, y + i, w - 2 * i, bh), fill=M["band"])
    kit.path(d, dark, 0.4, scale=k)
    if not shape:
        line([(x + 0.3, y + 0.5), (x + w - 0.3, y + 0.5)], light, 4)
    legend(x + w / 2, y + h / 2, ink)
    emit("</g>")


SHIFTED = dict(zip("qwertyuiopas", ["!", "#", "$", "%", "&", "?", "(", ")", "<", ">", "^", "@"]))


def small_sign(s, x, y, ink, cap_=5.4, **kw):
    """The sign in a key's band."""
    if s in "<>":
        kit.sign({"<": "lt", ">": "gt"}[s], x * K, y * K, 7 * K, ink)
    elif s == "^":
        chevron(x, y, "up", 12, 6, ink, 4.5)
    elif s in ":;":
        spot(x, y - 2.4, 0.95, ink)
        spot(x, y + 2, 0.95, ink)
        if s == ";":
            comma(x, y + 2, 0.95, ink)
    elif s == ",":
        comma(x, y - 0.6, 1.5, ink)
    elif s == '"':
        quotes(x, y, 1.6, ink)
    else:
        text(x, y, s, cap_, ink, **kw)


def comma(x, y, r, ink):
    spot(x, y, r, ink)
    kit.path("M1,-0.2 C1.1,1.4 0,2.6 -1,3 L-1.3,2.3 C-0.4,1.8 0,1 0,0 Z", None, fill=ink, at=(x * K, y * K),
             scale=round(r * K, 3))


def quotes(x, y, r, ink):
    """Two upright strokes narrowing to their foot."""
    for d in (-1.35, 1.35):
        kit.path("M-0.6,-1.6 H0.6 L0.25,1.6 H-0.25 Z", None, fill=ink, at=((x + d * r) * K, y * K), scale=round(r * K, 3))


def return_arrow(x, y, ink, s=1.0):
    line([(x + 11 * s, y - 7 * s), (x + 11 * s, y + 4 * s), (x - 7 * s, y + 4 * s)], ink, 7.5 * s)
    kit.path("M-13,4 L-5,0.4 V7.6 Z", None, fill=ink, at=(x * K, y * K), scale=round(s * K, 3))


def cursor_legends(w=36, h=12):
    return {"left": lambda x, y, ink: triangle(x, y, "left", 16, 14, ink),
            "right": lambda x, y, ink: triangle(x, y, "right", 16, 14, ink),
            "up": lambda x, y, ink: chevron(x, y, "up", w, h, ink, 5),
            "down": lambda x, y, ink: chevron(x, y, "down", w, h, ink, 5)}


def flap_1100():
    legends = cursor_legends()
    tile("small", 33.2, 365.4, 98.2, 32.6, word("SMALL", 14.6, width=62), M["blue"])
    for i, n in enumerate(("del", "ins", "left", "right", "up", "down")):
        f = word(n.upper(), 14.6, width={"del": 33, "ins": 27}[n]) if n in ("del", "ins") else legends[n]
        tile(n, 186.6 + 59.7 * i, 365.4, 55.4, 32.6, f)
    line([(33, 404.4), (541, 404.4)], M["blue"], 13)

    def letter(ch, x, y, w=47, h=45.6):
        def legend(cx, cy, ink_):
            shifted = SHIFTED.get(ch)
            text(cx + 0.4, y + (30.4 if shifted else 22.8), ch.upper(), 16.4, ink_)
            if shifted:
                small_sign(shifted, cx, y + 8.2, ink_, 7, stroke=1.4)
        tile(ch, x, y, w, h, legend, band=(0.6, 14) if ch in SHIFTED else None)
    for c, ch in enumerate("qwertyuiop"):
        letter(ch, 32 + 51.3 * c, 411)
    for c, ch in enumerate("asdfghjkl"):
        letter(ch, 71 + 51.4 * c, 462, 59 if ch == "l" else 47)
    for c, ch in enumerate("zxcvbnm"):
        letter(ch, 109.6 + 51.5 * c, 511.8)
    # SHIFT and ENTER reach into the row above
    tile("shift", 31.4, 512.8, 71.6, 44.4, lambda x, y, i: text(67.6, 534.6, "SHIFT", 14.6, i, width=47.6),
         shape="M31.4,462.8 H64.6 V512.8 H103 V557.2 H31.4 Z")
    for c, (n, s) in enumerate((("colon", ":"), ("semicolon", ";"), ("comma", ","), ("quote", '"'))):
        def legend(cx, cy, i, s=s):
            if s in ":;":
                spot(cx, cy - 8, 2.4, i)
                spot(cx, cy + 8, 2.4, i)
                if s == ";":
                    comma(cx, cy + 8, 2.4, i)
            elif s == ",":
                comma(cx, cy - 2, 2.6, i)
            else:
                quotes(cx, cy, 3, i)
        tile(n, 31 + 51.7 * c, 563.8, 47, 43.4, legend)
    tile("spc", 239.6, 562, 151, 45.2, word("SPACE", 15.4, width=52))
    tile("return", 395.4, 563.4, 47.2, 43.8, lambda x, y, i: return_arrow(x, y, i))
    tile("enter-flap", 447.2, 563.4, 95.2, 43.8, word("ENTER", 15.4, width=54.6),
         shape="M471.8,514.2 H542.2 V607.2 H447.2 V562 H471.8 Z")


# The PA-500's letters with 記号 (symbol)
SYMBOLS = dict(zip("abcdefg" "opqrstu" "vwxy", ["〒", "¥", "円", ",", ":", "(", ")", ";", '"', "#", "$", "?", "<", ">",
                                               "^", "年", "月", "日"]))


def flap_pa500():
    tile_ink = M["tile"][3]
    blue = M["blue"]
    legends = cursor_legends(31, 15)
    # the headings: 修正 (correct) over the cursor keys, Roman letters -> kana over the block at the right
    kit.rect(u(180.6, 368.3, 347.6, 390.8), fill=M["tile"][0])
    kit.rect(u(100.6, 368.3, 180.6, 390.8), fill=blue)
    kit.rect(u(356.2, 368.3, 544, 390.8), fill=blue)
    for s, x in (("修", 129.4), ("正", 151.4)):
        text(x, 379.8, s, 11, tile_ink, family="jp", stroke=1.2)
    text(414.6, 380.4, "ローマ字", 11, tile_ink, family="jp", stroke=1.2, width=44.6)
    line([(443.6, 379.8), (453, 379.8)], tile_ink, 6)
    triangle(455, 379.8, "right", 7, 6, tile_ink)
    text(486.6, 380.4, "カナ変換", 11, tile_ink, family="jp", stroke=1.2, width=45)
    tile("symbol", 28.6, 395.6, 41.6, 39.6, word("記号", 12.6, family="jp", stroke=1.4), M["band"])
    for i, n in enumerate(("del", "ins", "left", "right", "up", "down")):
        f = word({"del": "削除", "ins": "挿入"}[n], 13, family="jp", stroke=1.2) if n in ("del", "ins") else legends[n]
        tile(n, 100.4 + 42 * i, 395.6, 37.2, 35, f)

    def letter(ch, x, y):
        def legend(cx, cy, i):
            s = SYMBOLS.get(ch)
            text(cx, y + (28.4 if s else 20.4), ch.upper(), 12.6, i, weight=700, stretch=1.46)
            if s in ("〒", "円", "年", "月", "日"):
                text(cx, y + 8.6, s, 8.4, i, family="jp", stroke=1.2)
            elif s:
                small_sign(s, cx, y + 8.6, i, 6.6, weight=700)
        tile(ch, x, y, 42, 39.4, legend, band=(2.3, 12) if ch in SYMBOLS else None)
    for n, ch in enumerate("abcdefghijklmnopqrstuvwxyz"):
        letter(ch, 27.8 + 46.2 * (n % 7), 440 + 44.2 * (n // 7))
    tile("spc", 27.8 + 46.2 * 5, 440 + 44.2 * 3, 88.2, 39.4, word("スペース", 13, family="jp", stroke=1, width=54))
    # the kana typed in Roman letters: consonants, vowels at the right
    x0, px, w = 356.2, 48.3, 43.6
    for r, row in enumerate(("tsk", "mhn", "wry")):
        for c, ch in enumerate(row):
            tile(f"roman-{ch}", x0 + px * c, 395 + 42.2 * r, w, 38.6, cartoon(ch))
    y = 395 + 42.2 * 3
    tile("small", x0, y, w, 38.6, word("小文字", 11.6, family="jp", stroke=1, width=33.6))

    def marks(cx, cy, i):          # dakuten, comma, handakuten
        for d in (-13.6, -10):
            line([(cx + d - 1.2, cy - 7.4), (cx + d + 1.4, cy - 3.4)], i, 7)
        comma(cx, cy + 1.6, 2, i)
        emit(f'<circle cx="{(cx + 11.4) * K:.1f}" cy="{(cy - 5) * K:.1f}" r="{2.6 * K:.1f}" fill="none" stroke="{i}" '
             f'stroke-width="5"/>')
    tile("dakuten", x0 + px, y, w, 38.6, marks)
    tile("chouon", x0 + 2 * px, y, w, 38.6, lambda cx, cy, i: line([(cx - 9.6, cy), (cx + 9.6, cy)], i, 11))
    y = 395 + 42.2 * 4
    tile("return", x0, y, w, 48, lambda cx, cy, i: return_arrow(cx, cy, i))
    tile("enter-flap", x0 + px, y, px + w, 48, both(word_at("入", -14), word_at("力", 14)))
    for r, ch in enumerate("aiueo"):
        tile(f"roman-{ch}", x0 + 3 * px, 395 + 44.25 * r, w, 39, cartoon(ch))


def cartoon(ch):
    """A fat slanted outline letter with its shadow."""
    def legend(x, y, ink):
        for d, fill, stroke, sw in ((1.6, ink, ink, 2.4), (0, M["tile"][0], ink, 2.4), (0, M["tile"][0], "none", 0)):
            emit(f'<text transform="translate({(x - 0.4 + d) * K:.1f} {(y + 0.8 * d + 7.4) * K:.1f}) skewX(-14)" '
                 f'text-anchor="middle" font-family="{FONT_SANS}" font-weight="700" font-size="{22.4 * K:.1f}" fill="{fill}" '
                 f'stroke="{stroke}" stroke-width="{sw * K:.1f}" stroke-linejoin="round">{ch.upper()}</text>')
    return legend


# ---------------------------------------------------------------- the switches
MODES, MODE_FRAME = ("write", "read", "cal-run", "pro"), (380.4, 20.4, 47.6, 16.8)
POWERS, POWER_FRAME = ("off", "on"), (505, 19.4, 24, 16)


def switches(st):
    """The slots; each slider stands under its position's tick."""
    plate = []
    for name, order, rest, frame, slider in (("mode", MODES, "cal-run", MODE_FRAME, 0.24),
                                             ("power", POWERS, "on", POWER_FRAME, 0.48)):
        plate.append(s := kit.Switch(name, tuple(round(v * K) for v in frame), order, rest))
        kit.slide_switch(s, s.at(st), vertical=False, slider=slider,
                         well="#0a090a", slot="#1c1a1d", fill="url(#knob)")
    return plate


def draw(model, st):
    global M
    M = MODELS[model]
    g = make_glass()
    kit.defs(g, bezel=M["bezel"], japanese=KANJI, extra="\n".join([
        kit.gradient("flapGrad", (M["flap"], M["flap_light"], M["flap"], M["flap"], M["flap"], M["flap"])),
        kit.gradient("foldGrad", ("#00000088", "#00000000", "#ffffff10", "#00000000", "#00000030")),
        kit.gradient("innerGrad", ("#75778a", "#666878", "#6d6f80")),
        kit.gradient("tileGrad", ("#ffffff18", "#00000012", "#ffffff14"), (0, 0, 1, 1)),
        kit.gradient("knob", ("#5b585e", "#2b292d", "#454248"), (0, 0, 1, 0)),
        '<filter id="leather" x="0" y="0" width="1" height="1" color-interpolation-filters="sRGB">'
        '<feTurbulence type="fractalNoise" baseFrequency="0.16 0.2" numOctaves="2" seed="4" result="n"/>'
        '<feColorMatrix in="n" type="matrix" values="0.4 0.4 0.2 0 0  0.4 0.4 0.2 0 0  0.4 0.4 0.2 0 0  0 0 0 0 1" result="g"/>'
        '<feComposite in="SourceGraphic" in2="g" operator="arithmetic" k2="1" k3="0.09" k4="-0.045" result="m"/>'
        '<feComposite in="m" in2="SourceGraphic" operator="in"/></filter>']))
    shell()
    connector()
    kit.plate(u(*FRONT), M["plate"], radius=20, brushed=False, edge="#000000", light="#6b6870", foot=0)
    panels()
    labels()
    display(g, st)
    plate_switches = switches(st)
    layer("keys")
    calculator_keys()
    if M["japanese"]:
        flap_pa500()
    else:
        flap_1100()
    end()
    return kit.Plate((W, H), g, plate_switches)


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
