#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the faceplates of the black machines with foil keys: the PC-1246S and the
PC-1248, their Japanese successors with a data base, the PC-1246DB and the PC-1248DB, and these two's export versions,
the PC-1140 and the PC-1150.

The six share one body, 135 x 70 mm: a black foil between two rounded plastic bars, the display's window at the left, one
line of 16 characters, four triangular cursor keys that make a diamond, the keys round or flat under the foil, and a sunk
RESET button. The PC-1246S and the PC-1248 print BASIC keywords; the data base machines have a FUNC key (teal) and a mode
key that also chooses between the data base and BASIC, and mark the keys of their telephone lists and tables.

Geometry: measured on flat scans of the machines, 640 pixels for the plate's width; the numbers are the scan's pixels, S
scales them to canvas units. One geometry for all: that of the PC-1246S. The dots are the service manual's (0.5 x 0.55 mm,
0.04 mm between them), their place that of the lit text. No picture of the PC-1140 is known: it is drawn as the PC-1150
with what tells the PC-1246DB from the PC-1248DB.

Layers (bottom to top):
  case          the plastic bars at the top and at the foot
  body          the foil, the display panel's stripes, the ridges between the flat keys
  print-text    printed labels, the brackets over TEL and TABLE
  display       name, slogan, frame with its captions, LCD background, dots, indicators (off unless lit)
  keys          the keys; data-x/y/w/h = the key's place (of a cursor key a rectangle inside its triangle)

Usage: build_svg_1248.py --model 1246s|1248|1246db|1248db|1140|1150 [--text 'line'] [--cursor 0,COL]
                         [--segments BUSY,RUN | all] [--segments-art] [--keep-svg] [--no-png] -o out.svg
Default: LCD off. <name>-layout.json with the key rectangles, the LCD geometry and the indicators is always written
next to the output.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from svgkit import emit, end, layer  # noqa: E402

S = 4.05                                # canvas units to a scan pixel
W, H = 2592, 1353

# The Japanese print and indicators beyond svgkit.JAPANESE
KANJI = "濃淡削除挿入機能追加修正分類合計表演算中力デベペプッュ"

TEAL, DARK, RED = "#6fbfb9", "#1d2020", "#d6493f"
GOLD, CREAM, WHITE, SILVER = "#d9bd78", "#d8cd9f", "#cfcfcb", "#bcbcb7"

# Per model: the foil, the bars at the top and at the foot (top to bottom), the frame around the glass, the shifted
# print, the name and the slogan, the legends.
BROWN_TOP = ("#3a3a36", "#2d2924", "#32332d", "#474941", "#585a51", "#61625a")
BLACK_TOP = ("#45423f", "#251b1b", "#1a1614", "#1e1f1d", "#232424", "#2b2d2d")
MODELS = {
    "1246s": dict(name="Calc-U-1246S", foil="#303130", top=BROWN_TOP, foot=("#a49a97", "#7d756f", "#76736c", "#7a7672"),
                  frame="#6b7073", shift="#e0c069", title=SILVER, slogan=SILVER, legend="#c6c7c3", red_line=True),
    "1248": dict(name="Calc-U-1248", foil="#3b3c3b", top=BLACK_TOP, foot=("#8a7c7f", "#453a3e", "#3c373a", "#4a4a4d"),
                 frame="#8d9094", shift=CREAM, title=CREAM, slogan=CREAM, legend="#d9dad7"),
    "1246db": dict(name="Calc-U-1246DB", foil="#272726", top=("#3c3b39", "#1f1c1d", "#23282a", "#33363b", "#3e4148", "#4b4d53"),
                   foot=("#8b838b", "#58545d", "#505059", "#57565e"), frame="#7f8081", shift=GOLD, title="#cdc9bf",
                   slogan="#cdc9bf", legend=WHITE, data=2, badge="2KB", japanese=True, badge_filled=False),
    "1248db": dict(name="Calc-U-1248DB", foil="#30302e", top=BLACK_TOP, foot=("#7b6b6c", "#3f3433", "#322f2e", "#39393a"),
                   frame="#82837f", shift=GOLD, title=GOLD, slogan=GOLD, legend=WHITE, data=8, badge="10KB",
                   japanese=True, beep=True, striped=True),
    "1140": dict(name="Calc-U-1140", foil="#31312f", top=("#3c3b39", "#1f1c1d", "#23282a", "#33363b", "#3e4148", "#4b4d53"),
                 foot=("#8b838b", "#58545d", "#505059", "#57565e"), frame="#7f8081", shift=GOLD, title="#cdc9bf",
                 slogan="#cdc9bf", legend=WHITE, data=2, badge="2KB", badge_filled=False),
    "1150": dict(name="Calc-U-1150", foil="#383937", top=BLACK_TOP, foot=("#7b6d70", "#443a3b", "#3b3637", "#444347"),
                 frame="#8b8f92", shift="#dcc27f", title="#e0c481", slogan="#dcc27f", legend="#dadad6", data=8, badge="10KB",
                 beep=True, striped=True),
}

# The keys' centres
QX, QDX = 31.8, 43.15
NX, NDX = 469, 45.6
ROWS = (145.8, 191, 237, 283)           # 789 | Q | A | Z
D = 33                                  # a round key's width


def u(*v):
    """Scan pixels to canvas units."""
    return tuple(round(x * S, 2) for x in v)


def text(x, y, t, cap, colour, width=None, **kw):
    """kit.label() in scan pixels."""
    kit.label(x * S, y * S, t, cap * S, colour, width=width and width * S, **kw)


def spread(x, y, t, cap, colour, gap):
    """The characters of a Japanese label `gap` apart around x."""
    for i, c in enumerate(t):
        text(x + (i - (len(t) - 1) / 2) * gap, y, c, cap, colour, family="jp", stroke=1.2)


# ---------------------------------------------------------------- signs
def arrow(x0, x1, y, colour, w, head):
    """A thick arrow to the right."""
    a, b, c = u(x0, x1, y)
    kit.path(f"M{a},{c - w / 2} H{b - head} V{c - head * 0.62:.1f} L{b},{c} L{b - head},{c + head * 0.62:.1f} "
             f"V{c + w / 2} H{a} Z", fill=colour)


def both_ways(x0, x1, y, colour, w, head):
    """A double arrow."""
    a, b, c = u(x0, x1, y)
    h = head * 0.6
    kit.path(f"M{a},{c} L{a + head},{c - h:.1f} V{c - w / 2} H{b - head} V{c - h:.1f} L{b},{c} L{b - head},{c + h:.1f} "
             f"V{c + w / 2} H{a + head} V{c + h:.1f} Z", fill=colour)


def pnp(x, y, colour, k=1.0):
    """P, a double arrow, NP: the printer on and off, `k` times as wide as on the data base models."""
    text(x - 13.6 * k, y, "P", 6.4, colour, 5 * k, weight=700)
    both_ways(x - 9.4 * k, x + 1.6 * k, y, colour, 7, 13)
    text(x + 8.9 * k, y, "NP", 6.4, colour, 12.4 * k, weight=700)


def exp(x, y, cap, colour):
    """The Exp above the plus: its E has a double stem."""
    c, X, Y = cap * S, (x - 9.2) * S, (y - cap / 2) * S
    kit.path(f"M{X + 3:.1f},{Y + 2:.1f} v{c - 4:.1f} M{X + 10:.1f},{Y + 2:.1f} v{c - 4:.1f} M{X:.1f},{Y + 2:.1f} h26 "
             f"M{X + 9:.1f},{Y + c / 2:.1f} h14 M{X:.1f},{Y + c - 2:.1f} h26", colour, 4.6)
    text(x + 3.6, y, "xp", cap, colour, 10.6, weight=700)


def hand(x, y, colour, ground):
    """The hand that points to the right."""
    a, b = u(x, y)
    kit.path("M-32,-16 H0 V-9 H26 Q33,-9 33,-3 Q33,2 26,2 H4 V16 H-32 Z", fill=colour, at=(a, b))
    kit.rect((a - 21, b - 6, a - 9, b + 6), fill=ground)


def note(x, y, colour):
    """A quaver."""
    a, b = u(x, y)
    emit(f'<ellipse cx="{a - 5:.1f}" cy="{b + 10:.1f}" rx="7" ry="5.5" fill="{colour}"/>')
    kit.path("M0,11 V-15 Q4,-7 9,-4 Q13,1 9,7", colour, 3.6, at=(a, b))


def small_signs(colour, japanese, database, beep):
    """What stands above the numeric block, drawn where a font has no fitting sign."""
    n = [NX + i * NDX for i in range(4)]
    rows = (169.3, 215.6, 261.4)
    pi = u(n[0], rows[0] + 0.3) if database else u(n[0] - 1.2, rows[2] + 0.8)
    kit.path("M-17,-12 H18 M-7,-12 L-10,14 M8,-12 V8 Q8,14 15,11", colour, 6.5, at=pi)
    root = u(n[1] + (-1 if database else -2.5), rows[0] + 0.2 if database else rows[2] + 0.6)
    kit.path("M-26,2 L-20,-3 L-11,13 L-4,-13 H26", colour, 6, at=root)
    kit.path("M-16,9 L0,-9 L16,9", colour, 6, at=u(n[3], rows[0]))
    kit.path("M14,-12 L-14,0 L14,12", colour, 6, at=u(n[3] - 0.7, rows[1]))
    kit.path("M-14,-12 L14,0 L-14,12", colour, 6, at=u(n[3] - 0.9, rows[2]))
    text(n[0] - 0.8, rows[1] - 0.7, "(", 7.2, colour, weight=700)
    text(n[1] + 0.2, rows[1] - 0.7, ")", 7.2, colour, weight=700)
    text(n[2] - 0.8, rows[1], "@", 6.8, colour, 8.6, weight=700)
    exp(n[2], rows[2] - 0.2, 7, colour)
    text(n[3], 124.6, "CA", 6.6, colour, 13, weight=700)
    if database:
        text(n[0], rows[2] - 0.2, ":", 9, colour, weight=700)
        text(n[1], rows[2] - 0.9, ";", 8.4, colour, weight=700)
        if japanese:
            text(n[0], 124.3, "カナ", 7.6, colour, 14.5, family="jp", stroke=1.6)
            kit.rect(u(n[1] - 4.6, 123.6, n[1] + 4.6, 125.2), fill=colour)
            text(n[2], rows[0], "¥", 6.8, colour, 6.4, weight=700)
        else:
            text(n[0], 124.2, "SML", 7, colour, 19)
        if beep:
            note(n[2] if japanese else n[1], 124.2, colour)


# ---------------------------------------------------------------- keys
def group(ident, box):
    x, y, w, h = box
    emit(f'<g id="key-{ident}" class="key" data-x="{x:.1f}" data-y="{y:.1f}" data-w="{w:.1f}" data-h="{h:.1f}">')


def round_key(ident, cx, cy, m, draw, w=D):
    """A round key under the foil: a shallow dish with a light rim, brighter below."""
    x, y, kw, kh = u(cx - w / 2, cy - D / 2, w, D)
    group(ident, (x, y, kw, kh))
    r = kh / 2
    kit.rect((x + 1, y + 8, x + kw + 1, y + kh + 9), rx=r, fill="#000", fill_opacity="0.35", filter="url(#soft)")
    kit.rect((x, y, x + kw, y + kh), rx=r, fill="url(#dish)")
    kit.rect((x + 2, y + 2, x + kw - 2, y + kh - 2), rx=r - 2, fill="none", stroke="#8b8d8a", stroke_opacity="0.42",
             stroke_width="3")
    kit.rect((x + 11, y + 9, x + kw - 11, y + kh - 13), rx=r - 11, fill="url(#dish2)")
    if draw:
        draw((x + kw / 2), (cy + 1.7) * S, m["legend"])
    emit("</g>")


def flat_key(ident, box, draw, fill=None, foil=None):
    """A flat key between the ridges: a tinted tile, the bare foil, or (ON, OFF) a raised cap in
    the colour `foil`."""
    x0, y0, x1, y1 = u(*box)
    group(ident, (x0, y0, x1 - x0, y1 - y0))
    if foil:
        kit.rect((x0, y0 + 3, x1, y1 + 5), rx=3, fill="#0d0d0c")
        kit.rect((x0, y0, x1, y1), rx=4, fill=foil)
        kit.rect((x0, y0, x1, y1), rx=4, fill="#ffffff", fill_opacity="0.05")
        kit.rect((x0, y0, x1, y0 + 3), rx=2, fill="#ffffff", fill_opacity="0.1")
    else:
        kit.rect((x0, y0, x1, y1), rx=2, fill=fill or "#000000", fill_opacity=1 if fill else 0.08)
        if fill:
            kit.rect((x0, y0, x1, y1), rx=2, fill="url(#aluLight)")
    draw((x0 + x1) / 2 / S, (y0 + y1) / 2 / S)
    emit("</g>")


def legend(t, cap=12.2, width=None, **kw):
    kw = {"weight": 700, **kw}
    return kit.text_legend(t, cap * S, width=width and width * S, **kw)


CX, CY = 412.5, 70                      # the middle of the cursor diamond


def cursor_keys(m):
    """The four triangles of the diamond, each with its chevron and what it does shifted."""
    data = "data" in m
    # chevron: its point's distance from the middle, and its ends (along, across)
    tx, ty, ex, ey, fx, fy = (51, 40.2, 30, 16.5, 19.6, 25.5) if data else (51, 40.2, 28, 17.6, 22.6, 21)
    keys = {"up": ((0, -ty), (-fx, -fy), (fx, -fy), (-26, -43, 26, -18)),
            "down": ((0, ty), (-fx, fy), (fx, fy), (-26, 18, 26, 43)),
            "left": ((-tx, 0), (-ex, -ey), (-ex, ey), (-55, -18, -1, 18)),
            "right": ((tx, 0), (ex, -ey), (ex, ey), (1, -18, 55, 18))}
    if m.get("japanese"):
        labels = {"up": ("濃", 0, -20.5), "down": ("淡", 0, 21), "left": ("削除", -25.7, 0), "right": ("挿入", 26.5, 0)}
    elif data:
        labels = {"up": ("CONT.", 0.8, -20.6), "down": ("CONT.", 0.8, 20.6), "left": ("DEL", -26, 0), "right": ("INS", 28, 0)}
    else:
        labels = {"left": ("DEL", -28.5, 0), "right": ("INS", 25.3, 0)}
    for name, (p, a, b, (x0, y0, x1, y1)) in keys.items():
        group(name, u(CX + x0, CY + y0, x1 - x0, y1 - y0))
        kit.path("M{},{} L{},{} L{},{}".format(*u(CX + a[0], CY + a[1], CX + p[0], CY + p[1], CX + b[0], CY + b[1])),
                 m["legend"], 11, stroke_linejoin="miter")
        if name in labels:
            t, dx, dy = labels[name]
            if m.get("japanese"):
                text(CX + dx, CY + dy, t, 13.2, m["shift"], 13.2 if len(t) == 1 else 27.5, family="jp", stroke=3)
            else:
                text(CX + dx, CY + dy, t, 7.1, m["shift"], {"CONT.": 28.5, "DEL": 19.6, "INS": 16.4}[t], weight=700)
        emit("</g>")


def mode_block(m):
    ink, shift = m["legend"], m["shift"]
    if "data" not in m:
        flat_key("shift", (473, 28, 575.5, 68), lambda x, y: text(521.5, 47, "SHIFT", 9.8, shift, 38.5, weight=700))
        flat_key("def", (473, 72, 521.5, 114), lambda x, y: text(495.8, 93.5, "DEF", 9.8, ink, 26, weight=700))
        flat_key("mode", (525.5, 72, 575.5, 114), lambda x, y: text(549, 93.5, "MODE", 9.8, ink, 40, weight=700))
    else:
        ja = m.get("japanese")

        def mode(x, y):
            for a, b in ((474.6, 522.8), (536.6, 573.2)):
                kit.rect(u(a, 30.6, b, 45.4), fill=shift)
            brown = "#5f5230"
            if ja:
                text(498.9, 38.2, "データベース", 9.4, brown, 44, family="jp", stroke=0.6)
            else:
                text(491.8, 38, "D", 8, brown, 6.4)
                text(503.6, 38, "B", 8, brown, 6)
            text(555, 38, "BASIC", 8, brown, 29.5)
            both_ways(523.6, 536, 38, shift, 8, 17)
            kit.path("M{0},{2} V{3} H{1} V{2}".format(*u(498, 548.6, 53.6, 49.6)), ink, 7)
            text(497.8, 59.8, "RUN", 8.6, ink, 25, weight=700)
            both_ways(515.5, 531.6, 59.8, ink, 6, 18)
            text(549.8, 59.8, "PRO", 8.6, ink, 25, weight=700)
        flat_key("mode", (473, 28, 575.5, 68), mode)
        flat_key("func", (473.6, 73, 520.6, 113.6), fill=TEAL, draw=lambda x, y: (
            text(496.8, 93, "機能", 13.2, DARK, 26.5, family="jp", stroke=1.5) if ja
            else text(496.4, 93, "FUNC", 9.2, DARK, 32.5)))
        flat_key("shift", (526, 73, 573.4, 113.6), fill=shift, draw=lambda x, y: (
            text(549, 93, "シフト", 12, DARK, 38, family="jp", stroke=1.5) if ja
            else text(549, 93, "SHIFT", 9.2, DARK, 34.5)))
    light = "data" in m
    faint = "#111211"
    flat_key("brk", (581, 28.4, 626, 68.4), foil=m["foil"], draw=lambda x, y: (
        text(604.4, 37.6, "BRK", 6.8, ink if light else faint, 20, weight=700),
        text(604.8, 54.2, "ON", 9.4, ink if light else faint, 18.6, weight=700)))
    flat_key("off", (581, 71.6, 626, 114), foil=m["foil"],
             draw=lambda x, y: text(604.8, 93.4, "OFF", 9.4, ink if light else faint, 25.5, weight=700))


def reset(m):
    ink = m["legend"]
    cx, cy = u(377, 138.4)
    r = 10 * S
    group("reset", (cx - r, cy - r, 2 * r, 2 * r))
    emit(f'<circle cx="{cx}" cy="{cy + 4}" r="{r:.1f}" fill="#0c0c0b" fill-opacity="0.8"/>'
         f'<circle cx="{cx}" cy="{cy}" r="{r:.1f}" fill="url(#dimple)"/>'
         f'<circle cx="{cx}" cy="{cy + 6}" r="{r * 0.34:.1f}" fill="#080808"/>')
    emit("</g>")
    if "data" not in m:
        text(405.3, 139, "RESET", 7.4, ink, 33, stroke=1)
    elif m.get("japanese"):
        text(391.5, 134.2, "オール", 7.6, ink, 22, family="jp", stroke=1.4, anchor="start")
        text(391.5, 144.3, "リセット", 7.6, ink, 28.5, family="jp", stroke=1.4, anchor="start")
    else:
        text(391, 133.4, "ALL", 7.4, ink, 17, stroke=1, anchor="start")
        text(391, 143.6, "RESET", 7.4, ink, 30, stroke=1, anchor="start")


def keys(m):
    ja, data = m.get("japanese"), "data" in m
    layer("keys")
    cursor_keys(m)
    mode_block(m)
    reset(m)
    for r, row in enumerate(("qwertyuiop", "asdfghjkl=", "zxcvbnm")):
        for i, c in enumerate(row):
            draw = kit.sign_legend("eq", 14 * S) if c == "=" else legend(c.upper(), stretch=1.03)
            round_key("eq" if c == "=" else c, QX + i * QDX, ROWS[r + 1], m, draw)
    round_key("spc", QX + 7 * QDX, ROWS[3], m, legend("スペース", 12.5, 19.5, family="jp", stroke=2) if ja
              else legend("SPC", 10, 15.2, family="cond"))
    if not data:
        enter = legend("ENTER", 9.8, 48.5)
    elif ja:
        def enter(x, y, ink):
            arrow(389, 409.5, 278.2, ink, 12, 16)
            spread(399.8, 288.8, "入力", 10, ink, 18.5)
    else:
        def enter(x, y, ink):
            arrow(389, 409.5, 278.2, ink, 12, 16)
            text(399.8, 287.4, "ENTER", 9.6, ink, 48.5, weight=700)
    round_key("enter", 399.5, ROWS[3], m, enter, w=77)
    for i in range(9):
        round_key(str(i + 1), NX + i % 3 * NDX, ROWS[2 - i // 3], m, legend(str(i + 1), 12.2, 7 if i == 0 else 12.6))
    sign = lambda name, size: kit.sign_legend(name, size * S)  # noqa: E731
    round_key("0", NX, ROWS[3], m, legend("O", 12.2, 12.8))
    round_key("dot", NX + NDX, ROWS[3], m, sign("dot", 20))
    round_key("plus", NX + 2 * NDX, ROWS[3], m, sign("plus", 14))
    round_key("minus", NX + 3 * NDX, ROWS[3], m, sign("minus", 14))
    round_key("mul", NX + 3 * NDX, ROWS[2], m, sign("ast", 13))
    round_key("slash", NX + 3 * NDX, ROWS[1], m, sign("slash", 13))
    round_key("cl", NX + 3 * NDX, ROWS[0], m,
              lambda x, y, ink: kit.label(x, y, "CL", 12.2 * S, RED, "cond", 700, width=16.4 * S))
    end()


# ---------------------------------------------------------------- the print
def print_basic(m):
    c = m["shift"]
    centre = [QX + i * QDX for i in range(10)]
    symbols(centre, '!"#$%&?:,;', 169.6, c)
    for x, t, w in zip(centre, ("INPUT", "IF", "THEN", "GOTO", "FOR", "TO", "STEP", "NEXT", "LIST", "RUN"),
                       (26, 7, 23.5, 26, 18, 11.8, 23, 23, 18.5, 18.5)):
        text(x - 0.8, 215.4, t, 6.7, c, w, stroke=1.2)
    for x, t, w in zip(centre, ("PRINT", "USING", "GOSUB", "RETURN", "DIM", "END", "CSAVE", "CLOAD"),
                       (26, 27, 31.5, 36, 16, 18, 28.5, 30)):
        text(x - 0.8, 261.6, t, 6.7, c, w, stroke=1.2)
    pnp(397.2, 261.8, c, 0.85)
    small_signs(c, False, False, False)


def symbols(centre, row, y, colour):
    for x, t in zip(centre, row):
        big = t in '":,;'
        text(x - 0.6, y + {'"': 2.8, ",": -3, ":": -0.6, ";": -1.4}.get(t, 0), t, 8.4 if big else 6.8, colour, weight=700)


def print_data(m):
    """The data base models: the numbered lists and tables, what the keys do after FUNC (teal), the shifted signs."""
    ja, n = m.get("japanese"), m["data"]
    centre = [QX + i * QDX for i in range(10)]
    # the brackets: ends, and the gap for the word
    table_end = 437.5 if n == 8 else 180.5
    mid = 256.5 if n == 8 else 138.5 if ja else 130.5      # TABLE clear of the numbers under it
    half = 7.2 if ja else 16.2
    for x0, x1, g0, g1 in ((10.8, 93, 37, 57.6), (97, table_end, mid - half, mid + half)):
        kit.rect(u(x0, 160.2, g0, 164.7), fill=TEAL)
        kit.rect(u(g1, 160.2, x1, 164.7), fill=TEAL)
        kit.rect(u(x0, 160.2, x0 + 1.6, 172), fill=TEAL)
        kit.rect(u(x1 - 1.6, 160.2, x1, 172), fill=TEAL)
    text(47.2, 162.9, "TEL", 6.8, TEAL, 17, stroke=1)
    if ja:
        text(mid, 163, "表", 8.6, TEAL, family="jp", stroke=1.4)
    else:
        text(mid, 162.9, "TABLE", 6.8, TEAL, 28.5, stroke=1)
    for i in range(2 + n):
        x, y = u(centre[i] - 13.3, 172.3)
        emit(f'<circle cx="{x}" cy="{y}" r="{5.5 * S:.1f}" fill="{TEAL}"/>')
        kit.label(x, y, str(i + 1 if i < 2 else i - 1), 7 * S, "#1f3a3a")
    y = 215.4
    if ja:
        for i, t in ((0, "追加"), (1, "修正"), (8, "分類"), (9, "合計")):
            spread(centre[i], y, t, 9.6, TEAL, 19.3)
        text(centre[2], y, "サーチ", 8.6, TEAL, 27, family="jp", stroke=1.2)
        text(centre[4], y, "タイトル", 8.6, TEAL, 35, family="jp", stroke=1.2)
        text(centre[5], y, "メニュー", 8.6, TEAL, 35.5, family="jp", stroke=1.2)
    else:
        for i, t, w in ((0, "APPEND", 43.5), (1, "EDIT", 23.6), (2, "SEARCH", 44), (4, "TITLE", 28.8), (5, "MENU", 31.4),
                        (8, "ASSORT", 43.4), (9, "TOTAL", 34)):
            text(centre[i] + (0.6 if i == 0 else 0), y, t, 7.6, TEAL, w, stroke=1)
    hand(centre[3] + 0.4, y, TEAL, m["foil"])
    symbols(centre, '!"#$%&?,', 261.4, m["shift"])
    x0 = 371.5 if ja else 362.4
    kit.path("M-3.5,-17 H3.5 V2 H9 L0,18 L-9,2 H-3.5 Z", fill=TEAL, at=u(x0, 261))
    if ja:
        text(385.6, 261.4, "入力", 8.6, TEAL, 17.6, family="jp", stroke=1.2)
        pnp(414, 261.4, m["shift"])
    else:
        text(382.4, 261.4, "ENTER", 6.8, TEAL, 32, stroke=1)
        pnp(421, 261.4, m["shift"])
    small_signs(m["shift"], ja, True, m.get("beep"))


# ---------------------------------------------------------------- the display
ARROW = "M100,34 H46 V0 L0,50 L46,100 V66 H100 Z"        # to the left


def make_glass(m):
    mark = lambda x0, x1, **kw: kit.Mark(u(x0, 77.8, x1, 84.6), **kw)  # noqa: E731
    bar = lambda x: kit.Mark(u(x - 3.9, 112.0, x + 3.9, 115.2), "bar")  # noqa: E731
    if "data" not in m:
        marks = {"BUSY": mark(57.4, 76), "P": mark(83.4, 87.4), "DEF": mark(102.5, 116), "SHIFT": mark(243.5, 263.5),
                 "E": mark(287, 291.4), "RUN": bar(79.6), "PRO": bar(109.4), "DEG": bar(240.6), "RAD": bar(266.6),
                 "GRAD": bar(293.2)}
    else:
        ja = m.get("japanese")
        word = lambda x0, x1, t: mark(x0, x1, kind="kana", text=t)  # noqa: E731
        marks = {"LEFT": mark(58.6, 66.8, kind="path", d=ARROW),
                 "BUSY": word(70, 97.5, "演算中") if ja else mark(71, 90),
                 "FUNC": word(101, 119.4, "機能") if ja else mark(98, 116.5),
                 "P": word(183.6, 209.4, "プリンタ") if ja else mark(184, 188.2),
                 "SHIFT": word(213, 232.4, "シフト") if ja else mark(195, 214),
                 "SML": word(240.6, 254, "カナ") if ja else mark(233, 247),
                 "E": word(264.5, 281.5, "エラー") if ja else mark(269, 273.2),
                 "RIGHT": mark(286.4, 294.6, kind="path", d="M0,34 H54 V0 L100,50 L54,100 V66 H0 Z"),
                 "DATABASE": bar(70.8), "RUN": bar(106.6), "PRO": bar(132.4)}
    return kit.Glass(u(50, 75, 300, 118.6), u(56.7, 88.7), u(2.56, 2.92), u(2.37, 2.72), 16, cell_pitch=u(15.0, 0),
                     marks=marks, colours=("#a9b798", "#a0b095", "#a3ad8c"))


def display(m, g, state):
    data = "data" in m
    layer("display")
    if not realname.draw(m["title"], at=u(29.5 if not data else 26, 37 if not data else 40.4), db=TEAL):
        text(29.5 if not data else 26, 37 if not data else 40.4, m["name"], 12.6 if not data else 12, m["title"],
             {"1246S": 122, "1248": 110}.get(m["name"][7:], 118 if len(m["name"]) > 11 else 98), family="geo", anchor="start")
    if m.get("red_line"):
        kit.rect(u(10.4, 45.7, 346.8, 48.4), fill="#cf4a37")
    if data:
        if realname.wanted is None:
            text(172.5 if len(m["name"]) > 11 else 148.5, 40.4, "DB", 13, TEAL, 18.6, family="cond", stroke=1)
        badge(m)
    text(317.2, 147 if not data else 146.6, "MEMORY SAFE GUARD / AUTO POWER OFF", 6.1, m["slogan"], 173 if not data else 164,
         anchor="end", stroke=1)
    # the recess, the frame with its light upper edge and the shadow at its foot
    kit.rect(u(30.6, 55.6, 317.8, 139.4), rx=12, fill="#000", fill_opacity="0.28")
    kit.path("M{},{} H{} L{},{} H{} Z".format(*u(30.4, 56, 317.8, 311.6, 61, 36.6)), fill="#807d7f")
    kit.rect(u(35.4, 124, 312.8, 137), rx=16, fill="#0b0b0a")
    kit.rect(u(36, 60.4, 312, 132), rx=14, fill=m["frame"])
    ink = "#25282b"
    if data:
        if m.get("japanese"):
            text(70.8, 125.8, "データベース", 8.4, ink, 39, family="jp", stroke=0.6)
        else:
            text(70.8, 125.8, "DATA BASE", 6.6, ink, 39)
        text(105.4, 125.8, "RUN", 6.8, ink, 18.8)
        text(131.4, 125.8, "PRO", 6.8, ink, 18.8)
        kit.rect(u(96, 130, 150, 130.8), fill=ink)
        kit.rect(u(147, 121.4, 178.4, 130.8), fill=ink)
        text(162.8, 126, "BASIC", 6.6, m["frame"], 27)
    else:
        for x, t, w in ((77.8, "RUN", 17.8), (108, "PRO", 17.8), (240, "DEG", 17.8), (265.8, "RAD", 17.8), (292.6, "GRAD", 24.4)):
            text(x, 126.2, t, 6.5, ink, w)
    kit.glass(g, state)
    x0, y0, x1, y1 = g.box                       # the glass lies under its frame: a shadow at the left and at the foot
    kit.rect((x0, y0, x0 + 9, y1), rx=5, fill="#10130f", fill_opacity="0.7")
    kit.rect((x0, y1 - 13, x1, y1), rx=5, fill="#0d100c", fill_opacity="0.85")
    end()


def badge(m):
    """The memory's size in a box: 2 KB outlined, 10 KB with the number cut out of a filled part."""
    t, c = m["badge"], m["title"]
    x0, y0, x1, y1 = u(320, 38.4, 345, 47.6)
    if realname.wanted in ("1140", "1150"):      # the machine has it right after the name
        x0, x1 = u(305, 331)
    number = t[:-2]
    xm = x0 + (0.42 if len(number) == 2 else 0.34) * (x1 - x0)
    kit.rect((x0 + 1.5, y0 + 1.5, x1 - 1.5, y1 - 1.5), fill="none", stroke=c, stroke_width="3")
    filled = m.get("badge_filled", True)
    if filled:
        kit.rect((x0, y0, xm, y1), fill=c)
    kit.label((x0 + xm) / 2 + 1, (y0 + y1) / 2, number, 6 * S, m["foil"] if filled else c, weight=700,
              width=(xm - x0) * 0.7)
    kit.label((xm + x1) / 2, (y0 + y1) / 2, "KB", 6 * S, c, weight=700, width=(x1 - xm) * 0.78)


# ---------------------------------------------------------------- the body
def body(m):
    foil = m["foil"]
    layer("case")
    kit.rect((0, 0, W, 300), rx=36, fill="url(#topBar)")
    kit.rect((0, H - 300, W, H), rx=36, fill="url(#footBar)")
    end()
    layer("body")
    kit.rect(u(0, 19.8, 640, 22.2), fill="#7b7874" if m.get("red_line") else "#5c5c5a")
    kit.rect(u(0, 22.2, 640, 24.8), fill="#4a4744")
    kit.rect(u(0, 24.8, 640, 314), fill="#0f0e0d")
    kit.rect(u(1, 26.6, 639, 306.5), id="plate", fill=foil)
    if m.get("striped"):
        kit.rect(u(3, 27, 354, 152), fill="url(#stripes)")
    kit.rect(u(1, 306.5, 639, 309.6), fill="#5a5a58" if not m.get("red_line") else "#474745")
    kit.rect(u(1, 309.6, 639, 312.4), fill="#3a3936")
    kit.rect(u(0, 314, 640, 317.6), fill="#60706e")
    kit.rect(u(0, 317.6, 640, 321.4), fill="#b7b0ae")
    # the ridges, each with its shadow
    ridges = ("M0,154.2 H355.8 V27", "M357,116.4 H578.2 V27", "M470.6,27 V116", "M471,69.8 H577",
              "M361,28 L467,113", "M466,28 L359,113", "M523.4,71 V115")
    for dy, colour, w in ((1.6, "#000000", 11), (0, "#585956", 9)):
        for d in ridges:
            kit.path(scaled(d), colour, w, at=(0, dy * S), opacity="0.45" if dy else "0.75")
    kit.rect(u(578.8, 27, 628.4, 115.8), fill="#000", fill_opacity="0.42")
    kit.rect(u(1, 26.6, 639, 306.5), fill="url(#aluLight)", opacity="0.35")
    end()


def scaled(d):
    """The absolute path `d` in canvas units."""
    import re
    return re.sub(r"[\d.]+", lambda n: f"{float(n[0]) * S:.1f}", d)


def draw(model, state):
    m = MODELS[model]
    g = make_glass(m)
    extra = f"""{shade("dish", (("#000", 0.2), ("#fff", 0.04), ("#fff", 0.13)))}
{shade("dish2", (("#000", 0.32), ("#000", 0.12), ("#000", 0)))}
{kit.gradient("dimple", ("#4b4b49", "#2c2b29", "#121211"))}
<linearGradient id="topBar" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="0" y2="82">
{stops(m["top"])}</linearGradient>
<linearGradient id="footBar" gradientUnits="userSpaceOnUse" x1="0" y1="{321.4 * S:.0f}" x2="0" y2="{H}">
{stops(m["foot"])}</linearGradient>
<pattern id="stripes" width="13.6" height="13.6" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">
<rect width="5.4" height="13.6" fill="#8b8b85" fill-opacity="0.3"/></pattern>"""
    kit.defs(g, extra=extra, japanese=KANJI)
    body(m)
    layer("print-text")
    print_data(m) if "data" in m else print_basic(m)
    end()
    display(m, g, state)
    keys(m)
    return kit.Plate((W, H), g)


def shade(ident, parts):
    """A see-through gradient downwards: the foil's colour, darker or lighter."""
    marks = "".join(f'<stop offset="{i / (len(parts) - 1):.3g}" stop-color="{c}" stop-opacity="{o}"/>'
                    for i, (c, o) in enumerate(parts))
    return f'<linearGradient id="{ident}" x1="0" y1="0" x2="0" y2="1">{marks}</linearGradient>'


def stops(colours):
    return "".join(f'<stop offset="{i / (len(colours) - 1):.3g}" stop-color="{c}"/>' for i, c in enumerate(colours))


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
