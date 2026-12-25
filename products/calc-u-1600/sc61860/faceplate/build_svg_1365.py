#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the faceplates of the PC-1365 and the PC-1365K.

The run-time machines of the PC-1360's body: they run a finished program from a RAM card. The display is the
PC-1360's, taken over from build_svg_1360.py; below it are eight program keys, whose meaning the program (or a card
laid over them) gives, YES and NO, and two sunk buttons IN and OUT, pressed with a pen to load and save by
cassette; on the right a numeric block of six rows with
memory keys, above it the keys OFF and ON in place of a switch. The kit is tools/faceplate/platekit.py.

Geometry: measured on flat scans of both machines and a photo of the PC-1365, rectified on the numeric block's key wells, which lie on the
PC-1360's grid within 1 unit; the canvas is the PC-1360's.

The PC-1365K (--model 1365k), with a kanji ROM, has a cream card around its program keys. The machine scanned was an
insurance company's, its card printed with the names of that company's programs: the card is drawn blank. Its glass is
taken to be the PC-1360K's.

Layers (bottom to top):
  case, body    dark lower case, brushed plate
  lighting      plate shading, bevelled edge
  print-tints   the tinted areas around the program keys and above the numeric block; between them the bare plate
  print-lines   the bright gap left of YES, the PC-1365K's card
  print-text    printed labels
  pen-keys      IN and OUT, buttons in holes
  display       bezel with logo, window, LCD background, dots, indicators (off unless lit)
  keys          key wells, caps and cap labels; data-x/y/w/h = the key well

Usage: build_svg_1365.py [--model 1365|1365k] [--text 'line 1|line 2|...'] [--cursor ROW,COL] [--segments RUN | all]
                         [--segments-art] [--list] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json. Without --text, --cursor and --segments the LCD is
off: the faceplate. The ids of the program keys are the letters printed above them on the PC-1365.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_svg_1360 as body  # noqa: E402
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from svgkit import emit  # noqa: E402

S = body.S                      # the PC-1360's scan pixels in canvas units

# ---------------------------------------------------------------- models
MODELS = {"1365": dict(
    name="Calc-U-1365", kanji=False, tint="#c5c3c6", card=None, bezel=("#7d7e83", "#707176", "#606166"),
    cream=("#e4dedb", "#f3efed", "#b5afac"))}
MODELS["1365k"] = dict(
    MODELS["1365"], name="Calc-U-1365K", kanji=True, tint="#c9c7d0", card="#e3dfd2", bezel=("#66686d", "#5b5d62", "#4d4f54"),
    cream=("#e4dfd3", "#f3f0e7", "#b5b0a4"))

ALU = "#c1c7c8"
PRINT = "#626264"               # the labels on the plate
LEGEND, NAVY, WHITE = "#353538", "#24315e", "#f6f6f4"
CAPS = {
    #          face       face-top   skirt      label
    "grey":  ("#908f8f", "#a3a2a2", "#676666", WHITE),
    "green": ("#42b294", "#62c6ab", "#2b8069", WHITE),
    "blue":  ("#40568c", "#586da2", "#2b3b64", WHITE),
    "red":   ("#cb4433", "#dc6655", "#932d20", WHITE),
    "dark":  ("#3f4042", "#545557", "#28292b", WHITE),
}

# ---------------------------------------------------------------- geometry (canvas units)
PLATE = tuple(S(v) for v in body.PLATE)
TINTS = ("M76,576 H1255 V1008 H76 Z M1263,576 H1645 V1008 H1263 Z "       # left, right of the gap beside YES
         "M1647,39 H2507 V247 H1647 Z M2033,109 V240 H2497 V109 Z")       # above the numbers, around OFF and ON
GAP, HAIRLINE = (1255, 594, 1263, 1008), "M289,594 V1008"
CARD = (290, 597, 1252, 1005)
BEZEL, BEZEL_END = tuple(S(v) for v in (38.6, 16, 671.9, 237.6)), 19
WINDOW = tuple(S(v) for v in (54, 57.5, 656.5, 213))
KEY = (S(body.NW), S(body.NH))
NX, NY = [S(x) for x in body.NX], [S(y) for y in (121, *body.NY)]     # the PC-1360's numeric block and a row above it
PX, PY = [392 + 211.3 * i for i in range(4)], [673, NY[4]]            # the program keys
PENS = (("IN", 140.6, 648, 721.5, 30), ("OUT", 140.6, 862, 934.5, 59))    # name, x, the label's y, the hole's, label width
PEN_R = 23


def glass(model):
    """The PC-1360's glass, for the PC-1365K with the PC-1360K's indicators."""
    marks = {}
    for name, row in body.INDICATORS.items():
        w, h = S(body.IND_W[name] * body.PITCH), S(body.IND_H * body.PITCH)
        x, y = S(body.IND_X), S(body.DOTS_Y + row * body.PITCH)
        marks[name] = kit.Mark((x - w / 2, y - h / 2, x + w / 2, y + h / 2), weight=400)
    if model["kanji"]:
        for name, box, d, caption in body.kanji_marks():
            marks[name] = kit.Mark(box, "path", caption, d=d)
    pitch, dot = body.PITCH * body.K, body.DOT * body.K
    return kit.Glass(tuple(S(v) for v in body.GLASS), (S(body.DOTS_X), S(body.DOTS_Y)), (pitch, pitch), (dot, dot), chars=24,
                     lines=4, cell_pitch=(body.CELL_W, body.CELL_H), matrix=(body.COLUMNS, body.ROWS),
                     text_origin=(body.TEXT_LEFT, 0), marks=marks, colours=body.LCD, radius=0, cursor_row=7)


def legend(text, cap, width=None, **kw):
    """A thin, wide legend, as the caps have them."""
    return kit.text_legend(text, cap, width=width, stroke=1.8, **kw)


def strokes(d, dots=()):
    """A sign drawn in the caps' thin line around the cap's middle."""
    def draw(x, y, ink):
        if d:
            kit.path(d, ink, 5.6, at=(x, y))
        for dx, dy, r in dots:
            emit(f'<circle cx="{x + dx:.2f}" cy="{y + dy:.2f}" r="{r}" fill="{ink}"/>')
    return draw


SIGNS = {"mul": strokes("M-18,-17 L18,17 M18,-17 L-18,17"), "div": strokes("M-21,0 H21", ((0, -15, 4.5), (0, 15, 4.5))),
         "plus": strokes("M-22,0 H22 M0,-19 V19"), "minus": strokes("M-22,0 H22"),
         "eq": strokes("M-23,-8 H23 M-23,8 H23"), "dot": strokes("", ((0, 0, 6),))}


def keys(m):
    kit.layer("keys")

    def key(ident, x, y, scheme, label, size=KEY, ink=None):
        c = CAPS.get(scheme) or (*m["cream"], ink or LEGEND)
        kit.key(ident, (x, y, *size), c, label, radius=7)

    key("off", 2068, 125.5, "dark", legend("OFF", 36, 98))
    key("on", 2336, 125.5, "dark", legend("ON", 36, 72))
    for y, row in zip(PY, ("abcd", "jklm")):
        for x, ident in zip(PX, row):
            key(ident, x, y, "grey", None)
    key("yes", 1286, NY[4], "green", legend("YES", 36, 97))
    key("no", 1497, NY[4], "green", legend("NO", 36, 73))
    for x, ident, t, w in zip(NX, ("cm", "rm", "mminus", "mplus"), ("CM", "RM", "M−", "M+"), (75, 73, 80, 80)):
        key(ident, x, NY[0], "cream", legend(t, 36, w), ink=NAVY)
    key("clear", NX[4], NY[0], "red", legend("C", 36, 32))
    for y, row in zip(NY[1:], (("7", "8", "9", "pct", "ce"), ("4", "5", "6", "mul", "div"), ("1", "2", "3", "plus", "minus"),
                               ("0", "dot", None, None, "eq"))):
        for x, ident in zip(NX, row):
            if ident:
                key(ident, x, y, "cream", SIGNS.get(ident) or
                    (legend("%", 38, 48) if ident == "pct" else legend("CE", 36, 68) if ident == "ce" else
                     legend(ident, 39, 19 if ident == "1" else 38)))
    key("enter", 2042, 902, "blue", kit.text_legend("ENTER", 32, family="cond", width=132, stroke=1), (286, 76))
    kit.end()


def draw(name, state):
    m = MODELS[name]
    g = glass(m)
    kit.defs(g, bezel=m["bezel"], extra=kit.gradient("bezelRim", ("#e9edf0", "#8a8f95"))
             + kit.gradient("frameGrad", ("#dfe3e6", "#a3a8ad")))
    kit.plate(PLATE, ALU, radius=22)
    kit.layer("print-tints")        # printed over the brushed metal: smooth
    kit.path(TINTS, fill=m["tint"], fill_rule="evenodd")
    kit.end()
    kit.layer("print-lines")
    kit.path(HAIRLINE, "#f2f1f1", 1.6, stroke_opacity="0.4")
    kit.rect(GAP, fill="#f4f6f7", fill_opacity="0.7")
    if m["card"]:
        kit.rect((CARD[0] + 1, CARD[1] + 3, CARD[2] + 3, CARD[3] + 3), fill="#000", fill_opacity="0.25", filter="url(#soft2)")
        kit.rect(CARD, fill=m["card"], stroke="#f5f3ea", stroke_width="1.5")
    kit.end()
    kit.layer("print-text")
    kit.label(2268, 74, "POWER", 36, PRINT, width=174)
    for label, x, y, _, w in PENS:
        kit.label(x, y, label, 20, PRINT, width=w)
    if not m["card"]:
        for y, row in zip((642, 854), ("ABCD", "JKLM")):
            for x, t in zip(PX, row):
                kit.label(x + 63, y, t, 33, PRINT)
    kit.end()
    kit.layer("pen-keys")
    for label, x, _, y, _ in PENS:
        emit(f'<g id="key-{label.lower()}" class="key" data-x="{x - PEN_R:g}" data-y="{y - PEN_R:g}" data-w="{2 * PEN_R}" '
             f'data-h="{2 * PEN_R}">')
        for dx, dy, r, more in ((0, 1.5, PEN_R, 'fill="#fff" fill-opacity="0.5"'), (0, 0, PEN_R, 'fill="#3d3d40"'),
                                (0, 0, PEN_R - 3, 'fill="#17171a"'), (3, 3, PEN_R - 13, 'fill="#77787c" filter="url(#soft)"')):
            emit(f'<circle cx="{x + dx:g}" cy="{y + dy:g}" r="{r}" {more}/>')
        emit("</g>")
    kit.end()
    kit.layer("display")
    x0, y0, x1, y1 = BEZEL
    kit.rect((x0 - BEZEL_END, y0, x1 + BEZEL_END, y1), rx=10, fill="url(#bezelRim)", stroke="#6f7276", stroke_width="1.5")
    kit.rect(BEZEL, rx=2, fill="url(#bezelGrad)")
    if not realname.draw("#f1f1ef", at=(S(70), S(38.5))):
        kit.label(S(70), S(38.5), m["name"], 38, "#f1f1ef", family="geo", width=S(118 if not m["kanji"] else 126), anchor="start")
    kit.label(S(656.5), S(222.5), "MEMORY SAFE GUARD / AUTO POWER OFF", 15, "#f4f4f2", width=474, anchor="end", stroke=0.7)
    kit.rect(WINDOW, rx=4, fill="url(#frameGrad)")
    kit.glass(g, state, shadow=5)
    kit.end()
    keys(m)
    return kit.Plate((body.W, body.H), g)


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
