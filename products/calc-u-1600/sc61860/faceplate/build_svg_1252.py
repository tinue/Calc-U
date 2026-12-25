#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1252 faceplate and of its sisters PC-1252H, PC-1253 and PC-1253H, the
run-time models in the PC-1250's body: they run the programs loaded into them and have no letter keys.

The body, the bezel, the window, the glass and the look of the keys are those of build_svg_1250.py. Here are eight
program keys without a legend (their letters A..D, J..M stand above them; the owner labelled them), CA, YES, NO and
ENTER on tinted areas, a calculator's grey keys on the right with a memory in blue, two sunk pen buttons IN and OUT for the
cable that loads a program, and a power switch. The PC-1253 and PC-1253H, which keep a program
on a battery of its own, say so on the bezel (YEARS PROGRAM PROTECTION).

Geometry: in canvas units, measured on flat scans of the PC-1252H, PC-1253 and PC-1253H (640 px wide), brought to
the scale and origin of build_svg_1250.py by the plate's edges and the window; the key wells lie on two exact grids
(KEY_X, PAD_X, ROW_Y). No picture of a plain PC-1252 is known: it is the PC-1252H with the PC-1253's bezel.

Layers (bottom to top):
  case          dark lower case under the plate
  body          aluminium plate, brushed
  print-areas   the two tinted areas on the left
  lighting      plate shading, bevelled edge
  print-text    the letters above the program keys, ON, IN, OUT, the switch's ON and OFF
  pen-keys      IN and OUT, buttons in holes
  display       sunk bezel with the name, window, LCD background, dots, indicators (off unless lit)
  switch-power  the slide switch
  keys          key wells, caps and cap labels; data-x/y/w/h = the key well

Usage: build_svg_1252.py [--model NAME] [--list] [--text TEXT] [--cursor 0,COL] [--segments BUSY,E | all]
                         [--switch power=on|off] [--segments-art] [--keep-svg] [--no-png] -o out.svg
The outputs are those of platekit.run(). Without --text, --cursor and --segments the LCD is off: the faceplate.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import platekit as kit  # noqa: E402
from build_svg_1250 import (ALU, CAPS, DIGITS, FRAME, H, PRINT, SAND, SAND_H, TINT, W, bezel, body, cap,  # noqa: E402
                            defs, glass24, name_and_slogan, narrow, recess, strokes, switch, wide, window)
from svgkit import emit, end, layer  # noqa: E402

BLUE = "#3a4fa3"                                # the memory keys' legends
GREEN = ("#2f5546", "#5d8472", "#f1f3f0")
KEY_X, KEY_PITCH = 221.5, 229.5                    # the program keys' columns
PAD_X, PAD_PITCH = 1262.5, 229                 # the calculator keys'
ROW_Y, ROW_PITCH = 646.5, 183.5
KEY, PAD, ENTER = (160, 114), (159, 112), (389, 117)   # wells
ENTER_X = 681
LETTER_Y = (565, 750)                           # the letters above the program keys
AREAS = [(98, 543, 1021, 916), (98, 927, 1021, 1101), (411, 1100, 1021, 1298)]
PEN_KEYS, PEN_Y, PEN_R = {"IN": 152, "OUT": 305}, 1199, 29
SWITCH = (2381, 239, 106, 115)
SLIDER_Y = {"on": 272, "off": 321}

MODELS = {"1252": dict(name="Calc-U-1252", alu=ALU, tint=TINT, bezel=SAND, bezel_ink=PRINT, name_ink="#dfe3e6",
                       areas=AREAS, years=False)}
MODELS["1252h"] = dict(MODELS["1252"], name="Calc-U-1252H", bezel=SAND_H)
MODELS["1253"] = dict(MODELS["1252"], name="Calc-U-1253", years=True)
MODELS["1253h"] = dict(MODELS["1252h"], name="Calc-U-1253H", years=True)


def row_y(r):
    return ROW_Y + r * ROW_PITCH


def printed_text():
    layer("print-text")
    text = lambda x, y, t, w=None, size=26: kit.label(x, y, t, size, PRINT, width=w, stroke=0.4)   # noqa: E731
    for y, letters in zip(LETTER_Y, ("ABCD", "JKLM")):
        for i, ch in enumerate(letters):
            text(KEY_X - 4 + i * KEY_PITCH, y, ch)
    text(337, 1016, "ON", 58, 28)
    text(PEN_KEYS["IN"] - 5, 1139, "IN", 36, 27)
    text(PEN_KEYS["OUT"] - 6, 1139, "OUT", 82, 27)
    text(2430, 215, "ON", 60, 29)
    text(2430, 380, "OFF", 78, 28)
    end()


def pen_keys():
    layer("pen-keys")
    for name, x in PEN_KEYS.items():
        ring = lambda r, more: emit(   # noqa: E731
            f'<circle cx="{x}" cy="{PEN_Y}" r="{r}" {more}/>')
        r = PEN_R
        emit(f'<g id="key-{name.lower()}" class="key" data-x="{x - r}" data-y="{PEN_Y - r}" data-w="{2 * r}" data-h="{2 * r}">')
        ring(PEN_R + 3, 'fill="#000" fill-opacity="0.35" filter="url(#soft2)"')
        ring(PEN_R, 'fill="#2f2822"')
        ring(PEN_R - 4, 'fill="#171412"')
        ring(PEN_R - 19, 'fill="#55575a" fill-opacity="0.7" filter="url(#soft)"')
        emit("</g>")
    end()


def keys():
    layer("keys")
    brown, grey, blue = CAPS["brown"], CAPS["grey"], (*CAPS["grey"][:2], BLUE)
    for r, row in enumerate(("abcd", "jklm")):
        for i, n in enumerate(row):
            cap(n, KEY_X + i * KEY_PITCH, row_y(r), KEY, brown)
    cap("ca", KEY_X, row_y(2), KEY, brown, wide("CA", 41, 1.0, 1.8, 80))
    cap("yes", KEY_X + 1.5 * KEY_PITCH, row_y(2), KEY, GREEN, narrow("YES", 82, 40, 3))
    cap("no", KEY_X + 2.5 * KEY_PITCH, row_y(2), KEY, GREEN, narrow("NO", 80, 40, 3))
    cap("enter", ENTER_X, row_y(3), ENTER, brown, narrow("ENTER", 146, 39, 2.4))
    drawn = DIGITS | {
        "div": lambda x, y, ink: kit.sign("div", x, y, 56, ink), "mul": strokes("M-22,-21 L22,21 M22,-21 L-22,21", 6.5),
        "eq": strokes("M-26,-12 H26 M-26,12 H26", 6), "sqrt": strokes("M-27,3 L-18,-1 L-9,20 L4,-20 H29", 5),
        "pct": wide("%", 48, 1.15, 0.6), "cl": DIGITS["cce"], "ce": wide("CE", 43, 1.0, 1.2, 77),
        "cm": wide("CM", 38, 1.0, 1, 80), "rm": wide("RM", 38, 1.0, 1, 78),
        "mminus": memory("minus"), "mplus": memory("plus")}
    pad = (("7", "8", "9", "div", "cl", "cm"), ("4", "5", "6", "mul", "ce", "rm"),
           ("1", "2", "3", "minus", "sqrt", "mminus"), ("0", "dot", "pct", "plus", "eq", "mplus"))
    for r, row in enumerate(pad):
        for i, n in enumerate(row):
            cap(n, PAD_X + i * PAD_PITCH, row_y(r), PAD, CAPS["red"] if n == "cl" else blue if i == 5 else grey,
                drawn.get(n) or wide(n, 48, 1.2, 2))
    end()


def memory(sign):
    """M- and M+: the letter and a wide sign."""
    def legend(x, y, ink):
        kit.label(x - 22, y, "M", 38, ink, width=36, stroke=1)
        kit.path("M0,0 H34" + (" M17,-17 V17" if sign == "plus" else ""), ink, 4.5, at=(x + 7, y))
    return legend


def draw(model, state):
    M = MODELS[model]
    g = glass24()
    defs(g, M["bezel"])
    body(M)
    printed_text()
    pen_keys()
    layer("display")
    bezel(M)
    window(FRAME)
    name_and_slogan(M)
    if M["years"]:
        kit.label(1735, 121, "YEARS", 31, PRINT, width=131, anchor="start", stroke=0.5)
        kit.label(2206, 126, "PROGRAM PROTECTION", 21, PRINT, width=321, anchor="end", stroke=0.4)
    kit.glass(g, state)
    recess(g)
    end()
    switch("power", SWITCH, SLIDER_Y, state.switch.get("power", "on"))
    keys()
    return kit.Plate((W, H), g, [kit.Switch("power", SWITCH, ("on", "off"))])


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
