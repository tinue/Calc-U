#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the faceplates of the PC-E500 family (CPU SC62015).

Two bodies with the same keys in the same order. The flat one: the PC-E500 (e500), the Japanese PC-E500 (e500j) and
its blue edition PC-E500-BL or PC-E500PJ (e500bl), the PC-E550 (e550, a light plate) and the PC-1480U, PC-1490U and
PC-1490UII of the Japanese universities' co-operative (1480u, 1490u, 1490uii). The later one with a hinged lid, its
corners rounded and its keys sunk in the plate: the PC-E500S (e500s), the PC-E650 (e650) and the PC-U6000 (u6000).

Geometry: in canvas units, one flat scan of 640 pixels at a scale of 4.05: of the Japanese PC-E500 for the flat body,
of the PC-E650 for the later one. The keys lie on exact grids (FLAT, HINGED). Photos of all of them but the export
PC-E500, rectified on the scans, gave the print. The glass has 240 x 32 dots, 40 x 4 characters; its grid was fitted
to the scans' lit text. The indicators and their order are those of the LCD wiring diagram in the service manuals of
the PC-E500 and PC-E500S, their places those of a scan of the PC-E550 that shows the unlit ones faintly. LOGIC, ASMBL,
TEXT and Sign of that diagram are not used by any of these machines and not drawn.

Layers (bottom to top):
  case          the lid under the plate (hinged body)
  body          the plastic plate
  lighting      its shading, its edge
  relief        the ridge, rules and recesses moulded into the plate
  print-text    printed labels and frames
  display       bezel with its rules and column marks, LCD background, dots, indicators (off unless lit)
  keys          key caps and legends; data-x/y/w/h = the cap (ENTER: the box around its L)

Usage: build_svg_e500.py [--model e500|e500j|e500bl|e550|1480u|1490u|1490uii|e500s|e650|u6000] [--list]
                         [--text 'line 1|line 2'] [--cursor ROW,COL] [--segments RUN,DE,G | all] [--segments-art]
                         [--keep-svg] [--no-png] -o out.svg
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from svgkit import emit, end, layer  # noqa: E402

KANJI = "電卓行列統計小文字ェグジ¦"   # beyond svgkit.JAPANESE

# ---------------------------------------------------------------- the two bodies
# Key rows: first cap's left edge, pitch, width, top, height. Others: x, width.
FLAT = dict(
    size=(2592, 1276),
    pf=(254, 259.4, 217, 678, 62), q=(253, 129.6, 92, 790, 66), a=(286, 129.6, 92, 907, 66),
    z=(350, 129.6, 92, 1024, 66), bottom=(1140, 66),
    left=(94, 86), off=(91, 91), on=(222, 90), shift=(95, 117), ctrl=(321, 120), caps=(483, 90), kana=(612, 90),
    spc=(741, 222), down=(1002, 90), up=(1131, 90), back=(1261, 90), forward=(1391, 90),
    right=(1552, 89), rcl=(1520, 121), enter=(1520, 1544, 1641),
    fn=(1723, 137.4, 97, 295, 117.2, 68), num=(1722, 166.3, 122, 699, 139.6, 87),
    raised=True, scale=1.0,
    label_y=dict(pf=653, q=766, a=884, z=1001, bottom=1120, fn=(272, 389, 506), mem=(671, 811, 951), drg=1099),
    hole=(235, 937, 22), brand=(125, 64, 45), frame=(1253, 1488, 1121, 1216),
    kana_marks=dict(comma=(1360, 1073), full=(2191, 1187), dot=(2350, 1187), open=(2374, 576), close=(2510, 578)),
    bezel=(118, 217, 1647, 613), window=(250, 262, 1522, 580), marks_y=590,
    origin=(260, 346.6), pitch=(5.185, 6.73), mark_x=(879, 879, 1.0), mark_y=((284, 303), (314, 333)),
)
HINGED = dict(
    size=(2592, 1208),
    pf=(276, 261.2, 219, 645, 54), q=(273, 130.4, 92, 747, 55), a=(307, 130.4, 92, 853, 55),
    z=(374, 130.4, 92, 961, 57), bottom=(1068, 57),
    left=(113, 91), off=(112, 92), on=(242, 93), shift=(112, 122), ctrl=(346, 118), caps=(502, 92), kana=(633, 92),
    spc=(764, 223), down=(1024, 92), up=(1154, 92), back=(1284, 92), forward=(1416, 92),
    right=(1576, 92), rcl=(1546, 122), enter=(1548, 1576, 1668),
    fn=(1755, 125.6, 88, 301, 105.8, 56), num=(1757, 151.5, 107, 667, 128, 75),
    raised=False, scale=0.88,
    label_y=dict(pf=622, q=724, a=831, z=931, bottom=1043, fn=(274, 382, 488), mem=(643, 771, 898), drg=1026),
    hole=(254, 877, 22), brand=(264, 87, 41), frame=(1272, 1517, 1042, 1131),
    kana_marks=dict(comma=(1386, 997), full=(2175, 1108), dot=(2326, 1108), open=(2353, 552), close=(2478, 554)),
    bezel=(130, 215, 1675, 589), window=(248, 253, 1555, 548), marks_y=558,
    origin=(276.4, 319.8), pitch=(5.21, 6.3), mark_x=(879, 901, 1.023), mark_y=((264, 280), (291, 307)),
)

# ---------------------------------------------------------------- the colours
# A cap: face, light edge, front, legend.
WHITE = "#eeeeea"
DARK, GREY = ("#383936", "#4d4e4b", "#1b1c1a", WHITE), ("#555653", "#6b6c69", "#2b2c2a", WHITE)
PALE = ("#71706c", "#8a8984", "#3a3936", WHITE)
GREEN, RED = ("#3f8a68", "#6cb391", "#1e5a40", "#f2f4ee"), ("#d5473c", "#ee7a6c", "#8c2a22", "#fbf3ef")
YELLOW = ("#c3b07c", "#ddcd9f", "#6f6240", "#3a3424")
DUSK = ("#4f4e49", "#64635d", "#33322e", WHITE)     # the PC-U6000's grey keys
SUNK, SUNK_GREY = ("#4c4a45", "#5f5d57", "#33322e", WHITE), ("#69665e", "#7f7c74", "#45433d", WHITE)

BLACK_BODY = dict(
    body="#565753", ridge=("#666762", "#4d4e4a"), rule="#3c3d3a", light="#7c7d78", white=WHITE, shift="#b8a06a",
    teal="#62b797", blue="#7d97c6", slogan="#b09a6a", brand="#f1f1ed", bezel=("#262a28", "#1f2322", "#1a1d1c"),
    lines="#8d918e", dark=DARK, grey=GREY, fn=DARK, off=GREY, mode=GREEN, yellow=YELLOW, red=RED,
    title=("#e4e4de", "#4a4b47"), glass=("#b9c9a8", "#b0c2a4", "#a5b89a"))
HINGED_BODY = BLACK_BODY | dict(
    body="#5f5e58", ridge=("#686761", "#4d4c47"), light="#817f78", shift="#c4a85c", teal="#66c0a0", blue="#7fa6ec",
    bezel=("#2b2d2b", "#262826", "#222422"), dark=SUNK, grey=SUNK_GREY, fn=SUNK_GREY, off=SUNK_GREY,
    mode=SUNK_GREY[:3] + ("#74cda9",), yellow=SUNK_GREY[:3] + ("#d9bd6c",), red=SUNK_GREY[:3] + ("#e0605c",),
    title=("#f0efe9", "#5a5953"), glass=("#b3c7ae", "#abc1aa", "#a0b7a1"))
COOP = BLACK_BODY | dict(grey=PALE, fn=PALE, off=PALE, lines="#565a57", blue="#93aac4")

JP = dict(pf=("BASIC", "電卓", "行列", "統計", "エンジニア ソフトウェア"), japanese=True, marks=True)
UNIV = JP | dict(pf=JP["pf"][:4] + ("グラフ",), marks=False, timer=True)
WEST = dict(pf=("BASIC", "CAL", "MATRIX", "STAT", "ENG"), japanese=False)

MODELS = {
    "e500": WEST | dict(name="Calc-U-E500", at=FLAT, engineer=(1835, 2487),
                        look=BLACK_BODY | dict(off=("#5a5448", "#70695a", "#2f2b23", "#cbb888"))),
    "e500j": JP | dict(name="Calc-U-E500", at=FLAT, engineer=(1835, 2487), look=BLACK_BODY),
    "e500bl": JP | dict(name="Calc-U-E500", at=FLAT, engineer=(1835, 2487), look=BLACK_BODY | dict(
        body="#3b4b4d", ridge=("#526466", "#303f41"), rule="#263335", light="#637678", slogan="#8f7a4e",
        shift="#a58d5c", bezel=("#211d1f", "#1b1819", "#161314"), title=("#d5dad8", "#344446"),
        dark=("#2a2a2b", "#3f4041", "#121213", WHITE), grey=("#3a3b3d", "#505254", "#1c1d1e", WHITE),
        off=("#3a3b3d", "#505254", "#1c1d1e", WHITE), fn=("#2a2a2b", "#3f4041", "#121213", WHITE))),
    "e550": JP | dict(name="Calc-U-E550", at=FLAT, engineer=(1571, 2212), memory=("64KB", 2238, 2470, 57, 52),
                      look=BLACK_BODY | dict(
        body="#d4cdb8", ridge=("#e8e3d2", "#bdb6a2"), rule="#a59f8d", light="#f1eddf", white="#35322c",
        shift="#6d5a40", teal="#2c7f7a", blue="#4650a4", slogan="#6b5a44", brand="#26231f",
        bezel=("#6c6962", "#64615a", "#5a5750"), lines="#b9b6ae", grey=PALE, fn=PALE, off=PALE,
        yellow=("#a98f55", "#c6ae76", "#5d4d2a", "#2c2519"), title=("#35322c", "#ddd7c4"))),
    "1480u": UNIV | dict(name="Calc-U-1480U", at=FLAT, pf=None, look=COOP),
    "1490u": UNIV | dict(name="Calc-U-1490U", at=FLAT, look=COOP),
    "1490uii": UNIV | dict(name="Calc-U-1490UII", at=FLAT, tool=True, memory=("64KB", 1894, 2106, 78, 50), look=COOP),
    "e500s": WEST | dict(name="Calc-U-E500S", at=HINGED, memory=("32KB", 2265, 2462, 85, 48), look=HINGED_BODY),
    "e650": JP | dict(name="Calc-U-E650", at=HINGED, memory=("64KB", 2265, 2462, 85, 48), look=HINGED_BODY),
    "u6000": UNIV | dict(name="Calc-U-U6000", at=HINGED, tool=True, look=HINGED_BODY | dict(
        body="#66655e", bezel=("#2d2825", "#282320", "#231f1c"), answer="#c4a85c",
        dark=("#3b3a36", "#504f4a", "#272622", WHITE), grey=DUSK, fn=DUSK, off=DUSK, mode=DUSK[:3] + ("#74cda9",),
        yellow=DUSK[:3] + ("#d9bd6c",), red=DUSK[:3] + ("#e0605c",))),
}


# ---------------------------------------------------------------- the glass
# The indicators as the PC-E550's glass shows them: name, caption, x0, x1, row, kind.
MARKS = [("BUSY", None, 282, 354, 1, "word"), ("DBL", None, 387, 439, 1, "word"), ("RUN", None, 461, 517, 1, "word"),
         ("PRO", None, 541, 595, 1, "word"), ("DE", None, 850, 887, 0, "word"), ("G", None, 889, 907, 0, "word"),
         ("RAD", None, 909, 961, 0, "word"), ("HYP", None, 987, 1039, 0, "word"), ("2NDF", "2ndF", 877, 939, 1, "word"),
         ("CAPS", None, 967, 1038, 1, "word"), ("PRINT", None, 1224, 1301, 0, "word"),
         ("KANA", "カナ", 1200, 1243, 1, "kana"), ("SMALL", "小文字", 1256, 1321, 1, "kana"),
         ("E", None, 1340, 1354, 1, "word"), ("BATT", None, 1380, 1458, 1, "inverted")]


def lcd(at, look):
    zero, to, k = at["mark_x"]
    marks = {}
    for name, caption, x0, x1, row, kind in MARKS:
        y0, y1 = at["mark_y"][row]
        grow = 2 if kind != "word" else 0   # the kana and the box of BATT stand out of the capitals' line
        marks[name] = kit.Mark((to + (x0 - zero) * k, y0 - grow, to + (x1 - zero) * k, y1 + grow), kind, caption)
    px, py = at["pitch"]
    return kit.Glass(box=at["window"], origin=at["origin"], pitch=(px, py), dot=(px - 0.55, py - 0.6), chars=40, lines=4,
                     cell_pitch=(6, 8), matrix=(240, 32), marks=marks, colours=look["glass"], radius=8, cursor_row=7)


# ---------------------------------------------------------------- shapes and compound labels
def outline(points, r):
    """The path of a polygon with corners of radius r."""
    d = []
    n = len(points)
    for i, (x, y) in enumerate(points):
        ends = []
        for u, v in (points[i - 1], points[(i + 1) % n]):
            length = abs(u - x) + abs(v - y)     # the sides are upright or level
            f = min(r, length / 2) / length
            ends.append((x + (u - x) * f, y + (v - y) * f))
        (ax, ay), (bx, by) = ends
        d.append(f'{"L" if d else "M"}{ax:.1f},{ay:.1f} Q{x:.1f},{y:.1f} {bx:.1f},{by:.1f}')
    return " ".join(d) + " Z"


# Drawn signs, 100 units high around their middle: (left end, right end, filled path).
DRAWN = {
    "→": (0, 100, "M0,-14 H46 V-44 L100,0 L46,44 V14 H0 Z"),
    "↔": (0, 130, "M0,0 L42,-44 V-14 H88 V-44 L130,0 L88,44 V14 H42 V44 Z"),
}


def row(x, y, parts, cap, ink, gap=0.12, **kw):
    """Labels in a row around x: (text, label()'s options, `cap` and `up` as factors of the cap height); → and ↔ are
    the solid arrows of this print."""
    laid, w = [], 0.0
    for text, o in parts:
        o = {**kw, **o}
        c, up, g = cap * o.pop("cap", 1), cap * o.pop("up", 0), o.pop("gap", gap) * cap
        if text in DRAWN:
            iw = (DRAWN[text][1] - DRAWN[text][0]) * c / 100
        else:
            iw = kit.ink_width(text, c, o.get("family", "sans"), o.get("weight", 400), o.get("stretch", 1.0))
        laid.append((w, iw, text, c, up, o))
        w += iw + g
    w -= g
    for dx, iw, text, c, up, o in laid:
        left = x - w / 2 + dx
        if text in DRAWN:
            kit.path(DRAWN[text][2], fill=ink, at=(left, y - up), scale=round(c / 100, 4))
        else:
            kit.label(left + iw / 2, y + (cap - c) / 2 - up, text, c, ink, **o)


MATH = dict(family="math", weight=700)


def root_of_y(x, y, k, ink):
    """The x-th root of y."""
    kit.label(x - 15 * k, y - 6 * k, "x", 13 * k, ink, **MATH, stretch=1.2)
    kit.path("M-9,1 L-4,-1 L2,11 L8,-12 H24", ink, 2.6, at=(x, y), scale=k, stroke_linejoin="miter")
    kit.label(x + 14 * k, y + 1 * k, "y", 19 * k, ink, **MATH)


# ---------------------------------------------------------------- the keys
def cap(at, ident, box, scheme, legend, step=None):
    """A key cap: on the flat body it stands out of the plate, its front seen below its face; on the hinged body it
    is sunk in a hole. `step` (x, y): ENTER, an L with its upper left corner cut out."""
    x, y, w, h = (round(v, 1) for v in box)
    face, light, front, ink = scheme

    def shape(left, top, right, bottom, r):
        x0, y0, x1, y1 = x + left, y + top, x + w - right, y + h - bottom
        if step:
            sx, sy = step[0] + left, step[1] + top
            return outline([(sx, y0), (x1, y0), (x1, y1), (x0, y1), (x0, sy), (sx, sy)], r)
        return outline([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], r)

    unit = at["bottom"][1] if step else h
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    if at["raised"]:
        kit.path(shape(-3, 0, -4, -9, 13), fill="#000", fill_opacity="0.42", filter="url(#soft)")
        kit.path(shape(0, 0, 0, 0, 10), fill="#121312")
        kit.path(shape(2, 2, 2, 2, 9), fill=front)
        kit.path(shape(3, 2.5, 3, unit * 0.15, 8), fill=light)
        kit.path(shape(5, 5, 5, unit * 0.15 + 1.5, 7), fill=face)
        kit.path(shape(5, 5, 5, unit * 0.15 + 1.5, 7), fill="url(#faceLight)")
        middle = y + (h - unit * 0.07) / 2
    else:
        kit.path(shape(-5, -4, -1, 0, 6), fill="#0e0e0d")
        kit.path(shape(1, 2, 2, 0, 4), fill=light)
        kit.path(shape(3, 4, 4, 2, 3), fill=face)
        kit.path(shape(3, 4, 4, 2, 3), fill="url(#faceLight)")
        middle = y + h / 2 + 2
    if legend:
        legend(x + w / 2, middle, ink)
    emit("</g>")


def bold(text, size, width, **kw):
    return kit.text_legend(text, size, weight=700, width=width, **kw)


def cond(text, size, width):
    return kit.text_legend(text, size, weight=700, family="cond", width=width)


def updown(size, bar=False):
    """A solid triangle up and one down: with a gap (the menu key), or joined by a shaft (the line key)."""
    def draw(x, y, ink):
        k = size / 100
        if bar:
            d = "M0,-50 L30,-14 H9 V14 H30 L0,50 L-30,14 H-9 V-14 H-30 Z"
        else:
            d = "M0,-50 L38,-5 H-38 Z M0,50 L38,5 H-38 Z"
        kit.path(d, fill=ink, at=(x, y), scale=round(k, 4))
    return draw


def triangle(kind, size):
    d = {"left": "M-46,0 L46,-40 V40 Z", "right": "M46,0 L-46,-40 V40 Z",
         "down": "M0,44 L-48,-44 H48 Z", "up": "M0,-44 L-48,44 H48 Z"}[kind]
    return lambda x, y, ink: kit.path(d, fill=ink, at=(x, y), scale=round(size / 100, 4))


def keys(m, at, look):
    s = at["scale"]
    dark, grey, fn = look["dark"], look["grey"], look["fn"]
    flat = at["raised"]
    fit = lambda width: width * (1 if flat else 0.93)    # noqa: E731  the hinged body's legends are a little smaller
    letter = lambda c: kit.text_legend(c, 39 if flat else 35, stroke=4.4 if flat else 3.2, stretch=1.13)  # noqa: E731

    def key(ident, x_w, y_h, scheme, legend, **kw):
        cap(at, ident, (x_w[0], y_h[0], x_w[1], y_h[1]), scheme, legend, **kw)

    pf, q, a, z, bottom = (at[n] for n in ("pf", "q", "a", "z", "bottom"))
    key("updown-menu", at["left"], pf[3:], grey, updown(43 if flat else 36))
    for i in range(5):
        key(f"pf{i + 1}", (pf[0] + i * pf[1], pf[2]), pf[3:], grey,
            kit.text_legend(f"PF{i + 1}", 37 if flat else 32, width=fit(82), stroke=1.8))
    key("2ndf", at["right"], pf[3:], look["yellow"], kit.text_legend("2nd F", 34 if flat else 31, family="cond",
                                                                    weight=700, width=fit(60)))
    key("menu", at["left"], q[3:], look["mode"], cond("MENU", 38 if flat else 33, fit(73)))
    for i, c in enumerate("QWERTYUIOP"):
        key(c.lower(), (q[0] + i * q[1], q[2]), q[3:], dark, letter(c))
    key("sto", at["right"], q[3:], grey, cond("STO", 37 if flat else 32, fit(65)))

    key("basic", at["left"], a[3:], look["mode"], cond("BASIC", 37 if flat else 32, fit(70)))
    for i, c in enumerate("ASDFGHJKL"):
        key(c.lower(), (a[0] + i * a[1], a[2]), a[3:], dark, letter(c))
    key("rcl", at["rcl"], a[3:], grey, cond("RCL", 37 if flat else 32, fit(66)))

    key("off", at["off"], z[3:], look["off"], cond("OFF", 38 if flat else 34, fit(64)))
    key("on", at["on"], z[3:], look["off"], cond("ON", 38 if flat else 34, fit(49)))
    for i, c in enumerate("ZXCVBNM"):
        key(c.lower(), (z[0] + i * z[1], z[2]), z[3:], dark, letter(c))

    def comma(x, y, ink):       # the tail of a comma hangs from its dot's right side
        emit(f'<circle cx="{x:.1f}" cy="{y - 7:.1f}" r="10" fill="{ink}"/>')
        kit.path("M10,-7 Q11,11 -8,19 L-11,14 Q1,8 1,-2 Z", fill=ink, at=(x, y))

    def semicolon(x, y, ink):
        emit(f'<circle cx="{x:.1f}" cy="{y - 15:.1f}" r="7" fill="{ink}"/>')
        emit(f'<circle cx="{x:.1f}" cy="{y + 6:.1f}" r="7" fill="{ink}"/>')
        kit.path("M7,6 Q8,18 -5,23 L-7,19 Q0,16 1,11 Z", fill=ink, at=(x, y))

    key("comma", (z[0] + 7 * z[1], z[2]), z[3:], grey, comma)
    key("semicolon", (z[0] + 8 * z[1], z[2]), z[3:], grey, semicolon)

    key("shift", at["shift"], bottom, look["yellow"], kit.text_legend("SHIFT", 36 if flat else 33, family="cond",
                                                                      weight=700 if not flat else 400, stroke=1.4 if flat else 0,
                                                                      width=fit(94)))
    key("ctrl", at["ctrl"], bottom, grey, cond("CTRL", 36 if flat else 33, fit(84)))
    key("caps", at["caps"], bottom, grey, cond("CAPS", 36 if flat else 33, fit(65)))
    if m["japanese"]:
        key("kana", at["kana"], bottom, grey, kit.text_legend("カナ", 34 if flat else 31, family="jp", width=fit(64),
                                                              stroke=1.6))
    else:
        key("ans", at["kana"], bottom, grey, cond("ANS", 36 if flat else 33, fit(66)))
    key("spc", at["spc"], bottom, dark, kit.text_legend("SPACE", 38 if flat else 35, stroke=2.4,
                                                                          width=fit(150)))
    if flat:
        key("down", at["down"], bottom, grey, kit.icon_legend("down", 38))
        key("up", at["up"], bottom, grey, kit.icon_legend("up", 38))
    else:
        key("down", at["down"], bottom, grey, triangle("down", 39))
        key("up", at["up"], bottom, grey, triangle("up", 39))
    key("left", at["back"], bottom, grey, triangle("left", 50))
    key("right", at["forward"], bottom, grey, triangle("right", 50))

    x0, sx, x1 = at["enter"]
    y0, sy, y1 = z[3], bottom[0], sum(bottom)

    def enter(x, y, ink):       # an outlined arrow, down and to the left, its tail rounded
        a, b, d = x1 - 52, x1 - 30, 27 * s
        tip, low = x0 + 31 * s, sy + (17 if flat else 14)
        kit.path(f"M{a:.1f},{y0 + 34 * s:.1f} Q{a:.1f},{y0 + 25 * s:.1f} {a + 9:.1f},{y0 + 25 * s:.1f} H{b - 9:.1f} "
                 f"Q{b:.1f},{y0 + 25 * s:.1f} {b:.1f},{y0 + 34 * s:.1f} V{low + 15:.1f} H{tip + 23 * s:.1f} "
                 f"V{low + 5 + d:.1f} L{tip:.1f},{low:.1f} L{tip + 23 * s:.1f},{low - 5 - d:.1f} V{low - 15:.1f} H{a:.1f} Z",
                 ink, 5 * s ** 0.5, stroke_linejoin="round")

    cap(at, "enter", (x0, y0, x1 - x0, y1 - y0), grey, enter, step=(sx, sy))

    # The function keys.
    fx, fp, fw, fy, fr, fh = at["fn"]
    arrow = lambda text: lambda x, y, ink: row(     # noqa: E731
        x, y, [("→", dict(cap=0.68, gap=0.03)), (text, dict(family="cond", stretch=0.76))], 34 * s, ink, weight=700)
    power = lambda base, up, **o: lambda x, y, ink: row(    # noqa: E731
        x, y - 1, [(base, dict(MATH, stretch=1.25, gap=0.02)), (up, dict(cap=0.66, up=0.42) | o)], 38 * s, ink)
    root = lambda x, y, ink: kit.path(  # noqa: E731
        "M-27,3 L-21,0 L-13,17 L-1,-14 H28", ink, 5.5, at=(x, y), scale=s, stroke_linejoin="miter")
    word = lambda t, w: bold(t, 35 * s, w * s)       # noqa: E731
    pad = [[("hyp", word("hyp", 77)), ("sin", word("sin", 63)), ("cos", word("cos", 77)), ("tan", word("tan", 68)),
            ("fse", word("FSE", 78)), ("cce", cond("C·CE", 36 * s, 77 * s))],
           [("hex", arrow("HEX")), ("deg", arrow("DEG")), ("ln", word("ln", 38)), ("log", word("log", 65)),
            ("inv", lambda x, y, ink: row(x, y, [("1/", dict(weight=700, gap=0)), ("x", dict(MATH, stretch=1.25))], 37 * s, ink)),
            ("updown", updown(37 * s, bar=True))],
           [("exp", word("EXP", 79)), ("yx", power("y", "x", **MATH)), ("sqrt", root),
            ("sq", power("x", "2", weight=700, stretch=1.2)),
            ("lpar", word("(", 11)), ("rpar", word(")", 11))]]
    for r, line in enumerate(pad):
        for c, (ident, legend) in enumerate(line):
            key(ident, (fx + c * fp, fw), (fy + r * fr, fh), look["red"] if ident == "cce" else fn, legend)

    # The numeric block.
    nx, np, nw, ny, nr, nh = at["num"]
    size, k = (49, 1.0) if flat else (48, 0.88)
    digit = lambda t: lambda x, y, ink: kit.label(    # noqa: E731
        x, y, t, size, ink, weight=700 if flat else 400, stroke=0 if flat else 3, stretch=1.22 if flat else 1.05)

    def divide(x, y, ink):
        kit.sign("div", x - 16 * k, y, 54 * k, ink)
        kit.path("M-13,18 L13,-15", ink, 7, at=(x + 33 * k, y + 5), scale=k)

    def times(x, y, ink):
        kit.sign("times", x - 17 * k, y, 56 * k, ink)
        kit.sign("ast", x + 33 * k, y + 8, 33 * k, ink)

    def plusminus(x, y, ink):
        kit.path("M-39,-9 H-12 M-25.5,-23 V5 M-15,24 L12,-23 M9,11 H40", ink, 7, at=(x, y), scale=k)

    block = [[("7", digit("7")), ("8", digit("8")), ("9", digit("9")), ("div", divide), ("del", bold("DEL", 37 * k, 95 * k))],
             [("4", digit("4")), ("5", digit("5")), ("6", digit("6")), ("mul", times), ("bs", bold("BS", 37 * k, 67 * k))],
             [("1", digit("1")), ("2", digit("2")), ("3", digit("3")), ("minus", kit.sign_legend("minus", 56 * k)),
              ("ins", bold("INS", 37 * k, 83 * k))],
             [("0", digit("0")), ("sign", plusminus), ("dot", kit.sign_legend("dot", 78 * k)),
              ("plus", kit.sign_legend("plus", 54 * k)), ("eq", kit.sign_legend("eq", 58 * k))]]
    for r, line in enumerate(block):
        for c, (ident, legend) in enumerate(line):
            key(ident, (nx + c * np, nw), (ny + r * nr, nh), dark, legend)


# ---------------------------------------------------------------- the plate
def body(at, look):
    w, h = at["size"]
    dark, light = look["rule"], look["light"]
    if at["raised"]:
        kit.plate((8, 4, w - 8, h - 6), look["body"], radius=42, brushed=False, foot=0, edge=dark, light=light)
        layer("relief")
        kit.rect((9, 110, w - 9, 166), fill="url(#ridge)")
        kit.path(f"M10,108 H{w - 10} M10,168 H{w - 10}", dark, 2, stroke_opacity="0.7")
        kit.path(f"M30,190 V{h - 50} Q30,{h - 26} 54,{h - 26} H{w - 54} Q{w - 30},{h - 26} {w - 30},{h - 50} V190",
                 light, 3, stroke_opacity="0.35")
        kit.path("M1682,214 V1202", light, 4, stroke_opacity="0.75")
        kit.path("M1677,214 V1202", dark, 3, stroke_opacity="0.6")
        kit.path(f"M1696,625 H{w - 34}", dark, 3)
        kit.path(f"M1696,628 H{w - 34}", light, 2, stroke_opacity="0.6")
    else:
        layer("case")               # the lid, folded under the machine
        kit.path(outline_round(8, 4, w - 8, h - 3, 46, 118), fill="#2b2a27")
        kit.path(outline_round(12, 8, 40, 126, 20, 4), fill="#504f4a")
        kit.path(outline_round(w - 40, 8, w - 12, 126, 20, 4), fill="#504f4a")
        end()
        layer("body")
        kit.path(outline_round(42, 4, w - 42, h - 8, 10, 88), fill=look["body"])
        end()
        layer("lighting")
        kit.path(outline_round(42, 4, w - 42, h - 8, 10, 88), fill="url(#aluLight)")
        kit.rect((42, 6, w - 42, 30), fill="url(#ridge)", opacity="0.5")
        kit.path(outline_round(43, 5, w - 43, h - 9, 10, 88), light, 2, stroke_opacity="0.6")
        end()
        layer("relief")
        kit.rect((42, 122, w - 42, 142), fill="url(#hinge)")
        kit.path("M1712,180 V1122", light, 5, stroke_opacity="0.75")
        kit.path("M1706,180 V1122", dark, 3, stroke_opacity="0.6")
        kit.rect((66, 32, 132, 94), rx=9, fill="#141412")     # the lid's catch
        kit.rect((78, 37, 122, 89), rx=5, fill="url(#catch)")
        kit.path("M160,50 V76 L188,63 Z", dark, 2)
    x, y = at["off"][0], at["z"][3]
    right = sum(at["on"])
    kit.rect((x - 7, y - 7, right + 7, y + at["z"][4] + 8), rx=11, fill="#000000", fill_opacity="0.10", stroke=dark,
             stroke_width=2, stroke_opacity="0.6")
    if at["raised"]:                 # every letter stands in a shallow recess
        for name, n in (("q", 10), ("a", 9), ("z", 7)):
            x, p, w, y, h = at[name]
            for i in range(n):
                kit.rect((x + i * p - 6, y - 7, x + i * p + w + 6, y + h + 5), rx=14, fill="#000000", fill_opacity="0.08",
                         stroke=dark, stroke_width=1.6, stroke_opacity="0.55")
    x, y, r = at["hole"]
    emit(f'<circle cx="{x}" cy="{y}" r="{r + 2}" fill="{light}" fill-opacity="0.35"/>')
    emit(f'<circle cx="{x}" cy="{y}" r="{r}" fill="#151514"/>')
    if at["raised"]:
        emit(f'<circle cx="{x + 4}" cy="{y + 4}" r="{r * 0.62:.1f}" fill="#33332f"/>')
    else:                            # the reset button stands in its hole
        emit(f'<circle cx="{x}" cy="{y - 2}" r="{r * 0.6:.1f}" fill="url(#button)"/>')
    end()


def outline_round(x0, y0, x1, y1, top, bottom):
    """A rectangle's path with one radius for its upper corners and one for the lower."""
    return (f"M{x0},{y0 + top} A{top},{top} 0 0 1 {x0 + top},{y0} H{x1 - top} A{top},{top} 0 0 1 {x1},{y0 + top} "
            f"V{y1 - bottom} A{bottom},{bottom} 0 0 1 {x1 - bottom},{y1} "
            f"H{x0 + bottom} A{bottom},{bottom} 0 0 1 {x0},{y1 - bottom} Z")


def univ_tool(x0, x1, y, cap, ink, rules=True):
    """UNIV. TOOL, its second word in roman letters (the serif face stands for it upright), between two rules."""
    w = x1 - x0
    kit.label(x0 + w * 0.232, y, "UNIV.", cap, ink, weight=700, width=w * 0.463)
    x, u = x0 + w * 0.502, cap / 100
    top, k = y - cap / 2, round(u, 4)
    kit.path("M0,0 H74 V26 H69 Q68,8 56,8 H45 V93 H55 V100 H19 V93 H29 V8 H18 Q6,8 5,26 H0 Z", fill=ink, at=(x, top), scale=k)
    left = x + 76 * u
    ow = (x1 - 52 * u - left) / 2
    for i in range(2):
        emit(f'<ellipse cx="{left + ow * (i + 0.5):.1f}" cy="{y:.1f}" rx="{ow * 0.41:.1f}" ry="{cap * 0.46:.1f}" '
             f'fill="none" stroke="{ink}" stroke-width="{cap * 0.11:.1f}"/>')
    kit.path("M0,0 H30 V7 H21 V93 H34 Q43,93 45,72 H50 V100 H0 V93 H9 V7 H0 Z", fill=ink, at=(x1 - 50 * u, top), scale=k)
    if rules:
        for sy in (-1, 1):
            yy = y + sy * cap * 0.79
            kit.rect((x0, yy - cap * 0.065, x1, yy + cap * 0.065), fill=ink)


def print_text(m, at, look):
    ly = at["label_y"]
    white, shift, teal, blue = look["white"], look["shift"], look["teal"], look["blue"]
    small = 26 if at["raised"] else 25
    layer("print-text")
    x, y, size = at["brand"]
    if not realname.draw(look["brand"], at=(x, y)):
        kit.label(x, y, m["name"], size, look["brand"], family="geo", anchor="start")
    if "engineer" in m:
        x0, x1 = m["engineer"]
        kit.label((x0 + x1) / 2, 45, "ENGINEER SOFTWARE", 31, look["slogan"], width=x1 - x0, stroke=0.6)
        kit.label((x0 + x1) / 2, 81, "SCIENTIFIC CONSTANTS AND FORMULAS", 22, look["slogan"], width=x1 - x0, stroke=0.5)
    if "memory" in m:
        text, x0, x1, y, size = m["memory"]
        ink = look["slogan"] if m["name"].endswith("E550") else look["brand"]
        kit.label((x0 + x1) / 2, y, text, size, ink, width=x1 - x0, stroke=1.2)
    if m.get("tool") and at["raised"]:
        univ_tool(2154, 2460, 77, 47, look["brand"])

    pf, q, a, z = (at[n] for n in ("pf", "q", "a", "z"))
    for i, text in enumerate(m["pf"] or ()):
        cx = pf[0] + i * pf[1] + pf[2] / 2 - (2 if at["raised"] else 1)
        jp = text[0] > "~"
        width = {"BASIC": 104, "CAL": 68, "MATRIX": 128, "STAT": 80, "ENG": 74, "グラフ": 92}.get(text)
        if text.startswith("エ"):
            kit.words(cx, ly["pf"], [("エンジニア", dict(width=112, gap=0.45)), ("ソフトウェア", dict(width=128))], 25, teal,
                      family="jp", stroke=0.9)
        else:
            kit.label(cx, ly["pf"], text, 31 if jp else 26, teal, family="jp" if jp else "sans",
                      width=width or 60, stroke=0.9 if jp else 0.8)

    lx = sum(at["left"]) - at["left"][1] / 2
    kit.label(lx, ly["q"], "CAL", small, shift, width=56 if at["raised"] else 65)
    kit.label(lx, ly["a"], "AER", small, shift, width=62 if at["raised"] else 69)
    qx = [q[0] + i * q[1] + q[2] / 2 - 2 for i in range(10)]
    ax = [a[0] + i * a[1] + a[2] / 2 - 2 for i in range(9)]
    zx = [z[0] + i * z[1] + z[2] / 2 for i in range(9)]
    y = ly["q"]
    signs = {0: "!", 2: "#", 3: "$", 4: "%", 5: "&", 9: "@"}
    for i, c in signs.items():
        kit.label(qx[i], y, c, small if c != "@" else 21, shift, stroke=0.6)
    kit.path("M-6,-12 V4 M6,-12 V4", shift, 3.4, at=(qx[1], y))
    kit.path("M-4,-12 H-12 V13 H12 V-12 H4 M0,-13 V-5", shift, 2.6, at=(qx[6], y))
    kit.sign("lt", qx[7] + 2, y, 30, shift)
    kit.sign("gt", qx[8], y, 32, shift)
    y = ly["a"]
    for i, c in enumerate("[]{}"):
        kit.label(ax[i], y, c, small * 0.92, shift, stroke=0.5)
    if m["japanese"]:
        kit.label(ax[4], y, "¥", small, shift, stroke=0.6)
    else:
        kit.path("M-10,-13 L10,13", shift, 3, at=(ax[4], y))
    kit.path("M0,-13 V-3 M0,4 V14", shift, 3, at=(ax[5], y))
    kit.path("M-14,4 Q-7,-9 0,0 T14,-3", shift, 2.8, at=(ax[6], y))
    kit.path("M-11,-14 H11 V9 H-11 Z M-13,14 H13", shift, 2.4, at=(ax[7], y))
    kit.path("M-10,11 L0,-12 L10,11", shift, 3, at=(ax[8], y))
    kit.label(zx[7], ly["z"], "?", small, shift)
    for dy in (-9, 9):
        emit(f'<circle cx="{zx[8]:.1f}" cy="{ly["z"] + dy}" r="3.6" fill="{shift}"/>')
    x0, _, x1 = at["enter"]
    row((x0 + x1) / 2 + (9 if at["raised"] else 12), ly["z"],
        [("P", dict(gap=0.06)), ("↔", dict(cap=0.62, gap=0.06)), ("NP", {})], small, shift, stroke=0.7, stretch=1.1)

    hx, hy, _ = at["hole"]
    kit.label(hx + (-2 if at["raised"] else 4), ly["a"] + (11 if at["raised"] else 0), "RESET", 27, white,
              family="cond", width=70, stroke=0.7)
    ox = at["on"][0] + at["on"][1] / 2
    kit.label(ox + (-3 if at["raised"] else 1), ly["z"], "BREAK", 27, white, family="cond", width=73, stroke=0.7)
    if m["japanese"]:
        kit.label((at["rcl"][0] + at["rcl"][1] / 2) + 1, ly["a"], "ANS", small, look.get("answer", white), width=71, stroke=0.5)
        kit.label(at["caps"][0] + at["caps"][1] / 2 - 3, ly["bottom"], "小文字", 27, white, family="jp", width=86, stroke=0.8)
        kx = at["kana"][0] + at["kana"][1] / 2 - 3
        kit.path(f"M{kx - 16},{ly['bottom']} H{kx + 16}", shift, 4)
    if m.get("timer"):
        kit.label(at["ctrl"][0] + at["ctrl"][1] / 2 - 4, ly["bottom"], "タイマー", 25, white, family="jp", width=106, stroke=0.8)
    x0, x1, y0, y1 = at["frame"]
    cx = (x0 + x1) / 2
    kit.path(f"M{cx - 103:.0f},{y0} H{x0 + 4} Q{x0},{y0} {x0},{y0 + 4} V{y1 - 4} Q{x0},{y1} {x0 + 4},{y1} H{x1 - 4} "
             f"Q{x1},{y1} {x1},{y1 - 4} V{y0 + 4} Q{x1},{y0} {x1 - 4},{y0} H{cx + 103:.0f}", white, 4)
    kit.words(cx, y0, [("PLAY", dict(width=78, gap=0.75)), ("BACK", dict(width=88))], 25, white, stroke=0.7)

    # The function keys.
    fx, fp, fw, *_ = at["fn"]
    col = [fx + i * fp + fw / 2 for i in range(6)]
    y0, y1, y2 = ly["fn"]
    kit.label(col[0], y0, "archyp", small, shift, width=111, stroke=0.5)
    for i, name, width in ((1, "sin", 50), (2, "cos", 63), (3, "tan", 54)):
        kit.label(col[i] - 14, y0, name, small, shift, weight=700, width=width)
        kit.path("M0,0 H15 M20,-7 L25,-10 V7", shift, 3, at=(col[i] - 14 + width / 2 + 3, y0 - 3))
    kit.label(col[4], y0, "TAB", small, shift, width=62, stroke=0.4)
    kit.label(col[5], y0, "CA", small, shift, width=46, stroke=0.4)
    row(col[0] - 4, y1, [("→", dict(cap=0.72, gap=0.02)), ("DEC", {})], small, shift, stretch=1.18, stroke=0.6)
    row(col[1] - 3, y1, [("→", dict(cap=0.72, gap=0.02)), ("D.MS", {})], small, shift, stretch=1.12, stroke=0.6)
    row(col[2], y1, [("e", dict(MATH, cap=1.25, stretch=1.15, gap=0.02)), ("x", dict(MATH, cap=0.8, up=0.32))], small, shift)
    row(col[3], y1, [("10", dict(gap=0.04, weight=700, stretch=1.0)), ("x", dict(MATH, cap=0.9, up=0.32))], small, shift)
    row(col[4], y1, [("→", dict(cap=0.95, gap=0.12)), ("r", dict(MATH, cap=1.15, stretch=1.3)), ("θ", dict(stretch=1.2))],
        small, shift, stroke=0.5)
    ground, ink = look["title"]
    kit.rect((col[5] - 45, y1 - 16, col[5] + 45, y1 + 16), fill=ground)
    kit.label(col[5], y1, "TITLE", 23, ink, family="cond", weight=700, width=78)
    kit.label(col[0], y2, "π", small * 1.1, shift, stretch=1.3, stroke=1.2)
    root_of_y(col[1], y2, 1.12, shift)
    kit.label(col[2] - 20, y2 - 2, "3", 20, shift, weight=700, stretch=1.05)
    kit.path("M-11,1 L-5,-1 L2,12 L8,-9 H28", shift, 3, at=(col[2] + 3, y2 + 1), stroke_linejoin="miter")
    kit.label(col[3], y2, "%", small, shift, stroke=0.5, stretch=1.05)
    row(col[4], y2, [("→", dict(cap=0.95, gap=0.2)), ("x", dict(MATH, stretch=1.2)), ("y", MATH)], small * 1.05, shift, gap=0.2)
    row(col[5], y2, [("n", dict(MATH, stretch=1.2)), ("!", dict(weight=700))], small * 1.1, shift, gap=0.25)

    nx, np, nw, *_ = at["num"]
    mx = nx + 4 * np + nw / 2 - 4
    m0, m1, m2 = ly["mem"]
    row(mx, m0, [("x", dict(MATH, cap=1.1, stretch=1.15, gap=0.04)), ("→", dict(cap=0.66, gap=0.04)), ("M", {})],
        small, blue, stroke=0.7)
    kit.label(mx, m1, "RM", small, blue, width=55, stroke=0.7)
    row(mx, m2, [("M", {}), ("+", dict(stretch=1.3))], small, blue, stroke=0.7)
    kit.label(nx + 2 * np + nw / 2, ly["drg"], "DRG", small, shift, width=75, stroke=0.4)
    if m.get("marks"):
        kana_marks(at["kana_marks"], white)
    end()


def kana_marks(at, ink):
    """The Japanese punctuation that the keys give in kana: 、 。 ・ in boxes, 「 and 」 beside the parentheses."""
    x, y = at["comma"]
    kit.path("M0,16 V0 H20 V25 H12 M3,20 L7,26", ink, 2.6, at=(x, y))
    x, y = at["full"]
    kit.path("M2,16 V0 H22 V26 H12", ink, 2.6, at=(x, y))
    emit(f'<circle cx="{x + 4}" cy="{y + 24}" r="4" fill="none" stroke="{ink}" stroke-width="2.4"/>')
    x, y = at["dot"]
    kit.path("M0,0 H21 V25 H0 Z", ink, 2.6, at=(x, y))
    emit(f'<circle cx="{x + 10.5}" cy="{y + 12.5}" r="3.2" fill="{ink}"/>')
    x, y = at["open"]
    kit.path("M0,23 V0 H15", ink, 3, at=(x, y))
    x, y = at["close"]
    kit.path("M17,0 V22 H0", ink, 3, at=(x, y))


def display(m, at, look, glass, state):
    layer("display")
    x0, y0, x1, y1 = at["bezel"]
    kit.rect((x0 - 4, y0 - 4, x1 + 5, y1 + 5), rx=20 if at["raised"] else 26, fill="#000000", fill_opacity="0.35")
    kit.rect(at["bezel"], rx=16 if at["raised"] else 24, fill="url(#bezelGrad)")
    kit.path(f"M{x1 + 3},{y0 + 18} V{y1 - 16} Q{x1 + 3},{y1 + 3} {x1 - 18},{y1 + 3} H{x0 + 20}", look["light"], 3,
             stroke_opacity="0.8")
    wx0, wy0, wx1, wy1 = at["window"]
    if at["raised"]:
        for i in range(7):
            y = 339 + 33.7 * i
            kit.path(f"M{x0 + 11},{y:.1f} H{wx0 - 14} M{wx1 + 4},{y:.1f} H{x1 - 2}", look["lines"], 2.6)
    # Below the window a mark at every fifth of the 240 columns of dots.
    for i in range(48):
        x = at["origin"][0] + (5 * i + 0.5) * at["pitch"][0]
        emit(f'<circle cx="{x:.1f}" cy="{at["marks_y"]}" r="{1.5 if i % 2 else 3}" fill="#c9ccc8" fill-opacity="0.8"/>')
    if m.get("tool") and not at["raised"]:
        univ_tool(1376, 1514, 237, 17, look["brand"], rules=False)
    kit.rect((wx0 - 5, wy0 - 5, wx1 + 5, wy1 + 5), rx=11, fill="#0b0c0b")
    kit.glass(glass, state)
    end()


def draw(model, state):
    m = MODELS[model]
    at, look = m["at"], m["look"]
    glass = lcd(at, look)
    extra = "\n".join([
        kit.gradient("ridge", (look["ridge"][0], look["ridge"][0], look["body"], look["ridge"][1])),
        kit.gradient("hinge", (look["body"], "#3a3935", "#494843", look["body"])),
        kit.gradient("catch", ("#8b8981", "#605f59", "#55544e"), (0, 0, 1, 0)),
        '<radialGradient id="button" cx="0.4" cy="0.35" r="0.7"><stop offset="0" stop-color="#c9c8c4"/>'
        '<stop offset="1" stop-color="#5a5955"/></radialGradient>',
        '<linearGradient id="faceLight" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff" stop-opacity="0.10"/>'
        '<stop offset="0.5" stop-color="#fff" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity="0.12"/>'
        '</linearGradient>'])
    kit.defs(glass, bezel=look["bezel"], extra=extra, japanese=KANJI)
    body(at, look)
    print_text(m, at, look)
    display(m, at, look, glass, state)
    layer("keys")
    keys(m, at, look)
    end()
    return kit.Plate(size=at["size"], glass=glass)


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
