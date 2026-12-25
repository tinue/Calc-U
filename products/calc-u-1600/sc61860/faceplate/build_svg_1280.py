#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVGs of the clamshells: the PC-1280, the Japanese PC-1280 and the PC-1285, opened.

The lid with the display above, the keyboard below, the hinge between them. The PC-1280 is black with a hatched lid; the
Japanese one has a blue rule with 倍精度 in place of the red one with DOUBLE PRECISION 20, a カナ key for SML, two keys
more for the voicing signs and the long sound, and the Japanese signs beside some keys. The PC-1285 is the run-time
machine: white, with a keyboard of its own (eight program keys, YES, NO, a calculator's block) and two holes, IN and OUT,
whose buttons a pen reaches. All three have the same glass. The fonts, the caps, the glass and the command line are in
tools/faceplate/platekit.py, the letters of DOUBLE PRECISION 20 in build_svg_1475.py.

Geometry: in pixels of a flat scan of each machine (615 x 640 for the PC-1280 and the PC-1285), K canvas units to a pixel;
the keys lie on exact grids. The scan of the Japanese machine is 3 % wider: its keys lie on the PC-1280's grid when it is
narrowed. The dot grid is fitted to the lit text. The indicators are those of the LCD matrix in the PC-1280's service
manual (p. 10), whose places agree with the unlit indicators that show on the scans, and with the lit DEG, RUN, SML, CAL.

Layers (bottom to top):
  case          the lid's and the keyboard's case, the hinge, the lid's catch
  body          the lid's and the keyboard's plates
  print-areas   the lid's hatching and stripes, the tinted areas of the keyboard
  lighting      the plates' shading and edges
  print-lines   the printed frames
  print-text    printed labels
  display       the window, the glass, dots, indicators (off unless lit)
  keys          key wells, caps and cap labels; data-x/y/w/h = the key well
  print-japanese  the Japanese PC-1280's signs

Usage: build_svg_1280.py [--model 1280|1280j|1285] [--text 'line 1|line 2'] [--cursor ROW,COL]
                         [--segments SHIFT,DE,G,RUN | all] [--segments-art] [--list] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json. Without --text, --cursor and --segments the LCD is off:
the faceplate. --segments-art: every indicator lit on a clear ground in place of the faceplate.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_svg_1475  # noqa: E402
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from platekit import Mark, emit, end, icon_legend, layer, sign, sign_legend, text_legend  # noqa: E402

W, H = 2592, 2698
K = W / 615                                     # canvas units to a pixel of the scan
KANJI = "年月日円倍精度字"                         # beyond svgkit.JAPANESE

# ---------------------------------------------------------------- models
BLACK = dict(
    japanese=False, name=(50, 255, 12.4, 100), name_ink="#e2e4e8", accent="#dd604c",
    case=("#1c1a19", "#2b2928"), rod=("#0b0a0a", "#4a4341", "#181514"), barrel=("#1c1a19", "#292625", "#5f5856", "#1c1a19"), edge="#5a5e60",
    lid="#3d4042", hatch="#26282a", hatch_width=0.42, mask="#7a7a7f", frame=("#c6c9ce", 3.4), frame_box=(32.6, 23.3, 585, 160.5),
    mask_box=(50.9, 34.6, 566.9, 148.8), guard=(346.9, 530.5, 135.2, 6.0, "#d5d6d8"), body="#414446",
    line="#93989a", ink="#d3d5d6", shift_ink="#c08f4c", keys={
        #         face       light      skirt      legend
        "dark":   ("#565653", "#6d6d69", "#33322f", "#f3f3f0"), "blue": ("#565653", "#6d6d69", "#33322f", "#6f9fe4"),
        "light":  ("#bdbdb6", "#d2d2cc", "#8a8983", "#35363a"), "orange": ("#e9a23c", "#f5bd68", "#a96f1c", "#fbf3e2"),
        "red":    ("#ee5d5b", "#f98785", "#a93a38", "#fdf2ee")})
WHITE = dict(
    japanese=False, name=(48.3, 21.6, 11.4, 92), name_ink="#4d4e60", accent="#c4566c",
    case=("#c9bfba", "#dcd2cd"), rod=("#6d7073", "#ffffff", "#a9acad"), barrel=("#bdb2ad", "#f6eeea", "#e2d8d3", "#a89d98"), edge="#a59c97",
    lid="#8384a3", hatch="#b3b3c6", hatch_width=0.36, mask="#57585d", frame=("#cdcfd9", 1.7), frame_box=(31.1, 32.9, 582.6, 148.9),
    mask_box=(47.6, 37.2, 566.2, 144.1), guard=(359.7, 496.6, 274.2, 4.7, "#74759a"), body="#f0eeeb",
    line="#c3bcb6", ink="#55565a", keys={
        "white": ("#ece7dd", "#fbf8f2", "#b9b0a6", "#4e4f52"), "grey": ("#b4b0ab", "#cbc7c2", "#827c76", "#3a3b3f"),
        "blue":  ("#a6a9c4", "#c0c3dc", "#74769a", "#2b2c3a")})
MODELS = {"1280": dict(BLACK, label="Calc-U-1280"),
          "1280j": dict(BLACK, label="Calc-U-1280", japanese=True, accent="#5570c4", lid="#3a3d3d", body="#3f4242",
                        shift_ink="#c68a45"),
          "1285": dict(WHITE, label="Calc-U-1285")}

# ---------------------------------------------------------------- geometry (scan pixels)
LID, LID_CASE = (9, 7.5, 606.5, 303.6), (3.5, 3.5, 611.5, 309)
BASE, BASE_CASE = (8, 336.5, 606, 627), (2.5, 331, 613, 637)
LX, LY = [35.9 + 36.2 * i for i in range(10)], [472.3 + 43.4 * i for i in range(4)]     # the letter keys' centres
NX = [407.2 + 54.3 * i for i in range(4)]                                                # the numeric block's
FX, CX, FY = [43.7 + 51.7 * i for i in range(5)], (303.1, 355.1), (384.8, 428.6)         # the function keys', the cursor keys'
LETTER, NUMBER, FUNC, ENTER = (24.6, 24.5), (38.2, 26.5), (38.3, 22.5), (61.3, 24.5)     # wells
# the PC-1285
MX, MY = [343.5 + 56.8 * i for i in range(5)], [441.8 + 52.3 * i for i in range(4)]
PX, PY = [80.2 + 54.5 * i for i in range(4)], (493.5, 548.4)

# The glass: 2 x 24 characters of 5 x 7 dots, a cell every 6 pitches.
GLASS = (85.6, 48.2, 530.2, 121.4)
PITCH = (2.882, 3.03)
DOTS, CELL = (102.2, 61.0), (17.29, 23.7)
TOP_INK, FOOT_INK = (51.6, 58.6), (109.8, 116.6)
TOP = {"BUSY": (103, 122), "DBL": (154.5, 169), "DEF": (189, 203.5), "SHIFT": (219.7, 241.7), "KANA": (258.5, 268),
       "SMALL": (275.5, 284), "SML": (293, 307.2), "DE": (396.2, 406), "G": (407, 411.9), "RAD": (413, 426.3),
       "M": (436.3, 444.2), "E": (457.3, 462), "BATT": (481.8, 498.2)}
FOOT = {"CAL": (136, 150.5), "RUN": (171.3, 185.5), "PRO": (205.7, 220), "RSV": (240.3, 254.5), "PRINT": (460, 481.5)}
KINDS = {"KANA": ("kana", "カナ"), "SMALL": ("small", "小"), "M": ("inverted", None), "BATT": ("inverted", None)}


def S(*box):
    """Scan pixels to canvas units."""
    return tuple(round(v * K, 2) for v in box)


def rect(box, **kw):
    kit.rect(S(*box), **kw)


def label(x, y, text, cap, colour, width=None, **kw):
    kit.label(x * K, y * K, text, cap * K, colour, width=width and width * K, **kw)


def lines(d, x, y, colour, width):
    """Strokes in tenths of a pixel around (x, y), their width in canvas units."""
    kit.path(d, colour, round(width / K * 10, 2), at=S(x, y), scale=round(K / 10, 5))


def glass():
    marks = {}
    for row, (y0, y1) in ((TOP, TOP_INK), (FOOT, FOOT_INK)):
        for name, (x0, x1) in row.items():
            kind, text = KINDS.get(name, ("word", None))
            marks[name] = Mark(S(x0, y0, x1, y1), kind, text, 400 if name == "BATT" else 700)
    (px, py), (cx, cy) = PITCH, CELL
    return kit.Glass(S(*GLASS), S(*DOTS), (px * K, py * K), (0.92 * px * K, 0.93 * py * K), 24, 2, cell_pitch=(cx * K, cy * K),
                     marks=marks)


# ---------------------------------------------------------------- lid, hinge and keyboard plate
def bodies(m, lid_areas, base_areas):
    """The two halves; the areas: (box, fill)."""
    dark, mid = m["case"]
    layer("case")
    rect((251.5, 0.4, 363, 8), rx=5, fill=dark)                       # the catch
    rect((1, 110, 8, 284), rx=5, fill=dark)                           # the socket's cover
    rect(LID_CASE, rx=22, fill=dark)
    emit(f'<path d="M{S(18)[0]},{S(320)[0]} L{S(2.5)[0]},{S(333)[0]} V{S(622)[0]} Q{S(2.5)[0]},{S(632)[0]} {S(14)[0]},'
         f'{S(637.5)[0]} H{S(601)[0]} Q{S(613)[0]},{S(632)[0]} {S(613)[0]},{S(622)[0]} V{S(333)[0]} L{S(597)[0]},{S(320)[0]} Z" '
         f'fill="{dark}"/>')
    rect((251, 632, 363, 637.5), rx=3, fill=mid)                      # the catch's recess
    rect((90, 306, 527, 336), fill=dark)
    rect((111, 311, 504.5, 333.4), rx=6, fill="url(#rodGrad)")
    for x0, x1, seam in ((18.2, 92.7, 61), (524.5, 597, 553.5)):
        rect((x0, 308, x1, 332.5), rx=5, fill="url(#barrelGrad)", stroke=m["edge"], stroke_width="1.2")
        rect((seam, 308, seam + 0.5, 332.5), fill="#000", fill_opacity="0.45")
    for x0, x1 in ((94.5, 103.5), (513.5, 522.5)):
        rect((x0, 312, x1, 330), rx=4, fill="#000", fill_opacity="0.4")
    end()
    layer("body")
    rect(LID, id="lid", rx=14, fill=m["lid"])
    rect(BASE, id="plate", rx=14, fill=m["body"])
    end()
    layer("print-areas")
    for half, areas in (("lid", lid_areas), ("base", base_areas)):
        emit(f'<g clip-path="url(#{half}-shape)">')
        for box, fill in areas:
            rect(box, fill=fill)
        emit("</g>")
    end()
    layer("lighting")
    for box in (LID, BASE):
        rect(box, rx=14, fill="url(#aluLight)", fill_opacity="0.55")
        rect(box, rx=14, fill="none", stroke=m["edge"], stroke_width="2.4")
    end()


def window(m, g, state):
    layer("display")
    colour, width = m["frame"]
    rect(m["frame_box"], rx=2.6 * K, fill="none", stroke=colour, stroke_width=round(width * K, 1))
    rect(m["mask_box"], rx=5, fill=m["mask"])
    x0, y0, x1, y1 = GLASS
    rect((x0 - 0.9, y0 - 0.9, x1 + 0.9, y1 + 0.9), rx=8, fill="#1a1a18")
    kit.glass(g, state, shadow=20)
    a, b, y, cap, ink = m["guard"]
    label((a + b) / 2, y, "MEMORY SAFE GUARD / AUTO POWER OFF", cap, ink, width=b - a)
    end()


def frame(box, foot, colour, width=1.0):
    """A printed frame with its filled head, which ends at `foot`."""
    x0, y0, x1, y1 = box
    rect((x0 + width / 2, y0 + width / 2, x1 - width / 2, y1 - width / 2), fill="none", stroke=colour,
         stroke_width=round(width * K, 1))
    rect((x0, y0, x1, foot), fill=colour)


# ---------------------------------------------------------------- keys
def well(centre, size):
    return S(centre[0] - size[0] / 2, centre[1] - size[1] / 2, *size)


def narrow(text, width, cap=9.6, **kw):
    return text_legend(text, cap * K, family="cond", width=width * K, stroke=kw.pop("stroke", 1.2), **kw)


def wide(text, cap, stretch=1.2, stroke=1.6):
    return text_legend(text, cap * K, stretch=stretch, stroke=stroke)


def memory(name, cap, width):
    """M with a sign as wide as the letter, `width` in all."""
    def legend(x, y, ink):
        w = width * K
        kit.label(x - w / 2, y, "M", cap * K, ink, weight=700, width=0.47 * w, anchor="start")
        sign(name, x + 0.27 * w, y, 0.47 * w, ink)
    return legend


# The PC-1280's cards, 100 units high.
SUITS = {"♠": "M0,-50 C6,-28 38,-10 38,14 C38,34 14,36 6,22 L14,50 H-14 L-6,22 C-14,36 -38,34 -38,14 C-38,-10 -6,-28 0,-50 Z",
         "♥": "M0,48 C-8,22 -42,4 -42,-22 C-42,-48 -8,-52 0,-26 C8,-52 42,-48 42,-22 C42,4 8,22 0,48 Z",
         "♦": "M0,-50 L36,0 L0,50 L-36,0 Z",
         "♣": "M0,-50 C26,-50 26,-22 13,-12 C24,-20 44,-12 42,8 C40,28 14,28 6,14 L14,50 H-14 L-6,14 "
              "C-14,28 -40,28 -42,8 C-44,-12 -24,-20 -13,-12 C-26,-22 -26,-50 0,-50 Z"}


def symbol(ch, x, y, ink):
    """A SHIFT symbol above its key."""
    if ch in SUITS:
        kit.path(SUITS[ch], fill=ink, at=S(x, y), scale=round(0.074 * K, 4))
    elif ch in "∧<>\\[]":
        d = {"∧": "M-31,37 L0,-37 L31,37", "<": "M38,-35 L-38,0 L38,35", ">": "M-38,-35 L38,0 L-38,35",
             "\\": "M-40,-36 L42,36", "[": "M17,-40 H-13 V40 H17", "]": "M-17,-40 H13 V40 H-17"}[ch]
        lines(d, x, y, ink, 4.2)
    elif ch == "'":                              # an apostrophe in its character cell
        lines("M-13,-34 H-30 V36 H30 V-34 H13 M0,-40 V-22", x, y, ink, 4)
    elif ch == ":":
        for dy in (-3, 3):
            emit(f'<circle cx="{x * K:.1f}" cy="{(y + dy) * K:.1f}" r="{0.95 * K:.1f}" fill="{ink}"/>')
    elif ch == "π":
        lines("M-44,-20 Q-40,-33 -26,-33 H46 M-15,-33 Q-15,8 -32,36 M18,-33 V20 Q18,37 42,32", x, y, ink, 4.6)
    elif ord(ch) > 0x3000:
        label(x, y, ch, 7.6, ink, family="jp", stroke=0.9)
    else:
        label(x, y, ch, 7.4, ink, stroke=0.6)


def keys_1280(m):
    schemes, jp = m["keys"], m["japanese"]

    def key(ident, centre, size, scheme, legend=None):
        kit.key(ident, well(centre, size), schemes[scheme], legend)

    def operator(big, small):
        return lambda x, y, ink: (sign(big, x - 15, y, 50 if big == "div" else 48, ink), sign(small, x + 34, y + 9, 36, ink))

    def signs(x, y, ink):                        # the voicing signs and the comma
        kit.path("M-40,-22 q11,4 13,15 M-23,-22 q11,4 13,15", ink, 6.5, at=(x, y))
        kit.path("M-2,2 a6.5,6.5 0 1 1 9,6 q-1,12 -10,16 q5,-8 4,-14 a6,6 0 0 1 -3,-8 Z", fill=ink, at=(x, y))
        emit(f'<circle cx="{x + 31:.1f}" cy="{y - 11:.1f}" r="7.5" fill="none" stroke="{ink}" stroke-width="4.5"/>')

    layer("keys")
    arrow = lambda sg: lambda x, y, ink: kit.path(   # noqa: E731  (a stem and a broad head)
        f"M-3.6,{-22 * sg} H3.6 V{5 * sg} H13 L0,{23 * sg} L-13,{5 * sg} H-3.6 Z", fill=ink, at=(x, y))
    key("off", (FX[0], FY[0]), FUNC, "dark", narrow("OFF", 21))
    key("brk", (FX[1], FY[0]), FUNC, "dark", narrow("ON", 15.3))
    key("def", (FX[0], FY[1]), FUNC, "dark", narrow("DEF", 20.4))
    key("shift", (FX[1], FY[1]), FUNC, "orange", narrow("SHIFT", 27))
    if jp:
        key("kana", (FX[2], FY[1]), FUNC, "dark", text_legend("カナ", 9.4 * K, family="jp", width=23 * K, stroke=1.2))
        key("dakuten", (FX[3], FY[1]), FUNC, "dark", signs)
        key("chouon", (FX[4], FY[1]), FUNC, "dark", sign_legend("minus", 48))
    else:
        key("sml", (FX[2], FY[1]), FUNC, "dark", narrow("SML", 22.8))
    key("down", (CX[0], FY[0]), FUNC, "dark", arrow(1))
    key("up", (CX[1], FY[0]), FUNC, "dark", arrow(-1))
    key("left", (CX[0], FY[1]), FUNC, "dark", icon_legend("left", 36))
    key("right", (CX[1], FY[1]), FUNC, "dark", icon_legend("right", 36))
    for i, (ident, scheme, legend) in enumerate((
            ("cal", "dark", narrow("CAL", 21.4)), ("basic", "dark", narrow("BASIC", 27)),
            ("pct-right", "dark", wide("%", 9.4, 1.0)), ("cce", "red", narrow("C·CE", 23.6, 9.2, weight=700, stroke=0)))):
        key(ident, (NX[i], FY[0]), FUNC, scheme, legend)
    for i, (ident, legend) in enumerate((
            ("cm", text_legend("CM", 8.8 * K, weight=700, width=20 * K)), ("rm", text_legend("RM", 8.8 * K, weight=700, width=19 * K)),
            ("mminus", memory("minus", 8.8, 20.8)), ("mplus", memory("plus", 8.8, 20.8)))):
        key(ident, (NX[i], FY[1]), FUNC, "blue", legend)
    top = [("exclam", wide("!", 10.4)), ("quote", lambda x, y, ink: kit.path(
        "M-13,-19 h7 l-1.5,17 h-4 Z M6,-19 h7 l-1.5,17 h-4 Z", fill=ink, at=(x, y))), ("hash", wide("#", 10)),
        ("dollar", wide("$", 9.8, 1.1)), ("semicolon", lambda x, y, ink: kit.label(x, y - 5, ";", 52, ink, weight=700)),
        ("comma", lambda x, y, ink: kit.label(x, y - 34, ",", 66, ink, weight=700)), ("pct", wide("%", 10, 1.05)),
        ("sqrt", sign_legend("sqrt", 44)), ("lpar", text_legend("(", 44, stroke=0.8)), ("rpar", text_legend(")", 44, stroke=0.8))]
    for i, (ident, legend) in enumerate(top):
        key(ident, (LX[i], LY[0]), LETTER, "light", legend)
    for r, row in enumerate(("QWERTYUIOP", "ASDFGHJKL=", "ZXCVBNM ")):
        for i, ch in enumerate(row):
            legend = None if ch == " " else sign_legend("eq", 46) if ch == "=" else wide(ch, 10, 1.16)
            key({"=": "eq", " ": "spc"}.get(ch, ch.lower()), (LX[i], LY[r + 1]), LETTER, "light", legend)
    key("enter", ((LX[8] + LX[9]) / 2, LY[3]), ENTER, "light", narrow("ENTER", 41.5, 10.4))
    numbers = [("7", "8", "9", "div"), ("4", "5", "6", "mul"), ("1", "2", "3", "minus"), ("0", "dot", "eq-right", "plus")]
    drawn = {"div": operator("div", "slash"), "mul": operator("times", "ast"), "minus": sign_legend("minus", 58),
             "plus": sign_legend("plus", 58), "eq-right": sign_legend("eq", 58), "dot": sign_legend("dot", 76)}
    for r, row in enumerate(numbers):
        for i, ident in enumerate(row):
            key(ident, (NX[i], LY[r]), NUMBER, "dark", drawn.get(ident) or wide(ident, 11.8, 1.28, 2))
    end()


def light_key(ident, centre, size, scheme, legend=None, radius=2.2):
    """A key of the PC-1285: a cap in the plate's colour with a dark line around it, in a shallow light well."""
    x, y, w, h = (round(v, 1) for v in well(centre, size))
    top, light, skirt, ink = scheme
    rad = radius * K
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    r = lambda inset, more, dy=0, dh=0: emit(   # noqa: E731
        f'<rect x="{x + inset:.1f}" y="{y + inset + dy:.1f}" width="{w - 2 * inset:.1f}" height="{h - 2 * inset + dh:.1f}" '
        f'rx="{max(3, rad - inset * 0.4):.1f}" {more}/>')
    r(0, 'fill="#cdc5bf" stroke="#aaa19a" stroke-width="1.6"')
    r(7, 'fill="#4a4540"')
    r(10.5, f'fill="{skirt}"')
    r(11.5, f'fill="{light}"', 0, -4)
    r(14.5, f'fill="{top}"', 0, -5)
    r(14.5, 'fill="url(#capShade)" fill-opacity="0.45"', 0, -5)
    if legend:
        legend(x + w / 2, y + h / 2 - 1.5, ink)
    emit("</g>")


def keys_1285(m):
    schemes = m["keys"]

    def key(ident, centre, size, scheme, legend=None, **kw):
        light_key(ident, centre, size, schemes[scheme], legend, **kw)

    layer("keys")
    for ident, x, text, width in (("off", 43.6, "OFF", 24.4), ("brk", 95.3, "ON", 18.4)):
        key(ident, (x, 384.4), (37.8, 23.3), "white", text_legend(text, 9 * K, width=width * K, stroke=1))
    bold = lambda text, width: text_legend(text, 10.6 * K, weight=700, width=width * K)   # noqa: E731
    for i, (ident, legend) in enumerate((("cm", bold("CM", 23.4)), ("rm", bold("RM", 22)), ("mminus", memory("minus", 10.6, 24.4)),
                                         ("mplus", memory("plus", 10.6, 24.4)), ("clear", bold("C", 12.4)))):
        key(ident, (MX[i], 385.6), (41, 28.7), "grey", legend)
    rows = [("7", "8", "9", "pct", "ce"), ("4", "5", "6", "mul", "div"), ("1", "2", "3", "plus", "minus"),
            ("0", "dot", None, None, "eq")]
    drawn = {"pct": wide("%", 12.4, 1.12), "ce": text_legend("CE", 12.6 * K, width=21.6 * K, stroke=0.8, family="cond"),
             "mul": sign_legend("times", 64), "dot": sign_legend("dot", 84)}
    drawn |= {n: sign_legend(n, 62) for n in ("div", "plus", "minus", "eq")}
    for r, row in enumerate(rows):
        for i, ident in enumerate(row):
            if ident:
                key(ident, (MX[i], MY[r]), (41.8, 34.2), "white", drawn.get(ident) or wide(ident, 12.4, 1.26, 2))
    key("enter", (485.8, MY[3]), (63.1, 34.2), "blue", narrow("ENTER", 49.6, 11.8, stroke=1.6))
    for r, row in enumerate(("ABCD", "JKLM")):
        for i, ch in enumerate(row):
            key(ch.lower(), (PX[i], PY[r]), (38.5, 27.6), "grey", radius=3.4)
    key("yes", (PX[2] - 0.6, 602.9), (38.5, 27.6), "grey", narrow("YES", 25.2, 10.2, stroke=1.6), radius=3.4)
    key("no", (PX[3] - 0.6, 602.9), (38.5, 27.6), "grey", text_legend("NO", 10.2 * K, width=18.6 * K, stroke=0.6), radius=3.4)
    for ident, x in (("in", 79.3), ("out", 134)):        # holes, their buttons for a pen
        kit.key(ident, well((x, 603), (9.4, 9.4)), ("#aaa6a2", "#c9c3be", "#8b8783", "#000"), style="disc")
    end()


# ---------------------------------------------------------------- print
def print_1280(m):
    line, ink, red, jp = m["line"], m["ink"], m["shift_ink"], m["japanese"]
    grey, green, blue = "#85888a", "#4b9684", "#7288d8"
    layer("print-lines")
    rect((16.9, 352, 596.6, 444.3), fill="none", stroke=line, stroke_width="4")
    frame((18.4, 354, 120.6, 401), 364.8, grey)
    frame((278.4, 354, 380.4, 442.2), 364.6, grey)
    frame((381.6, 353.6, 487, 400), 364.2, green)
    if jp:
        frame((122.4, 397.4, 277, 441.8), 407.6, blue)
    end()
    layer("print-text")
    label(69.5, 359.5, "POWER", 7.4, "#33383a", width=41.6)
    label(433.7, 359, "MODE", 7.4, "#1d4a40", width=32.4)
    label(FX[1], 368.3, "BREAK", 5.3, ink, width=25.4)
    for x, y, t, w in ((NX[0] - 0.3, 409.5, "BS", 14.3), (NX[1] - 0.5, 409.5, "DEL", 20), (NX[2] - 0.6, 409.5, "INS", 17.6),
                       (LX[7] + 1.3, 583.3, "SPC", 21.2)):
        label(x, y, t, 7.5, ink, width=w)
    label(NX[3] - 0.7, 366.6, "CA", 7.4, red, width=14)
    for x, sg in ((304.4, -1), (353.6, 1)):              # to the line's start and end
        kit.path("M-36,-3.8 H2 V-13 L27,0 L2,13 V3.8 H-36 Z M31,-14 h7 v28 h-7 Z", fill=red,
                 at=S(x, 411.2), scale=f"{sg} 1")
    for i, ch in enumerate(f"@'∧{'¥' if jp else chr(92)}:&?π<>"):
        symbol(ch, LX[i] + 0.8, 452.4, red)
    for i, ch in enumerate(("年月日円" if jp else "    ") + "♠♥♦♣[]"):
        if ch != " ":
            symbol(ch, LX[i] + 1, 495.8, red)
    x, y = (LX[8] + LX[9]) / 2 + 1, 583.3               # P<->NP
    label(x - 11.6, y, "P", 7.2, red, stroke=0.6)
    label(x + 7.4, y, "NP", 7.2, red, width=13.6, stroke=0.6)
    kit.path("M-15,0 l10,-7 v5 h10 v-5 l10,7 l-10,7 v-5 h-10 v5 Z", fill=red, at=S(x - 4.7, y))
    if jp:
        label(199.4, 402.7, "ローマ字カナ変換", 6.9, "#252f5e", family="jp", width=66, stroke=0.6)
        label(FX[2], 411.9, "SML", 5.3, red, width=16.4)
    end()


def japanese_signs(m):
    """The signs right of keys, each in its place in a character cell."""
    layer("print-japanese")
    ink = m["ink"]
    cell = "M-32,2 V-36 H32 V36 H-8"
    lines(cell, LX[5] + 18.6, 479.4, ink, 3)
    kit.path("M-14,8 q8,2 8,11", ink, 4, at=S(LX[5] + 18.6, 479.4))
    lines("M-28,40 V-36 H24", LX[8] + 18, 479.2, ink, 3.6)
    lines("M28,-40 V36 H-24", LX[9] + 18.9, 479.2, ink, 3.6)
    lines(cell, NX[1] + 27.4, 610.6, ink, 3)
    lines("M-44,28 a9,9 0 1 0 18,0 a9,9 0 1 0 -18,0", NX[1] + 27.4, 610.6, ink, 3)
    lines("M-34,-38 H34 V38 H-34 Z", NX[3] + 26.4, 610.6, ink, 3)
    emit(f'<circle cx="{(NX[3] + 26.4) * K:.1f}" cy="{610.6 * K:.1f}" r="4.4" fill="{ink}"/>')
    end()


def print_1285(m):
    line, ink = m["line"], m["ink"]
    tint, blue, red = "#cec6c0", "#8485bd", "#d8706b"
    layer("print-lines")
    frame((16.9, 346.8, 123.8, 403.6), 360.8, "#545658", 1.2)
    frame((317.6, 348.2, 541, 405.4), 362.8, blue, 1.4)
    frame((542.4, 348.2, 597.3, 405.4), 362.8, red, 1.4)
    for box in ((317.6, 417.8, 598, 622.8), (54, 570, 160, 621.2), (163.3, 570, 269.4, 621.2)):
        rect(box, fill="none", stroke=line, stroke_width="4")
    for r, y in enumerate((460.4, 514.6)):
        for i in range(4):
            x = PX[i] - 25.9
            frame((x, y, x + 52.4, y + 52.2), y + 14.2, tint, 0.9)
    end()
    layer("print-text")
    label(70.2, 353.9, "POWER", 8.2, "#c2c0be", width=46.4)
    label(428.6, 355.6, "MEMORY", 8.6, "#dcdcec", width=56.2)
    for y, row in ((467.5, "ABCD"), (521.8, "JKLM")):
        for i, ch in enumerate(row):
            label(PX[i] + 0.6, y, ch, 8, ink)
    label(79.6, 585.7, "IN", 8, ink, width=10.8)
    label(134.2, 585.7, "OUT", 8, ink, width=24)
    end()


# ---------------------------------------------------------------- the picture
def badge(m):
    if m["japanese"]:
        for x, ch in ((504.2, "倍"), (530, "精"), (556, "度")):
            label(x, 253, ch, 13.4, m["accent"], family="jp", width=20.8, stroke=3)
        return
    build_svg_1475.BADGE_INK = m["accent"]
    for text, box, stroke, gap in (("DOUBLE", (503, 540.1, 242.2, 249.8), 5.4, 3), ("PRECISION", (489.5, 537.7, 252.3, 259.9), 5.4, 3),
                                   ("20", (539, 565.6, 241.6, 260), 11.5, 5)):
        build_svg_1475.badge_word(text, *S(*box), stroke, gap, 0.22)


def draw(model, state):
    m = MODELS[model]
    g = glass()
    x0, y0, x1, y1 = LID
    white = model == "1285"
    p, stroke = 2.72 * K, m["hatch_width"] * 2.72 * K    # the hatching: lines rising to the right, evenly apart
    rod = m["rod"]
    shapes = []
    for half, box in (("lid", LID), ("base", BASE)):
        x, y, a, b = S(*box)
        shapes.append(f'<clipPath id="{half}-shape"><rect x="{x}" y="{y}" width="{a - x:.2f}" height="{b - y:.2f}" rx="14"/></clipPath>')
    kit.defs(g, japanese=KANJI, extra="\n".join([
        *shapes,
        f'<pattern id="hatch" width="{p:.2f}" height="{p:.2f}" patternUnits="userSpaceOnUse" patternTransform="rotate(-45)">'
        f'<rect width="{p:.2f}" height="{stroke:.2f}" fill="{m["hatch"]}"/></pattern>',
        kit.gradient("rodGrad", (rod[0], rod[0], rod[1], rod[2])), kit.gradient("barrelGrad", m["barrel"])]))
    if white:
        lid_areas = [((x0, y0, x1, 210.4), "url(#hatch)"), ((x0, 210.4, x1, 231.8), "#c5c3c6"), ((x0, 231.8, x1, y1), "#e7e8e3")]
        base_areas = [((*BASE[:3], 410.6), "#cdc5bf")]
    else:
        lid_areas = [((x0, y0, x1, 233.2), "url(#hatch)"), ((x0, 233.2, x1, 273.6), "#212223"),
                     ((x0, 267.8, x1, 272.2), m["accent"])]
        base_areas = []
    bodies(m, lid_areas, base_areas)
    (print_1285 if white else print_1280)(m)
    layer("print-lid")
    x, y, cap, width = m["name"]
    if not realname.draw(m["name_ink"], at=(x * K, y * K)):
        label(x, y, m["label"], cap, m["name_ink"], family="geo", width=width, anchor="start")
    elif white:
        label(428.2, 263, "POCKET COMPUTER PC-1285", 11.5, m["accent"], width=186)
    if not white:
        badge(m)
    end()
    window(m, g, state)
    (keys_1285 if white else keys_1280)(m)
    if m["japanese"]:
        japanese_signs(m)
    return kit.Plate((W, H), g)


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
