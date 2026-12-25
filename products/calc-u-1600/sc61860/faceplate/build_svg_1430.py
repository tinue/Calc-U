#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1430 / PC-1431 / EL-5400 / PC-1404G / PC-1405G / PC-1415G faceplate.

The simple and the first school models in the PC-1401's body: one keyboard, one display of 16 characters; the colours of
the plate, its tinted areas, the window and the print differ, and the PC-1404G's bezel has a rule. build_svg_1440.py
draws the assembler models with the functions of this file.

Coordinate system: the PC-1401's, 2576 x 1150, and its key wells (build_svg.py). Everything else is measured on flat
scans, each laid on that grid of key wells: the print within 4 units. The glass is the PC-1401's with fewer indicators
(those a scan shows unlit); its place is the scans', where the PC-1401's comes from a photo.

Layers (bottom to top): case, body, print-areas (the tinted areas), lighting, print-lines, print-text, display (bezel,
window with its captions, glass, dots, indicators), keys (data-x/y/w/h = the key well), switch-power.

Usage: build_svg_1430.py [--model 1430|1431|el5400|1404g|1405g|1415g] [--list] [--text 'PC-1430'] [--cursor ROW,COL]
           [--segments DEF,DE,G,RUN | all] [--switch power=on|off] [--segments-art] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json. Without --text, --cursor and --segments the LCD is off:
the faceplate.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import realname  # noqa: E402
import platekit as kit  # noqa: E402
from build_svg import BH, BR_X, BR_Y, BW, GLASSES, H, KH, KW, LEFT_X, LEFT_Y, RG_X, RG_Y, W  # noqa: E402
from svgkit import emit, end, layer  # noqa: E402

PLATE = (20, 24, 2552, 1096)
ENTER = (1317, 960, 262, KH)
INK, WHITE = "#1e1e1e", "#f1f1ef"
CAPS = {
    #           face       face-top   skirt      legend
    "metal":   ("#b4b6b5", "#cccecd", "#858786", "#161616"),
    "light":   ("#c4c4c1", "#d8d8d5", "#94948f", "#161616"),
    "brown":   ("#463c30", "#5d5243", "#2d251c", "#f4f3ef"),
    "black":   ("#383635", "#4f4d4b", "#232120", "#f4f3ef"),
    "green":   ("#2f5a4a", "#3d6c5b", "#21423a", "#e2ece6"),
    "yellow":  ("#f2ab14", "#f7bd3a", "#c98a08", "#4a3208"),
    "red":     ("#ee5b40", "#f4785f", "#bb3f28", "#ffffff"),
    "deepred": ("#dc2a1c", "#ea5143", "#a51c11", "#ffffff"),
}

# ---------------------------------------------------------------- models
#   plate, tint, panel   the plate; the tinted keyboard areas; the areas of the switch and the functions
#   panel_x              the panels' inner edges
#   shift_tint           a tinted area around SHIFT too
#   print, panel_print   the shift symbols on the plate and on the panel; panel_ink = POWER, ON, OFF
#   stat                 STAT's box and its letters; stat_box = the box, stat_cap = the letters' height
#   bezel                its colour; rule = the line under the name; slogan = its x (right), y and colour
#   mask, lcd            the window's ground (left, right) and the glass
#   keys, big, clear     cap schemes: the small keys, the numeric block, CL
MODELS = {"1430": dict(
    name="Calc-U-1430", name_y=117, plate="#d3d4d1", tint="#bfb8ae", panel="#93938a", panel_x=(244, 1577), shift_tint=False,
    print="#9a4a38", panel_print="#8a4334", panel_ink="#2a2a2a", stat=("#a8503a", "#f4f0ec"), stat_box=(2383, 313, 2479, 349),
    stat_cap=17, bezel=("#4a3a14", "#3d2f0d", "#33270a"), rule=None, slogan=(1459, 472, WHITE), mask=("#66706f", "#78827f"),
    lcd=("#bfc39b", "#b2b78e", "#a5a983"), keys="metal", big="brown", clear="red")}
MODELS["el5400"] = dict(MODELS["1430"], name="Calc-U-5400", plate="#cbccc8", tint="#b2aa9e", panel="#86867c",
                      bezel=("#41351f", "#352a17", "#2b2212"))
MODELS["1431"] = dict(MODELS["1430"], name="Calc-U-1431", plate="#cccecc", tint="#acb1b1", panel="#8b9090",
                      bezel=("#484745", "#3e3d3b", "#343331"), mask=("#4c4f4b", "#5c605b"), big="black")
MODELS["1405g"] = dict(MODELS["1430"], name="Calc-U-1405G", plate="#afb8b5", tint="#9ca7a3", panel="#959b98",
                       print="#94493c", panel_print="#84463a", bezel=("#4e4e49", "#444440", "#3a3a36"),
                       slogan=(1459, 472, "#c9c9c4"), mask=("#5c605a", "#70756d"), lcd=("#c3c199", "#b7b58c", "#a9a781"),
                       big="black")
MODELS["1415g"] = dict(MODELS["1405g"], name="Calc-U-1415G", plate="#b5bfbb", tint="#a2ada9", panel="#9aa29d",
                       bezel=("#524e4b", "#494543", "#3e3b39"),
                       mask=("#5f665f", "#727a71"), lcd=("#c0c499", "#b3b88c", "#a6aa80"))
MODELS["1404g"] = dict(
    MODELS["1430"], name="Calc-U-1404G", name_y=100, plate="#c0c8c6", tint="#a7b3b4", panel="#343537", panel_x=(256, 1570),
    shift_tint=True, print="#a86c34", panel_print="#e6a828", panel_ink=WHITE, stat=("#e6ad34", "#54441c"),
    stat_box=(2336, 309, 2496, 337), stat_cap=13, bezel=("#3d3d3f", "#343436", "#2c2b2d"), rule="#c9cecd",
    slogan=(2076, 164, WHITE), mask=("#6c7064", "#7f8377"), lcd=("#cfd0a4", "#c4c598", "#b7b88b"), keys="light", big="black",
    clear="deepred")

# ---------------------------------------------------------------- the glass and its window
# x0, y0, x1, y1 of the bezel's silver rim, the bezel, the window's outer edge, the mask in it, the glass.
WINDOW = dict(rim=(258, 40, 1570, 501), bezel=(270, 46, 1554, 485), frame=(362, 149, 1455, 446), mask=(390, 173, 1437, 422),
              glass=(467, 190, 1360, 375))
TEXT = (513.5, 251.5)       # the top left dot
CAPTIONS = {"RUN": (589, 641), "PRO": (651, 704), "STAT": (1127, 1181), "PRINT": (1196, 1269)}
TICKS = {"RUN": 614.6, "PRO": 677.5, "STAT": 1160, "PRINT": 1222}
# The indicators the PC-1405G's scan shows, by the PC-1401's glass: no HYP, no CAL, no parentheses, no M.
TOP, BARS = ("BUSY", "DEF", "SHIFT", "DE", "G", "RAD", "E"), {"RUN": 646, "PRO": 708, "STAT": 1189.5, "PRINT": 1252}


def glass(m):
    """The PC-1401's glass at its place in the scans, where it is 0.4 % narrower."""
    g = GLASSES["1401"]
    X = lambda x: TEXT[0] + (x - g["text"][0]) * 0.996  # noqa: E731
    Y = lambda y: TEXT[1] + (y - g["text"][1])  # noqa: E731
    y0, y1 = (Y(y) for y in g["top_ink"])
    marks = {n: kit.Mark((X(g["top"][n][0]), y0, X(g["top"][n][1]), y1)) for n in TOP}
    bw, by, bh = g["bar"]
    marks |= {n: kit.Mark((X(x) - bw / 2, Y(by), X(x) + bw / 2, Y(by + bh)), "bar") for n, x in BARS.items()}
    (px, py), (dw, dh) = g["dot_pitch"], g["dot"]
    return kit.Glass(WINDOW["glass"], TEXT, (px * 0.996, py), (dw, dh), 16, cell_pitch=(g["stride"] * px * 0.996, 0),
                     marks=marks, colours=m["lcd"], radius=3)


def window(w, colours, mask, name, name_y, name_x=360, decoration=None):
    """The bezel with the machine's name, and the window's bevelled frame with the mask in it."""
    kit.rect(w["rim"], rx=11, fill="url(#rimGrad)")
    kit.rect(w["bezel"], rx=7, fill="url(#bezelGrad)")
    x0, y0, x1, y1 = w["bezel"]
    kit.rect((x0, y0, x1, y0 + 9), rx=4, fill="#000", fill_opacity="0.35")
    if decoration:
        decoration()
    if not realname.draw(WHITE, at=(name_x, name_y)):
        kit.label(name_x, name_y, name, 36, WHITE, family="geo", anchor="start", stretch=1.08)
    (a0, b0, a1, b1), (c0, d0, c1, d1) = w["frame"], w["mask"]
    for d, fill in ((f"M{a0},{b0} H{a1} L{c1},{d0} H{c0} Z", "#4b4645"), (f"M{a0},{b0} L{c0},{d0} V{d1} L{a0},{b1} Z", "#2a2524"),
                    (f"M{a1},{b0} L{c1},{d0} V{d1} L{a1},{b1} Z", "#2f2a29"),
                    (f"M{a0},{b1} H{a1} L{c1},{d1} H{c0} Z", "#120d0c")):
        kit.path(d, fill=fill)
    kit.path(f"M{a0},{b0} H{a1}", "#6d6766", 2)
    kit.path(f"M{a0 + 8},{b0 + 8} L{c0 - 3},{d0 - 3} M{a1 - 8},{b0 + 8} L{c1 + 3},{d0 - 3}", "#a9a5a3", 5)
    kit.rect(w["mask"], fill="url(#maskGrad)")


def window_defs(bezel, mask, g, japanese=""):
    kit.defs(g, bezel=bezel, extra=kit.gradient("rimGrad", ("#e8ebed", "#bfc4c7", "#8d9296", "#e4e7e9"))
             + kit.gradient("maskGrad", mask, (0, 0, 1, 0.4)) + kit.gradient("sliderGrad", ("#6b6662", "#3b3735", "#2a2725")),
             japanese=japanese)


def power_switch(switch, state):
    kit.slide_switch(switch, state.switch.get("power", "on"), fill="url(#sliderGrad)")


def captions(words, ticks, edge, y, cap=15.5, tick=8, basic=None, ink="#15181a"):
    """The mask's print: the captions' ink, their ticks from the glass's edge; `basic`: the dark box with BASIC, a
    bracket from it to the ticks of RUN and PRO."""
    for t, (x0, x1) in words.items():
        kit.label((x0 + x1) / 2, y, t, cap, ink, width=x1 - x0)
    for x in ticks.values():
        kit.rect((x - 2, edge, x + 2, edge + tick), fill=ink)
    if basic:
        x0, y0, x1, y1 = basic
        kit.rect(basic, fill=ink)
        kit.label((x0 + x1) / 2, (y0 + y1) / 2, "BASIC", cap, "#a9b0af", width=x1 - x0 - 11)
        kit.rect((x1 - 2, y0, ticks["PRO"] + 2, y0 + 2.4), fill=ink)


# ---------------------------------------------------------------- print
def swap(x, y, w, h, colour, shaft=2.6):
    """A double arrow."""
    a, r, s = w / 2, 0.36 * w, shaft / 2
    kit.path(f"M{-a:.2f},0 L{r - a:.2f},{-h / 2} V{-s} H{a - r:.2f} V{-h / 2} L{a:.2f},0 L{a - r:.2f},{h / 2} V{s} "
             f"H{r - a:.2f} V{h / 2} Z", fill=colour, at=(x, y))


def over(key_x, key_w, y, text, colour, cap=20, stretch=1.12, dx=0, stroke=0.35, **kw):
    """A label above a key."""
    kit.label(key_x + key_w / 2 + dx, y, text, cap, colour, stretch=stretch, stroke=stroke, **kw)


def p_np(x, y, colour, cap=20):
    """P <-> NP over ENTER."""
    kit.label(x - 40, y, "P", cap, colour, stretch=1.12)
    swap(x - 11, y, 30, 13, colour)
    kit.label(x + 29, y, "NP", cap, colour, stretch=1.12)


def root(x, y, size, colour, bar=1.0):
    """A root sign, its bar long."""
    k = size / 100
    kit.path(f"M{-62 * k:.2f},{10 * k:.2f} L{-44 * k:.2f},{0:.2f} L{-22 * k:.2f},{48 * k:.2f} L{8 * k:.2f},{-46 * k:.2f} "
             f"H{(8 + 85 * bar) * k:.2f}", colour, max(2, 0.12 * size), at=(x, y))


MATH = dict(family="math", weight=700)
SQUARED = ("2", dict(cap=0.6, up=0.55))


def sum_of(x, y, letters, cap, colour, square=False):
    """Capital sigma with x, y or xy, squared."""
    parts = [("Σ", dict(stretch=1.1, stroke=0.7))] + [(c, dict(MATH, cap=1.12)) for c in letters]
    kit.words(x, y, parts + [SQUARED] * square, cap, colour)


def mean(x, y, letter, cap, colour):
    """x or y with a bar."""
    kit.label(x, y, letter, cap * 1.1, colour, **MATH)
    kit.rect((x - 6, y - 0.5 * cap, x + 9, y - 0.5 * cap + 2.2), fill=colour)


SYMBOLS = ["!", '"', "#", "$", "%", "&", "?", "@", "<", ">"]
KEYWORDS = [["INPUT", "IF", "THEN", "GOTO", "FOR", "TO", "STEP", "NEXT", "LIST", "RUN"],
            ["PRINT", "USING", "GOSUB", "RETURN", "DIM", "END", "CSAVE", "CLOAD"]]


def symbols(names, y, colour):
    for x, t in zip(LEFT_X, names):
        mid = x + KW / 2
        if t == '"':
            kit.path(f"M{mid - 6},{y - 8} V{y + 7} M{mid + 6},{y - 8} V{y + 7}", colour, 3.6)
        elif t == ":":
            two_dots(mid + 1, y, colour)
        elif t == ";":
            over(x, KW, y, t, colour, cap=25, stretch=1.0, stroke=1)
        else:
            over(x, KW, y, t, colour, stretch=1.0)


def two_dots(x, y, colour):
    """The colon over the semicolon key."""
    emit(f'<circle cx="{x}" cy="{y - 8}" r="2.6" fill="{colour}"/><circle cx="{x}" cy="{y + 8}" r="2.6" fill="{colour}"/>')


# ---------------------------------------------------------------- keys
def cap(ident, x, y, w, h, scheme, legend):
    """A key, its legend at the well's middle as on the scans, a little up and left on the small keys."""
    dx, dy = (5, 6) if h > 90 else (-2.5, 2)
    kit.key(ident, (x, y, w, h), CAPS[scheme] if isinstance(scheme, str) else scheme,
            legend and (lambda a, b, ink: legend(a + dx, b + dy, ink)))


def narrow(text, width=None, cap=28, **kw):
    """A legend in narrow letters."""
    return kit.text_legend(text, cap, family="cond", stroke=kw.pop("stroke", 0.7), width=width, **kw)


def letter(text, size=25):
    return kit.text_legend(text, size, stretch=1.24, stroke=1.1)


def digit(text):
    if text == "0":
        return kit.text_legend("O", 40, family="geo", stretch=1.0)
    return kit.text_legend(text, 42, weight=700, stretch=1.28 if text != "1" else 1.15)


def comma(size=1.0):
    d = "M0,-13 C5,-13 8,-10 8,-5 C8,3 3,10 -6,14 L-7,11 C-2,8 1,4 1,1 C-4,1 -7,-2 -7,-6 C-7,-10 -4,-13 0,-13 Z"
    return lambda x, y, ink: kit.path(d, fill=ink, at=(x, y), scale=size)


def semicolon(x, y, ink):
    emit(f'<circle cx="{x:.2f}" cy="{y - 15:.2f}" r="4.6" fill="{ink}"/>')
    comma(0.72)(x, y + 8, ink)


def fe(x, y, ink):
    """F <-> E."""
    kit.label(x - 26, y, "F", 26, ink, family="cond", stroke=0.7, stretch=1.1)
    swap(x + 1, y, 24, 14, ink, 3.6)
    kit.label(x + 27, y, "E", 26, ink, family="cond", stroke=0.7, stretch=1.1)


def pi(x, y, ink, size=28):
    """An upright pi with a broad bar."""
    k = size / 100
    kit.path("M-62,-22 C-56,-40 -46,-44 -30,-44 H62", ink, 13, at=(x, y), scale=k)
    kit.path("M-20,-44 C-20,0 -26,30 -40,46 M22,-44 V26 C22,42 34,46 52,40", ink, 13, at=(x, y), scale=k)


def bracket(left, size=30):
    """A thin parenthesis."""
    return lambda x, y, ink: kit.path(f"M{4 if left else -4},{-size / 2} Q{-7 if left else 7},0 {4 if left else -4},{size / 2}",
                                      ink, 5 if size > 34 else 3.2, at=(x, y))


def exponent(x, y, ink):
    """Exp, its x in the mathematical face."""
    kit.words(x, y, [("E", dict(stretch=1.1)), ("x", dict(MATH, cap=1.05)), ("p", dict(stretch=1.1))], 34, ink, gap=0.07,
              stroke=0.8)


def star(size):
    return kit.sign_legend("ast", size)


def left_block(first, scheme, last, spc=None):
    """The left keys: `first` row (id, scheme, legend) or None per place, the letters, `last` the key right of L, SPC, ENTER."""
    for x, k in zip(LEFT_X, first):
        if k:
            cap(k[0], x, LEFT_Y[0], KW, KH, k[1], k[2])
    for y, row in zip(LEFT_Y[1:], ("QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM")):
        for x, ch in zip(LEFT_X, row):
            cap(ch.lower(), x, y, KW, KH, scheme, letter(ch))
    cap(last[0], LEFT_X[9], LEFT_Y[2], KW, KH, scheme, last[1])
    kw = spc or {}
    cap("spc", LEFT_X[7], LEFT_Y[3], KW, KH, scheme, narrow("SPC", 56, **kw))
    cap("enter", *ENTER, scheme, narrow("ENTER", 98, **kw))


def arrow_keys(scheme):
    return [(n, scheme, kit.icon_legend(n, s)) for n, s in (("down", 31), ("up", 31), ("left", 25), ("right", 25))]


# ---------------------------------------------------------------- this body's own print and keys
def statistics_print(colour, line, box, stat, stat_cap, ink="#5a5a50"):
    """STAT's box over MDF, the line from it to the statistics symbols over the right keys, and the symbols."""
    kit.rect(box, fill=stat[0])
    kit.label((box[0] + box[2]) / 2, (box[1] + box[3]) / 2, "STAT", stat_cap, stat[1], weight=700, stretch=1.12)
    y = (326, 456, 614, 771, 928)
    kit.path(f"M{box[2]},{y[0]} H2511 V{y[4]} H2437 M2268,{y[1]} H2376 M2455,{y[1]} H2511 M2253,{y[2]} H2387 M2448,{y[2]} H2511 "
             f"M2253,{y[3]} H2398 M2436,{y[3]} H2511", line, 2.6)
    sum_of(2238, y[1], "x", 18, colour)
    sum_of(2417, y[1], "x", 18, colour, square=True)
    kit.label(2241, y[2] + 2, "n", 20, colour, stretch=1.1)
    kit.label(2419, y[2], "CD", 20, colour, stretch=1.12)
    kit.label(2241, y[3] + 2, "s", 20, colour, stretch=1.1)
    kit.label(2419, y[3] + 2, "σ", 20, colour, **MATH)
    mean(2420, y[4] - 1, "x", 19, colour)


def function_labels(rows, colour, ys=(90, 212, 333)):
    """The symbols over the three rows of function keys; √ drawn."""
    for y, row in zip(ys, rows):
        for x, t in zip(RG_X, row):
            if t == "√":
                root(x + KW / 2, y, 18, colour, 1.2)
            elif t:
                over(x, KW, y, t, colour, cap=17, stretch=1.1)


def function_key(text):
    return {"F↔E": fe, "π": pi, "√": lambda x, y, ink: root(x, y, 26, ink), "(": bracket(True), ")": bracket(False),
            "∧": kit.sign_legend("caret", 30)}.get(text) or narrow(text, {"LN": 48, "SIN": 50, "hyp": 54}.get(text, 62))


def school_block(functions, big, scheme, clear):
    """The keys on the right: `functions` three rows of (id, legend), and the numeric block of the models without a
    calculator mode."""
    for y, row in zip(RG_Y, functions):
        for x, k in zip(RG_X, row):
            if k:
                cap(k[0], x, y, KW, KH, scheme, function_key(k[1]))
    cap("cl", RG_X[5], RG_Y[0], KW, KH, clear, kit.text_legend("CL", 28, stretch=1.1, stroke=1.6))
    block = [("7", "8", "9", ("lpar", bracket(True, 44)), ("rpar", bracket(False, 44))),
             ("4", "5", "6", ("div", kit.sign_legend("slash", 48)), ("data", narrow("DATA", 88, cap=38))),
             ("1", "2", "3", ("mul", star(42)), ("pow", kit.sign_legend("caret", 58))),
             ("0", ("dot", kit.sign_legend("dot", 72)), ("exp", exponent), ("minus", kit.sign_legend("minus", 48)),
              ("plus", kit.sign_legend("plus", 48)))]
    for y, row in zip(BR_Y, block):
        for x, k in zip(BR_X, row):
            ident, legend = (k, digit(k)) if isinstance(k, str) else k
            cap(ident, x, y, BW, BH, big, legend)


FUNCTIONS = [[None] * 4 + [("fse", "F↔E")], [(t.lower(), t) for t in ("SIN", "COS", "TAN", "LN", "LOG", "DEG")],
             [("pol", "POL"), ("rcp", "RCP"), ("pi", "π"), ("squ", "SQU"), ("cub", "CUB"), ("mdf", "MDF")]]
FUNCTION_LABELS = [[None] * 5 + ["CA"], ["ASN", "ACS", "ATN", "EXP", "TEN", "DMS"], ["REC", "FACT", "RND", "√", "CUR", None]]
POWER = kit.Switch("power", (118, 249, 84, 88), ("on", "off"))


def draw(model, state):
    m = MODELS[model]
    g = glass(m)
    state.text = [t.upper() for t in state.text]   # the glass's characters have no small letters
    window_defs(m["bezel"], m["mask"], g)
    px0, px1 = m["panel_x"]
    tint = m["tint"]
    keyboard = [(72, 507, 548, 640), (845, 507, 1141, 640), (1148, 507, 1441, 640), (72, 773, 1600, 911), (72, 911, 1295, 1050)]
    if m["shift_tint"]:
        keyboard[2:3] = [(1145, 507, 1440, 640), (1444, 507, 1597, 640)]
    kit.plate(PLATE, m["plate"], radius=22, areas=[
        ((72, 46, px0, 426), m["panel"]), ((px1, 44, 2498, 186), m["panel"]), ((px1, 192, 2498, 304), m["panel"]),
        ((px1, 311, 2498, 429), m["panel"])] + [(a, tint) for a in keyboard])
    layer("print-text")
    ink, red = m["panel_ink"], m["print"]
    kit.label(160, 172, "POWER", 20, ink, stretch=1.14)
    kit.label(160, 226, "ON", 20, ink, stretch=1.14)
    kit.label(160, 356, "OFF", 20, ink, stretch=1.14)
    over(LEFT_X[2], KW, 538, "ON", INK)
    two_dots(LEFT_X[3] + KW / 2 + 1, 536, red)
    kit.label(997, 520, "LAST ANS.", 16, INK, width=133)
    kit.label(1292, 520, "PLAY BACK", 16, INK, width=144)
    kit.label(1186, 541, "DEL", 16, red, width=42)
    kit.label(1406, 541, "INS", 16, red, width=40)
    symbols(SYMBOLS, 675, red)
    for y, row in zip((809, 945), KEYWORDS):
        for x, t in zip(LEFT_X, row):
            over(x, KW, y, t, red)
    p_np(1448, 945, red)
    over(BR_X[1], BW, 930, "DRG", red, cap=19)
    function_labels(FUNCTION_LABELS, m["panel_print"])
    statistics_print(red, "#55534a", m["stat_box"], m["stat"], m["stat_cap"])
    if m["slogan"][1] < 200:
        slogan(m)
    end()

    layer("display")
    window(WINDOW, m["bezel"], m["mask"], m["name"], m["name_y"], decoration=lambda: m["rule"] and kit.rect(
        (270, 134, 1554, 138.5), fill=m["rule"]))
    if m["slogan"][1] > 200:
        slogan(m)
    captions(CAPTIONS, TICKS, 375, 396.5)
    kit.glass(g, state)
    end()

    layer("keys")
    s = m["keys"]
    down, up, left, right = arrow_keys(s)
    left_block([("mode", "green", narrow("MODE", 74)), ("def", s, narrow("DEF", 56)), ("brk", s, narrow("BRK", 60)),
                ("semicolon", s, semicolon), ("comma", s, comma()), down, up, left, right,
                ("shift", "yellow", narrow("SHIFT", 70))], s, ("eq", kit.sign_legend("eq", 34)))
    school_block(FUNCTIONS, m["big"], s, m["clear"])
    end()
    power_switch(POWER, state)
    return kit.Plate((W, H), g, [POWER])


def slogan(m):
    x, y, colour = m["slogan"]
    kit.label(x, y, "MEMORY SAFE GUARD / AUTO POWER OFF", 14, colour, anchor="end", width=452, stroke=0.4)


if __name__ == "__main__":
    kit.run(__doc__, MODELS, draw)
