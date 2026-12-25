#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1250 faceplate and of its sisters in the same body: PC-1250A, PC-1251,
PC-1251H, PC-1255 and PC-1245.

A bright plate with a sunk bezel, a window with one line of 24 characters, small keys in three rows of ten with a row
of function keys above, a numeric block of 4 x 4 larger keys on the right and one slide switch for the power and the
mode (RSV, PRO, RUN, OFF). The PC-1245 has a window with 16 characters and a table of its memory beside it, brown
letter keys and light digits, BASIC words as shift symbols, rules between the key rows and a switch without RSV.
build_svg_1252.py draws the run-time models of the body with the parts of this file.

Geometry: in canvas units, measured on flat scans of each model (640 px wide, 4.05 units to a pixel), each fitted by
an affine map to the key wells of the PC-1250, which lie on an exact grid (LETTER_X, FUNC_X, NUM_X, ROW_Y). The dot
grids are fitted to the lit text of the scans. The indicators are placed by the PC-1251H's scan, where the unlit ones
show faintly, and by the figures of the PC-1251's and PC-1245's operation manuals; the service manual's drawing of the
glass shows that DEG, GRAD and RAD are made of DE, G and RAD.

Layers (bottom to top):
  case          dark lower case under the plate
  body          aluminium plate, brushed
  print-areas   the tinted areas behind letter keys
  lighting      plate shading, bevelled edge
  print-lines   the rules of the PC-1245
  print-text    the shift symbols, SPC, ON
  display       sunk bezel with the name, window, LCD background, dots, indicators (off unless lit)
  switch-print  the switch's print, on the PC-1245 with its panel
  switch-mode   the slide switch
  keys          key wells, caps and cap labels; data-x/y/w/h = the key well

Usage: build_svg_1250.py [--model NAME] [--list] [--text TEXT] [--cursor 0,COL] [--segments SHIFT,DE,G | all]
                         [--switch mode=run|rsv|pro|off] [--segments-art] [--keep-svg] [--no-png] -o out.svg
The outputs are those of platekit.run(). Without --text, --cursor and --segments the LCD is off: the faceplate.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from svgkit import emit, end, icon, layer  # noqa: E402

W, H = 2592, 1368

# ---------------------------------------------------------------- colours
ALU = "#dfddd9"
TINT = "#b4b2a8"
SAND = ("#8b7d6a", "#978b78", "#8d806d")        # the bezel of the PC-1250, 1250A, 1251, 1252, 1253
SAND_H = ("#7b6d5a", "#857764", "#7c6f5c")      # the darker one of the H models
SHIFT_INK = "#b0623f"
PRINT = "#22201e"
WHITE = "#efeeea"
LCD = ("#b6bfa2", "#aab498", "#9ca78b")
CAPS = {
    #           face       lit edge   legend
    "grey":   ("#a3a4a1", "#c9cac6", "#1c1b1a"),
    "brown":  ("#4a3f32", "#76695a", "#f4f4f1"),
    "orange": ("#cf8f22", "#ecc069", "#4a2f0c"),
    "red":    ("#bd3320", "#dc6a55", "#fbf3f0"),
}
CAPS_1245 = dict(CAPS, grey=("#4a3f35", "#776a5e", "#f2f2ef"), brown=("#b3aea4", "#d9d5cc", "#1f1e1d"))

# ---------------------------------------------------------------- geometry
PLATE = (12, 13, 2581, 1344)                    # x0, y0, x1, y1
SUNK = (74, 42, 2271, 543)                      # the sunk bezel's rim
BEZEL = (97, 47, 2245, 531)                     # its face
BEZEL_RULE = 153                                # the line under the name
FRAME, GLASS = (171, 171, 2208, 424), (235, 201, 2152, 410)
LETTER_X, LETTER_PITCH = 145.5, 153.0           # the ten letter columns' centres
FUNC_X, FUNC_PITCH = 174.5, 220.1               # the function keys'
NUM_X, NUM_PITCH = 1718.0, 229.6                # the numeric block's
ROW_Y, ROW_PITCH = 644.2, 183.6                 # the four rows' centres
LETTER, FUNC, NUM, ENTER = (91, 91), (138, 89), (157, 109), (242, 92)   # wells
ENTER_X = 1446
PRINT_Y = (575, 756, 940, 1124)                 # the symbols above the four rows of the letter block
NUM_PRINT_Y = (567, 754, 932, 1114)             # and of the numeric block
AREAS = [(71, 938, 1589, 1080), (71, 1079, 1284, 1270)]

# The switch: its well in whole pixels, the slider's centre by position.
SWITCH = (2380, 154, 108, 206)
SLIDER_Y = {"rsv": 188, "pro": 236, "run": 283, "off": 333}
SLIDER_Y_1245 = {"pro": 204, "run": 261, "off": 319}

MARK_Y = (223, 254)
MARKS = {"BUSY": (286, 387), "P": (462, 481), "DEF": (588, 653), "DE": (846, 890), "G": (896, 922),
         "RAD": (930, 1008), "SHIFT": (1557, 1669), "E": (1912, 1932)}
MARKS_1245 = {"BUSY": (281, 360), "P": (429, 445), "DEF": (540, 594), "DE": (767, 802), "G": (807, 827),
              "RAD": (833, 891), "SHIFT": (1224, 1311)}

SYMBOLS = {"down": "(", "up": ")", "left": "DEL", "right": "INS", "cce": "CA", "div": "caret", "mul": "lt",
           "minus": "gt", "3": "@", "0": "pi", "dot": "sqrt", "plus": "Exp", "enter": "P-NP"} | dict(
    zip("qwertyuiop", "!\"#$%&?:,;"))
WORDS_1245 = dict(zip([*"asdfghjkl", "eq"], "INPUT IF THEN GOTO FOR TO STEP NEXT LIST RUN".split())) | dict(
    zip([*"zxcvbnm", "spc"], "PRINT USING GOSUB RETURN DIM END CSAVE CLOAD".split()))

MODELS = {"1250": dict(
    name="Calc-U-1250", alu=ALU, tint=TINT, bezel=SAND, bezel_ink=PRINT, name_ink="#dfe3e6", caps=CAPS,
    areas=AREAS, symbols=SYMBOLS, sliders=SLIDER_Y)}
MODELS["1250a"] = dict(MODELS["1250"], name="Calc-U-1250A")
MODELS["1251"] = dict(MODELS["1250"], name="Calc-U-1251")
MODELS["1251h"] = dict(MODELS["1250"], name="Calc-U-1251H", bezel=SAND_H, symbols=SYMBOLS | {"6": "¥"})
MODELS["1255"] = dict(MODELS["1250"], name="Calc-U-1255", bezel=("#3c3020", "#46392a", "#3e3222"), bezel_ink=WHITE,
                      name_ink="#d3d7d8", symbols=SYMBOLS | {"6": "¥"})
_symbols = {k: v for k, v in SYMBOLS.items() if k not in ("down", "up")} | {"1": "(", "2": ")"} | WORDS_1245
MODELS["1245"] = dict(
    MODELS["1250"], name="Calc-U-1245", alu="#bcc4c5", tint="#a2a39c", bezel=("#241b13", "#2e241a", "#261d15"),
    bezel_ink=WHITE, name_ink=WHITE, caps=CAPS_1245, areas=[(69, 710, 1587, 1279)], symbols=_symbols,
    sliders=SLIDER_Y_1245)


def letter_x(i):
    return LETTER_X + i * LETTER_PITCH


def func_x(i):
    return FUNC_X + i * FUNC_PITCH


def num_x(i):
    return NUM_X + i * NUM_PITCH


def row_y(r):
    return ROW_Y + r * ROW_PITCH


# ---------------------------------------------------------------- the glasses
def glass24(colours=LCD):
    """One line of 24 characters, the glass of all models but the PC-1245."""
    return kit.Glass(GLASS, (283, 278), (12.78, 14.2), (11.7, 13.0), 24, 1, cell_pitch=(76.66, 0),
                     marks={n: kit.Mark((a, MARK_Y[0], b, MARK_Y[1])) for n, (a, b) in MARKS.items()}, colours=colours)


def glass16():
    return kit.Glass((233, 198, 1382, 408), (277.5, 289), (10.93, 12.55), (10.0, 11.5), 16, 1, cell_pitch=(65.6, 0),
                     marks={n: kit.Mark((a, 229, b, 259)) for n, (a, b) in MARKS_1245.items()}, colours=LCD)


# ---------------------------------------------------------------- body, bezel
def defs(glass, bezel):
    kit.defs(glass, bezel, extra=kit.gradient("frameGrad", ("#b9c1c6", "#a3abb0", "#aeb6ba"))
             + kit.gradient("maskGrad", ("#8c8c80", "#747568", "#6c6d62")))


def body(M):
    kit.plate(PLATE, M["alu"], radius=34, areas=[(a, M["tint"]) for a in M["areas"]], edge="#77797a", light="#ffffff")


def bezel(M):
    """The sunk bezel: its walls dark above, bright below, the face with the rule under the name."""
    x0, y0, x1, y1 = SUNK
    bx0, by0, bx1, by1 = BEZEL
    kit.rect((x0 - 5, y0 - 4, x1 + 4, y1), rx=20, fill="#5e5f5c", fill_opacity="0.7", filter="url(#soft2)")
    kit.rect((x0, y0, x1, y1 + 2), rx=16, fill="#e9eaea")
    kit.path(f"M{x0 + 3},{y1 - 14} V{y0 + 16} Q{x0 + 3},{y0 + 2} {x0 + 18},{y0 + 2}", "#8e9294", 5)
    kit.path(f"M{x1 - 3},{y1 - 14} V{y0 + 16} Q{x1 - 3},{y0 + 2} {x1 - 18},{y0 + 2}", "#a5a9ab", 5)
    kit.rect(BEZEL, rx=5, fill="url(#bezelGrad)")
    kit.rect((bx0 - 12, by0 - 4, bx1 + 12, by0 + 19), rx=7, fill="#2f2c23", fill_opacity="0.9", filter="url(#soft2)")
    kit.rect((bx0, BEZEL_RULE - 3, bx1, BEZEL_RULE + 2), fill="#eee2d2")
    kit.rect((bx0, by1 - 20, bx1, by1 - 14), fill="#ecd9c6", fill_opacity="0.85")
    kit.rect((bx0, by1 - 13, bx1, by1), fill="#7c6a5c", fill_opacity="0.45")


def window(frame, fill="url(#frameGrad)"):
    """The metal mask of the window, raised: bright above, its shadow below."""
    x0, y0, x1, y1 = frame
    kit.rect((x0 - 3, y0 + 4, x1 + 4, y1 + 16), rx=10, fill="#0d0b08", fill_opacity="0.75", filter="url(#soft2)")
    kit.rect(frame, rx=12, fill=fill)
    kit.path(f"M{x0 + 4},{y0 + 14} Q{x0 + 4},{y0 + 3} {x0 + 14},{y0 + 3} H{x1 - 14} Q{x1 - 4},{y0 + 3} {x1 - 4},{y0 + 14}",
             "#f4f6f7", 5, stroke_opacity="0.85")


def name_and_slogan(M):
    if not realname.draw(M["name_ink"], M["bezel_ink"], at=(170, 108), rim=("#4a4238", 4)):
        kit.label(170, 113, M["name"], 45, M["name_ink"], "geo", width=390, anchor="start")
    kit.label(2206, 478, "MEMORY SAFE GUARD / AUTO POWER OFF", 20, M["bezel_ink"], width=576, anchor="end", stroke=0.4)


def recess(g):
    """The glass lies deep in its window: dark edges at the left and below."""
    x0, y0, x1, y1 = g.box
    kit.rect((x0, y1 - 16, x1, y1), rx=5, fill="#10130e", fill_opacity="0.8")
    kit.rect((x0, y0, x0 + 12, y1), rx=5, fill="#10130e", fill_opacity="0.35")


def memory_table():
    """What stands beside the PC-1245's window."""
    ink = "#25261f"
    kit.path("M1433,207 H2151 V403 H1433 Z M1433,258 H2151 M1433,308 H2151 M1790,258 V308", ink, 3)
    text = lambda x0, x1, y, t: kit.label((x0 + x1) / 2, y, t, 22, ink, width=x1 - x0, stroke=0.6)   # noqa: E731
    text(1659, 1919, 232.5, "RAM 2.2K BYTE")
    text(1521, 1704, 283, "1486 STEPS")
    text(1856, 2079, 283, "26 MEMORIES")
    text(1449, 1650, 334, "FREE STEPS")
    text(1938, 2016, 334, "MEM")
    text(1449, 1724, 377.5, "FREE MEMORIES")
    text(1837, 2011, 377.5, "(MEM-6)/8")
    kit.path("M1668,334 H1920 M1737,377.5 H1819", ink, 2.6, stroke_dasharray="20 9")
    for y in (334, 377.5):
        kit.rect((2031, y - 15, 2131, y + 15), rx=3, fill="none", stroke=ink, stroke_width="2.5")
        kit.label(2081, y, "ENTER", 18, ink, width=84, stroke=0.6)


# ---------------------------------------------------------------- the switch
def switch(name, frame, sliders, position, height=34):
    """A slide switch in its frame (x, y, w, h), a ridge `height` high at the position's centre."""
    x, y, w, h = frame
    layer(f"switch-{name}")
    kit.rect((x + 1, y + 1, x + w - 1, y + h - 1), rx=13, fill="#33291f")
    kit.rect((x + 7, y + 6, x + w - 7, y + h - 6), rx=8, fill="#100d0a")
    kit.rect((x + 14, y + 12, x + w - 14, y + h - 12), rx=3, fill="#34332f")
    kit.rect((x + 14, y + 12, x + w - 14, y + 22), fill="#000", fill_opacity="0.5")
    a, b = sliders[position] - height / 2, sliders[position] + height / 2
    kit.rect((x + 10, a + 5, x + w - 10, b + 6), rx=5, fill="#000", fill_opacity="0.65")
    kit.rect((x + 10, a, x + w - 10, b), rx=5, fill="#4a443b")
    kit.rect((x + 11, a, x + w - 11, a + 4), rx=2, fill="#8d8677")
    kit.rect((x + 11, b - 10, x + w - 11, b), rx=4, fill="#2a2620")
    end()


def switch_print():
    layer("switch-print")
    kit.rect((2287, 119, 2369, 308), fill="none", stroke=PRINT, stroke_width="4.5")
    kit.rect((2287, 318, 2369, 359), fill="#a5a49d", stroke=PRINT, stroke_width="4.5")
    kit.label(2328, 143, "ON", 23, PRINT, width=50, stroke=0.7)
    for p, w in (("rsv", 68), ("pro", 68), ("run", 66)):
        kit.label(2328, SLIDER_Y[p] + 1.5, p.upper(), 26, PRINT, width=w, stroke=0.7)
    kit.label(2328, 339, "OFF", 24, PRINT, width=62, stroke=0.7)
    kit.path("".join(f"M2369,{y} H2382 " for y in SLIDER_Y.values()), PRINT, 4.5)
    end()


def switch_panel():
    """The PC-1245's: light print on a dark panel."""
    layer("switch-print")
    kit.rect((2280, 47, 2492, 531), fill="#2b2119")
    kit.path("M2379,137 H2357 V261 H2383 M2357,204 H2383 M2383,319 H2357 V383 H2376", WHITE, 5)
    for x0, x1, y, t in ((2391, 2451, 136, "ON"), (2285, 2348, 204, "PRO"), (2285, 2349, 261, "RUN"), (2386, 2461, 383, "OFF")):
        kit.label((x0 + x1) / 2, y, t, 25, WHITE, width=x1 - x0, stroke=0.7)
    end()


# ---------------------------------------------------------------- keys
def cap(ident, cx, cy, size, scheme, legend=None):
    """A key well of `size` around (cx, cy) with its cap seen from straight above: the face, the lit front edge.
    `scheme`: face, lit edge, legend; `legend(x, y, colour)` draws around the face's middle."""
    w, h = size
    x, y = round(cx - w / 2, 1), round(cy - h / 2, 1)
    face, lit, ink = scheme
    left, right, top, foot = (16, 14, 14, 13) if h > 100 else (11, 15, 13, 11)
    fx, fy, fw, fh = x + left, y + top, w - left - right, h - top - foot
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    box = lambda a, b, c, d, **kw: kit.rect((a, b, a + c, b + d), **kw)   # noqa: E731
    box(x + 2, y + 4, w, h, rx=13, fill="#000", fill_opacity="0.3", filter="url(#soft2)")
    box(x, y, w, h, rx=13, fill="#2f2822")
    box(x + 5, y + 3, w - 10, h - 9, rx=9, fill="#120f0c")
    box(fx + 1, fy + fh - 6, fw - 1, 10, rx=3, fill="#241d17")
    box(fx, fy, fw, fh, rx=3, fill=face)
    box(fx, fy, fw, fh, rx=3, fill="url(#capShade)")
    box(fx + 1, fy + fh - 5, fw - 2, 4, rx=2, fill=lit)
    box(fx + 1, fy, fw - 2, 2.5, fill=lit, fill_opacity="0.5")
    if legend:
        legend(fx + fw / 2, fy + fh / 2, ink)
    emit("</g>")


def narrow(text, width, size=37, stroke=1.6):
    """The function keys' and ENTER's narrow legends."""
    return lambda x, y, ink: kit.label(x, y, text, size, ink, "cond", width=width, stroke=stroke)


def wide(text, size, stretch=1.24, stroke=1.4, width=None):
    """The letters and digits: a wide Helvetica."""
    return lambda x, y, ink: kit.label(x, y, text, size, ink, stretch=stretch, stroke=stroke, width=width)


def strokes(d, width):
    """A legend drawn as strokes, `d` a path around the origin."""
    return lambda x, y, ink: kit.path(d, ink, width, at=(x, y))


def arrow(up):
    """The cursor keys' upright arrows: a thin stem, a broad head."""
    k = -1 if up else 1
    return lambda x, y, ink: kit.path(f"M-3.5,{-21 * k} H3.5 V{3 * k} H12 L0,{21 * k} L-12,{3 * k} H-3.5 Z", fill=ink, at=(x, y))


# SHIFT as engraved, its strokes measured on a close-up: no font has its narrow, evenly thin letters.
SHIFT_LEGEND = ("M-28.6,-9.6 C-28.8,-15 -31,-17.8 -35.6,-17.8 C-40,-17.8 -42.4,-15 -42.4,-10.4 "
                "C-42.4,-1.5 -27.9,-1.5 -27.9,8.8 C-27.9,14.6 -30.6,17.8 -35.4,17.8 C-40.4,17.8 -43,14.4 -43.1,7.6 "
                "M-20.7,-19.5 V19.5 M-7.3,-19.5 V19.5 M-20.7,-0.9 H-7.3 M1,-19.5 V19.5 "
                "M10,19.5 V-17.8 H23.4 M10,0 H23.4 M27,-17.8 H44.8 M35.7,-17.8 V19.5")
DIGITS = {
    "div": strokes("M-20,26 L20,-26", 7), "plus": strokes("M-29,0 H29 M0,-27 V27", 7.5), "minus": strokes("M-29,0 H29", 7.5),
    "mul": strokes("M0,-27 V27 M-26,-14 L26,14 M-26,14 L26,-14", 7),
    "dot": lambda x, y, ink: emit(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="11.5" fill="{ink}"/>'),
    "0": wide("O", 48, 1.12, 2.6),
    "cce": lambda x, y, ink: kit.words(x, y, [("C", dict(width=41)), ("L", dict(width=29))], 43, ink, gap=0.24, stroke=3.4)}


def keys(M):
    """Draws the keys; returns where each stands: {id: (x, row)}."""
    layer("keys")
    at, caps = {}, M["caps"]

    def put(ident, x, r, size, scheme, legend=None):
        at[ident] = (x, r)
        cap(ident, x, row_y(r), size, caps[scheme], legend)

    pic = lambda kind: lambda x, y, ink: icon(kind, x, y, 37, ink)   # noqa: E731
    for i, (n, legend) in enumerate((
            ("def", narrow("DEF", 78)), ("shift", strokes(SHIFT_LEGEND, 3.6)), ("down", arrow(False)), ("up", arrow(True)),
            ("left", pic("left")), ("right", pic("right")), ("brk", narrow("BRK", 80, stroke=2.4)))):
        put(n, func_x(i), 0, FUNC, "orange" if n == "shift" else "grey", legend)
    for r, row in enumerate(("QWERTYUIOP", "ASDFGHJKL=", "ZXCVBNM")):
        for i, ch in enumerate(row):
            put("eq" if ch == "=" else ch.lower(), letter_x(i), r + 1, LETTER, "grey",
                strokes("M-21,-9 H21 M-21,9 H21", 5) if ch == "=" else wide(ch, 35, stroke=1, width=46 if ch == "W" else None))
    put("spc", letter_x(7), 3, LETTER, "grey")
    put("enter", ENTER_X, 3, ENTER, "grey", narrow("ENTER", 136, 38))
    for r, row in enumerate((("7", "8", "9", "cce"), ("4", "5", "6", "div"), ("1", "2", "3", "mul"),
                             ("0", "dot", "plus", "minus"))):
        for i, n in enumerate(row):
            put(n, num_x(i), r, NUM, "red" if n == "cce" else "brown", DIGITS.get(n) or wide(n, 50, 1.22, 2.6))
    end()
    return at


# ---------------------------------------------------------------- the printed symbols
def symbol(x, y, text, ink=SHIFT_INK, narrower=1):
    """One shift symbol around (x, y); `narrower` is for P<->NP."""
    if text == "Exp":       # an open-face E, an italic x, an upright p
        kit.label(x - 25, y, "E", 27, ink, width=19, stroke=1)
        kit.path("M-34,-13.5 V13.5 M-28.5,-13.5 V13.5", ink, 3.6, at=(x, y))
        kit.path("M-7,12 C1,10 6,-7 14,-6 M-4,-6 C3,-8 4,14 13,11", ink, 2.6, at=(x, y))
        kit.path("M20,-6 V20 M20,-1 C24,-8 36,-8 36,3 C36,14 24,14 20,8", ink, 2.6, at=(x + 1, y))
    elif text == "P-NP":
        k = narrower
        kit.label(x - 54 * k, y, "P", 25, ink, width=20 * k, stroke=0.4)
        kit.path("M-35,0 L-22,-7.5 V-2 H-14 V-7.5 L-1,0 L-14,7.5 V2 H-22 V7.5 Z", fill=ink, at=(x + 2, y), scale=k)
        kit.label(x + 36 * k, y, "NP", 25, ink, width=54 * k, stroke=0.4)
    elif text == "pi":
        kit.path("M-17,-9 C-13,-13 -9,-12 -4,-12 H17 M-6,-12 C-6,0 -8,8 -13,13 M7,-12 V5 C7,13 11,14 16,10", ink, 3.6, at=(x, y))
    elif text == "sqrt":
        kit.path("M-22,3 L-15,-1 L-9,12 L2,-12 H23", ink, 3, at=(x + 1, y))
    elif text in ("caret", "lt", "gt"):
        d = {"caret": "M-13,9 L0,-9 L13,9", "lt": "M13,-11 L-12,0 L13,11", "gt": "M-13,-11 L12,0 L-13,11"}[text]
        kit.path(d, ink, 2.6, at=(x, y))
    elif text == '"':
        kit.path("M-6,-9 V7 M6,-9 V7", ink, 4, at=(x, y))
    elif text in ("(", ")"):
        k = 1 if text == "(" else -1
        kit.path(f"M{4 * k},-14 Q{-7 * k},0 {4 * k},14", ink, 2.6, at=(x, y))
    elif text in (":", ";", ","):
        dots = "" if text == "," else "M-3,-11 h6 v6 h-6 Z "
        tail = "M-3,5 h6 v6 h-6 Z" if text == ":" else "M-3.5,3 H3.5 V8 L-1,14 H-3 L0,9 H-3.5 Z"
        kit.path(dots + tail, fill=ink, at=(x, y - 5 if text == "," else y))
    else:
        kit.label(x, y, text, 26, ink, stroke=0.4, width={"DEL": 75, "INS": 67, "CA": 55, "¥": 24, "@": 28}.get(text),
                  stretch=1.0)


def printed_text(M, at):
    layer("print-text")
    for key, text in M["symbols"].items():
        x, r = at[key]
        x -= 3.5                                # the print stands a little left of its keys
        if text in WORDS_1245.values():
            kit.label(x, PRINT_Y[r], text, 23, SHIFT_INK, stroke=0.4, stretch=1.1)
        else:
            symbol(x, (NUM_PRINT_Y if x > NUM_X - 9 else PRINT_Y)[r], text, narrower=0.8 if "a" in M["symbols"] else 1)
    kit.label(at["brk"][0], PRINT_Y[0], "ON", 28, PRINT, width=62, stroke=0.7)
    if "a" in M["symbols"]:
        kit.label(at["spc"][0], 1262, "SPC", 24, PRINT, width=65, stroke=0.7)
    else:
        kit.label(at["spc"][0] + 4, PRINT_Y[3], "SPC", 28, PRINT, width=80, stroke=0.7)
    end()


# ---------------------------------------------------------------- the plate
def draw(model, state):
    M = MODELS[model]
    small = model == "1245"
    g = glass16() if small else glass24()
    defs(g, M["bezel"])
    body(M)
    if small:
        layer("print-lines")
        kit.path("".join(f"M69,{y} H2492 " for y in (710, 894.5, 1077.5, 1279)), "#2e3130", 4)
        end()
    layer("display")
    bezel(M)
    window((171, 170, 2208, 436), "url(#maskGrad)") if small else window(FRAME)
    if small:
        memory_table()
    name_and_slogan(M)
    kit.glass(g, state)
    recess(g)
    end()
    switch_panel() if small else switch_print()
    mode = kit.Switch("mode", SWITCH, tuple(M["sliders"]), "run")
    switch("mode", SWITCH, M["sliders"], mode.at(state))
    printed_text(M, keys(M))
    return kit.Plate((W, H), g, [mode])


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
