#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the faceplates of the PC-1246, the PC-1247 and the PC-1270.

The three share one body, 135 x 70 mm: a plate with a sunk black window for the display, one line of 16 characters, and
a block of 41 mm wide keys on the right. The PC-1246 and the PC-1247 (its twin with 4 KB) have a QWERTY block with BASIC
keywords and print the modes under the glass. The PC-1270 only runs programs: a calculator's keyboard, YES and NO, two
sunk buttons for the cassette port (IN, OUT) and eight keys behind an exchangeable card, which is drawn blank.

Geometry: measured on flat scans of the machines, 640 pixels for the plate's width; the numbers are the scan's pixels, S
scales them to canvas units. The key wells lie on exact grids. The dots follow the service manuals (PC-1246: characters
2.7 mm wide, 3.45 mm apart; PC-1270: 2.95 and 3.65 mm) and the lit text of the scans. The indicators above the characters
are placed by the PC-1270's LCD drawing (service manual), and for the PC-1246 by the figure of its display.

Layers (bottom to top):
  case          dark lower case around the plate
  body          aluminium plate, brushed
  print-areas   the tinted areas
  lighting      plate shading, bevelled edge
  print-lines   the printed frames and lines
  print-text    printed labels
  display       the sunk window with its name, line and slogan, the frame with its captions, LCD background, dots,
                indicators (off unless lit)
  switch-power  the POWER slide switch
  card          PC-1270: the holder with its blank card
  keys          key wells, caps and cap labels; data-x/y/w/h = the key well

Usage: build_svg_1246.py --model 1246|1247|1270 [--text 'line'] [--cursor 0,COL] [--segments BUSY,DEG | all]
                         [--switch power=on|off] [--segments-art] [--keep-svg] [--no-png] -o out.svg
Default: LCD off, power on. <name>-layout.json with the key rectangles, the LCD geometry and the indicators
is always written next to the output.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from svgkit import emit, end, icon, layer  # noqa: E402

S = 4.05                                # canvas units to a scan pixel
W, H = 2592, 1357

BROWN, BLACK, WHITE, BLUE = "#a2603f", "#2a2c2e", "#e9ebe8", "#6c74a6"

#              cap,      its light edge, the well's side, legend
GREY = ("#565654", "#6a6966", "#23211f", "#f6f6f4")
SHIFT = ("#d59a3c", "#e0ad5c", "#23211f", "#fbf8f0")
RED = ("#db5350", "#e5716c", "#23211f", "#fbf3f0")
PALE = ("#e6ebf0", "#f6f8fa", "#4a4c4b", "#4b4e50")

MODELS = {
    "1246": dict(name="Calc-U-1246", line="#c3cac6"),
    "1247": dict(name="Calc-U-1247", line="#c07a48", badge="4KB"),
    "1270": dict(name="Calc-U-1270", line="#dfe3df", run_only=True),
}


def u(*v):
    """Scan pixels to canvas units."""
    return tuple(round(x * S, 2) for x in v)


def text(x, y, t, cap, colour, width=None, **kw):
    """kit.label() in scan pixels."""
    kit.label(x * S, y * S, t, cap * S, colour, width=width and width * S, **kw)


# ---------------------------------------------------------------- keys
def legend(t, cap, width=None, **kw):
    kw = {"weight": 700, **kw}
    return kit.text_legend(t, cap * S, width=width and width * S, **kw)


def sign(name, size):
    return kit.sign_legend(name, size * S)


def cap_key(ident, box, scheme, draw=None, rim="#38352f"):
    """A flat cap sunk in a dark well with a soft rim, as wide a gap on all its sides; the box in scan pixels."""
    x, y, w, h = u(*box)
    top, light, side, ink = scheme
    emit(f'<g id="key-{ident}" class="key" data-x="{x:.1f}" data-y="{y:.1f}" data-w="{w:.1f}" data-h="{h:.1f}">')
    kit.rect((x - 2, y - 3, x + w + 3, y + h + 4), rx=18, fill="#fff", fill_opacity="0.25", filter="url(#soft2)")
    kit.rect((x, y, x + w, y + h), rx=15, fill=rim)
    kit.rect((x + 5, y + 5, x + w - 5, y + h - 6), rx=11, fill="#0f0b09")
    cx0, cy0, cx1, cy1 = x + 15, y + 15, x + w - 16, y + h - 17
    kit.rect((cx0, cy0 + 4, cx1, cy1 + 4), rx=7, fill=side)
    kit.rect((cx0, cy0, cx1, cy1), rx=7, fill=light)
    kit.rect((cx0 + 2, cy0 + 2, cx1 - 1, cy1 - 2), rx=6, fill=top)
    if draw:
        draw((cx0 + cx1) / 2, (cy0 + cy1) / 2, ink)
    emit("</g>")


def exp(x, y, cap, colour):
    """The Exp above the plus: its E has a double stem."""
    c, X, Y = cap * S, (x - 8.7) * S, (y - cap / 2) * S
    kit.path(f"M{X + 3:.1f},{Y + 2:.1f} v{c - 4:.1f} M{X + 9.5:.1f},{Y + 2:.1f} v{c - 4:.1f} M{X:.1f},{Y + 2:.1f} h23 "
             f"M{X + 9:.1f},{Y + c / 2:.1f} h11 M{X:.1f},{Y + c - 2:.1f} h23", colour, 4)
    text(x + 3.4, y, "xp", cap, colour, 9.8, weight=700)


# Columns and rows of the PC-1246's wells (their left and top edges)
QX, QDX, QW = 20.2, 38.25, 24.5
QROWS = ((193.0, "qwertyuiop"), (238.5, "asdfghjkl="), (284.5, "zxcvbnm "))
NX, NDX, NW = 404.5, 57.42, 41.0
NROWS = ((61.0, 24.3), (99.0, 24.3), (144.3, 29.3), (190.3, 29.0), (236.1, 29.0), (282.2, 29.0))


def pad(col, row):
    return NX + col * NDX, NROWS[row][0], NW, NROWS[row][1]


def keys_1246():
    for y, row in QROWS:
        for i, c in enumerate(row):
            box = (QX + i * QDX, y, QW, 24.5)
            if c == " ":
                cap_key("spc", box, GREY)
            elif c == "=":
                cap_key("eq", box, GREY, sign("eq", 11))
            else:
                cap_key(c, box, GREY, legend(c.upper(), 9.4, stretch=1.13))
    cap_key("enter", (326.1, 284.5, 62.4, 24.5), GREY, legend("ENTER", 9.6, 36, family="cond"))
    cap_key("shift", pad(0, 0), SHIFT, legend("SHIFT", 9.6, 24.5, family="cond"))
    cap_key("down", pad(1, 0), GREY, lambda x, y, ink: icon("down", x, y, 12 * S, ink))
    cap_key("up", pad(2, 0), GREY, lambda x, y, ink: icon("up", x, y, 12 * S, ink))
    cap_key("brk", pad(3, 0), GREY, legend("BRK", 9.4, 21, family="cond"))
    cap_key("def", pad(0, 1), GREY, legend("DEF", 9.4, 20.5, family="cond"))
    cap_key("left", pad(1, 1), GREY, lambda x, y, ink: icon("left", x, y, 10.5 * S, ink))
    cap_key("right", pad(2, 1), GREY, lambda x, y, ink: icon("right", x, y, 10.5 * S, ink))
    cap_key("mode", pad(3, 1), GREY, legend("MODE", 9.6, 24.5, family="cond"))
    numbers({(3, 2): ("cl", RED, legend("CL", 12.3, 22)), (3, 3): ("slash", GREY, sign("slash", 14)),
             (3, 4): ("mul", GREY, sign("ast", 13.5)), (0, 5): ("0", GREY, legend("O", 12.6, 13.5)),
             (1, 5): ("dot", GREY, sign("dot", 21)), (2, 5): ("plus", GREY, sign("plus", 15.5)),
             (3, 5): ("minus", GREY, sign("minus", 15.5))}, pad)


def numbers(others, place, width=12.6, **kw):
    """The digits 1 to 9 and the keys around them: {(column, row): (name, scheme, legend)}."""
    for i in range(9):
        w = {0: 7}.get(i, width)
        cap_key(str(i + 1), place(i % 3, 4 - i // 3), GREY, legend(str(i + 1), 12.6, w), **kw)
    for (c, r), (name, scheme, draw) in others.items():
        cap_key(name, place(c, r), scheme, draw, **kw)


def print_1246():
    layer("print-lines")
    x0, y0, x1, y1 = u(390, 45.8, 629.2, 131)
    kit.rect((x0, y0, x1, y1), fill="none", stroke=BLACK, stroke_width="5")
    end()
    layer("print-text")
    power_text(27.3, 498, 546.5, 603.5)
    text(595.3, 54.3, "ON", 6.4, BLACK, 14)
    for x, t, w in ((481.5, "DEL", 18.5), (539.5, "INS", 15.5)):
        text(x, 92.5, t, 6.6, BROWN, w)
    text(596, 138, "CA", 6.8, BROWN, 13)
    centre = [QX + QW / 2 + i * QDX for i in range(10)]
    for x, t in zip(centre, '!"#$%&?:,;'):
        big = t in '":,;'
        text(x, 185.6 + {'"': 2.8, ",": -3, ":": -0.8, ";": -1.2}.get(t, 0), t, 8.4 if big else 7.2, BROWN,
             weight=700 if big else 400, stroke=1.0)
    for x, t, w in zip(centre, ("INPUT", "IF", "THEN", "GOTO", "FOR", "TO", "STEP", "NEXT", "LIST", "RUN"),
                       (23, 5.6, 20.5, 22, 16, 11, 20, 20, 16, 16)):
        text(x - (0.8 if t == "INPUT" else 0), 232.5, t, 6.1, BROWN, w)
    for x, t, w in zip(centre, ("PRINT", "USING", "GOSUB", "RETURN", "DIM", "END", "CSAVE", "CLOAD"),
                       (23, 24.5, 28.5, 33, 14.2, 16, 25.5, 27)):
        text(x - 0.8, 278.5, t, 6.1, BROWN, w)
    text(300, 315.3, "SPC", 6.2, BLACK, 15.5)
    pnp(357, 278.7, BROWN)
    # above the numeric block
    kit.path("M-14,8 L0,-9 L14,8", BROWN, 4, at=u(596.5, 184.5))
    text(424.3, 228.6, "(", 7.6, BROWN)
    text(482.3, 228.6, ")", 7.6, BROWN)
    text(539.6, 229.2, "@", 6.8, BROWN, 7.2)
    kit.path("M12,-10 L-13,0 L12,10", BROWN, 4, at=u(597, 229))
    kit.path("M-13,-10 L12,0 L-13,10", BROWN, 4, at=u(596.7, 275.2))
    kit.path("M-15,-12 H16 M-6,-12 L-9,14 M7,-12 V8 Q7,14 14,11", BROWN, 5, at=u(425, 275.7))
    kit.path("M-24,2 L-19,-2 L-10,14 L-3,-13 H25", BROWN, 4.5, at=u(481.5, 275.8))
    exp(540, 274.6, 6.8, BROWN)
    end()


def pnp(x, y, colour):
    """P, a double arrow, NP: the printer on and off."""
    text(x - 10.2, y, "P", 5.8, colour, 4.2)
    text(x + 7.6, y, "NP", 5.8, colour, 9.8)
    kit.path("M-9,0 H9", colour, 5, at=u(x - 2.8, y))
    kit.path("M-15,0 L-6,-8 V8 Z M15,0 L6,-8 V8 Z", fill=colour, at=u(x - 2.8, y))


def power_text(y, power, off, on):
    text(power, y, "POWER", 6.5, BLACK, 37.5, anchor="start")
    text(off, y, "OFF", 6.5, BLACK, 19.5, anchor="start")
    text(on, y, "ON", 6.5, BLACK, 14.3, anchor="start")


# ---------------------------------------------------------------- the PC-1270
CARD_X = ((39.5, 76), (97.5, 133.3), (155, 190.8), (212, 247))


def print_1270():
    layer("print-lines")
    white = dict(fill="none", stroke=WHITE, stroke_width="7")
    kit.path("M{},{} V{} H{} V{}".format(*u(394, 49, 316.2, 626, 14)), white["stroke"], 7)
    kit.path("M{},{} V{} H{}".format(*u(284.4, 260, 316.2, 394)), white["stroke"], 6)
    for y in (15.2, 46):
        kit.rect(u(394.6, y - 0.9, 623.6, y + 0.9), fill="#45484a")
    for a, b in ((460.5, 513.5), (561.5, 615.3)):
        kit.rect(u(a, 92.7, b, 94.2), fill=BLUE)
    end()
    layer("print-text")
    power_text(30.4, 486, 544, 605)
    text(537.3, 56.5, "ON", 6.6, BLACK, 14)
    text(537.3, 93.6, "MEMORY", 6.6, BLUE, 43.5)
    text(309.8, 179.3, "IN", 6.4, BLACK, 8.5)
    text(366.5, 179.3, "OUT", 6.4, BLACK, 19)
    end()


def card_1270():
    layer("card")
    d = ("M{} {} Q{} {} {} {} H{} Q{} {} {} {} V{} Q{} {} {} {} V{} Q{} {} {} {} H{} Q{} {} {} {} Z"
         .format(*u(19, 181, 19, 175.8, 24, 175.8, 261.5, 266.8, 175.8, 266.8, 181, 206, 288, 243, 266.8, 280, 305,
                    266.8, 310, 261.5, 310, 24, 19, 310, 19, 305)))
    kit.path(d, "#33332f", 4, fill="#565650")
    kit.path("M{},{} V{} M{},{} H{}".format(*u(22, 306, 180, 22, 180, 263)), "#2b2a27", 9)
    kit.path("M{},{} H{}".format(*u(24, 307.5, 262)), "#3a3935", 10)
    kit.rect(u(25.8, 182.6, 260, 305), rx=3, fill="#f1f2f0")
    for y0, y1 in ((208, 232.6), (266.8, 289)):
        kit.rect(u(38, y0, 247.3, y1), rx=3, fill="#4d4c48")
    end()


def keys_1270():
    layer("keys")
    for names, y, h in (("abcd", 208.2, 24.0), ("jklm", 266.0, 23.0)):
        for name, (a, b) in zip(names, CARD_X):
            X, Y, V, Q = u(a, y, b - a, h)
            emit(f'<g id="key-{name}" class="key" data-x="{X:.1f}" data-y="{Y:.1f}" data-w="{V:.1f}" data-h="{Q:.1f}">')
            kit.rect((X - 3, Y - 1, X + V + 7, Y + Q + 1), rx=5, fill="#1c1a17")
            kit.rect((X + 2, Y + 4, X + V, Y + Q - 6), rx=6, fill="#6b6a66")
            kit.rect((X + 4, Y + 7, X + V - 2, Y + Q - 7), rx=5, fill="#575753")
            emit("</g>")
    rim = dict(rim="#4e4f4b")
    for name, x in (("in", 309.8), ("out", 367.2)):
        cx, cy = u(x, 195.8)
        r = 8.4 * S
        emit(f'<g id="key-{name}" class="key" data-x="{cx - r:.1f}" data-y="{cy - r:.1f}" data-w="{2 * r:.1f}" '
             f'data-h="{2 * r:.1f}">')
        for q, c in ((r, "#454742"), (r * 0.72, "#2a2723"), (r * 0.42, "#4a4640")):
            emit(f'<circle cx="{cx:.1f}" cy="{cy:.1f}" r="{q:.1f}" fill="{c}"/>')
        emit(f'<ellipse cx="{cx:.1f}" cy="{cy + 3:.1f}" rx="{r * 0.3:.1f}" ry="{r * 0.2:.1f}" fill="#0d0b0a"/>')
        emit("</g>")
    cap_key("yes", (290.5, 226.6, 39.5, 28.0), PALE, legend("YES", 12.6, 26, family="cond", weight=400, stroke=2), **rim)
    cap_key("no", (347.8, 226.6, 39.8, 28.0), PALE, legend("NO", 12.6, 18.5, family="cond", weight=400, stroke=2), **rim)
    cap_key("enter", (290.4, 281.2, 97.2, 28.0), GREY, legend("ENTER", 13, 48, family="cond"), **rim)
    x = lambda c: 404.6 + 57.6 * c  # noqa: E731
    rows = ((62.0, 23.3), (100.0, 23.7), (143.5, 28.3), (189.5, 28.2), (235.2, 28.4), (281.2, 28.4))
    box = lambda c, r: (x(c), rows[r][0], 40.2, rows[r][1])  # noqa: E731
    m_sign = lambda s: lambda cx, cy, ink: (  # noqa: E731
        kit.label(cx - 5.6 * S, cy, "M", 9.2 * S, ink, weight=700, width=9.6 * S),
        kit.sign(s, cx + 6 * S, cy + 2, 9.8 * S, ink))
    numbers({(2, 0): ("ca", GREY, legend("CA", 9.6, 18)), (3, 0): ("cce", RED, legend("C·CE", 9.6, 25, family="cond")),
             (0, 1): ("pct", GREY, legend("%", 9.2, 12)),
             (1, 1): ("rcm", GREY, legend("R·CM", 9.6, 26.5, family="cond")),
             (2, 1): ("mminus", GREY, m_sign("minus")), (3, 1): ("mplus", GREY, m_sign("plus")),
             (3, 2): ("div", GREY, sign("div", 15)), (3, 3): ("mul", GREY, sign("times", 15.5)),
             (3, 4): ("minus", GREY, sign("minus", 15.5)), (0, 5): ("0", GREY, legend("O", 12.8, 14)),
             (1, 5): ("dot", GREY, sign("dot", 21)), (2, 5): ("eq", GREY, sign("eq", 15.5)),
             (3, 5): ("plus", GREY, sign("plus", 15.5))}, box, 13.4, **rim)
    end()


# ---------------------------------------------------------------- the display
def glass_1246():
    mark = lambda x0, x1: kit.Mark(u(x0, 76.8, x1, 83.8))  # noqa: E731
    bar = lambda x: kit.Mark(u(x - 4.3, 114.2, x + 4.3, 118.0), "bar")  # noqa: E731
    return kit.Glass(u(54, 71.5, 340, 123.4), u(67.7, 88.8), u(2.60, 3.10), u(2.38, 2.88), 16,
                     cell_pitch=u(16.42, 0),
                     marks={"BUSY": mark(66.5, 88.5), "P": mark(96, 100.5), "DEF": mark(116, 131.5),
                            "SHIFT": mark(264, 287), "E": mark(322, 327),
                            "RUN": bar(88.8), "PRO": bar(109.6), "DEG": bar(273.8), "RAD": bar(296.6),
                            "GRAD": bar(321.8)},
                     colours=("#aab39c", "#a2ad96", "#9aa58d"))


def glass_1270():
    mark = lambda x0, x1: kit.Mark(u(x0, 77.6, x1, 84.8))  # noqa: E731
    return kit.Glass(u(55, 72.5, 341, 121.5), u(63.4, 91.3), u(2.78, 3.35), u(2.56, 3.11), 16,
                     cell_pitch=u(17.2, 0),
                     marks={"BUSY": mark(63.4, 86.4), "DE": mark(93.2, 104.5), "G": mark(106, 111.8),
                            "RAD": mark(112.8, 131.2), "M": mark(311, 318), "E": mark(329.6, 335.3)},
                     colours=("#a3b09a", "#9aaa95", "#94a48d"))


def window(m, g, state):
    """The sunk window: its flank, the black pane with name and slogan, the grey frame around the glass."""
    run_only = m.get("run_only")
    d = (3, -4) if run_only else (0, 0)          # the PC-1270's pane is narrower and its line higher
    x0, x1, pane, dark = 21 + d[0], 371.8 - 0.6 * d[0], "#57544d" if run_only else "#2a221f", "#0d0907"
    layer("display")
    # the flank: shadow above and at the left, light at the right and below
    kit.path("M{},{} H{} L{},{} H{} Z".format(*u(14.5, 9.5, 379.5, x1, 16, x0)), fill="#4b4642")
    kit.path("M{},{} L{},{} V{} L{},{} Z".format(*u(14.5, 9.5, x0, 16, 167, 14.5, 172)), fill="#a9a5a1")
    kit.path("M{},{} L{},{} V{} L{},{} Z".format(*u(379.5, 9.5, x1, 16, 167, 379.5, 172)), fill="url(#flank)")
    kit.path("M{},{} L{},{} H{} L{},{} Z".format(*u(14.5, 172, x0, 167, x1, 379.5, 172)), fill="#fbfcfb")
    kit.rect(u(x0, 13, x1, 167.6), fill=pane)
    kit.rect(u(x0, 12, x1, 19), fill="url(#recess)")
    kit.rect(u(x0, 161.6, x1, 164.6), fill="#857872")
    kit.rect(u(x0, 164.6, x1, 167.6), fill="#4a4340")
    ly = 49 + d[1]
    kit.rect(u(x0, ly - 0.8, x1, ly + 0.9), fill=m["line"])
    if not realname.draw("#e6e9e6", at=u(40 if not run_only else 33.5, 37.6 + 1.2 * d[1])):
        text(40 if not run_only else 33.5, 37.6 + 1.2 * d[1], m["name"], 13, "#e6e9e6", 118, family="geo", anchor="start")
    if m.get("badge"):
        badge_4kb(u(326.3, 31.8, 360.8, 44.2), m["line"], pane)
    text(359 - bool(run_only), 157, "MEMORY SAFE GUARD / AUTO POWER OFF", 4.7, "#e6e4df", 145.5, anchor="end")
    # the groove around the frame, then the frame's bevel
    kit.rect(u(32.8, 52.4, 359.2, 148.6), rx=16, fill="none", stroke="#3c3430" if not run_only else "#35332e", stroke_width="4")
    kit.rect(u(35, 54.4, 357, 147.2), rx=9, fill="#38302b" if not run_only else "#5b5952")
    kit.path("M{},{} H{} L{},{} H{} Z".format(*u(36, 57 + d[1] / 3, 357, 351.5, 62, 41.5)),
             fill="#767070" if not run_only else "#a8a1a1")
    kit.rect(u(41, 139.4, 352.5, 147.2 if not run_only else 141.2), fill=dark)
    kit.rect(u(41.2, 61.5, 352, 139.8), rx=4, fill="#6c6f74" if not run_only else "#62656e")
    if not run_only:
        for x, t, w in ((87.2, "RUN", 16.3), (108.2, "PRO", 16.4), (272.4, "DEG", 16.4), (295, "RAD", 16.4),
                        (320.6, "GRAD", 23)):
            text(x, 130.4, t, 5.8, "#23262a", w)
    kit.glass(g, state)
    x0, y0, x1, y1 = g.box                       # the glass lies under its frame: a shadow at the left and at the foot
    kit.rect((x0, y0, x0 + 9, y1), rx=5, fill="#10130f", fill_opacity="0.7")
    kit.rect((x0, y1 - 13, x1, y1), rx=5, fill="#0d100c", fill_opacity="0.88")
    end()


def badge_4kb(box, colour, ground):
    """4 KB: a dark 4 cut out of a filled box, KB as light letters in an outlined one."""
    x0, y0, x1, y1 = box
    xm = x0 + 0.38 * (x1 - x0)
    kit.rect((x0 + 2, y0 + 2, x1 - 2, y1 - 2), fill="none", stroke=colour, stroke_width="4.5")
    kit.rect((x0, y0, xm, y1), fill=colour)
    m = (y0 + y1) / 2
    kit.path(f"M{x0 + 19:.1f},{y0 + 8:.1f} L{x0 + 12:.1f},{m + 9:.1f} H{xm - 6:.1f} M{xm - 13:.1f},{y0 + 8:.1f} V{y1 - 7:.1f}",
             ground, 7.5)
    kit.label((xm + x1) / 2, m, "KB", 7.8 * S, colour, weight=700, width=(x1 - xm) * 0.8)


# ---------------------------------------------------------------- the plate
DEFS = f"""{kit.gradient("recess", ("#000000", "#1a1512"))}
{kit.gradient("flank", ("#c9ccc9", "#a29e9a", "#d4d6d3"), (0, 0, 1, 0))}"""


def draw(model, state):
    m = MODELS[model]
    run_only = m.get("run_only")
    g = glass_1270() if run_only else glass_1246()
    kit.defs(g, extra=DEFS)
    layer("case-edge")
    kit.rect((0, 0, W, H), rx=22, fill="#33383a")
    kit.rect(u(0.6, 2, 639.4, 334.2), rx=18, fill="#565c5e")
    end()
    if run_only:
        colour, areas = "#9ea39d", [(u(393, 12, 627, 49), "#e6e8e5"), (u(283.3, 217, 394.5, 267.3), "#e8eae7")]
    else:
        colour, areas = "#cbd0cc", [(u(15, 224.5, 392.8, 270.6), "#a5a398"), (u(15, 270.6, 318.7, 319.8), "#a5a398"),
                                    (u(571.4, 94.2, 621.8, 127.4), "#4f8f5a")]
    kit.plate(u(2.8, 4.4, 637.2, 332.4), colour, radius=14, areas=areas, foot=0)
    if run_only:
        print_1270()
    else:
        print_1246()
    window(m, g, state)
    x, y, w, h = (round(v * S) for v in ((571.6, 19.2, 28, 20.6) if run_only else (572.4, 17.4, 27.4, 20.2)))
    switch = kit.Switch("power", (x, y, w, h), ("off", "on"), "on")
    kit.slide_switch(switch, switch.at(state), vertical=False,
                     slider=0.62, well="#2c2927" if not run_only else "#45453f", slot="#120d0a",
                     fill="#3d3631" if not run_only else "#54534d", radius=12)
    if run_only:
        card_1270()
        keys_1270()
    else:
        layer("keys")
        keys_1246()
        end()
    return kit.Plate((W, H), g, [switch])


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
