#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1360 faceplate (the export model) and of the PC-1350's two.

The PC-1360 shares nothing of the PC-140x panel: a 150 x 32 dot LCD with its indicators in a column left of
the dots, a QWERTY block with SHIFT, DEF and SML in front of it, a numeric block on the right and a dark panel
of small keys above it, a SHIFT key on either side. Fonts, the output buffer, rich text and the rendering are
in tools/faceplate/svgkit.py; the key caps are drawn as build_svg.py draws them.

Geometry: measured on a flat scan of a PC-1360, 1083 px wide (the scan's pixels: S), at K canvas units to a
pixel. The LCD's dot grid and indicators are tied to the glass on photos of lit displays: the dots are square,
150 of them span the glass from 10.1 % to 97.7 % of its width, the grid sits in the middle of its height; RUN
and PRO measured, SML, SHIFT and DEF placed from the operation manual's display figure (to scale where RUN
and PRO can be checked), centred under them.

The PC-1350 (--model 1350) and the Japanese PC-1350 (--model 1350jp) have the same key wells and the same glass:
photos of both, rectified on the key wells, lie on this grid. Their own are the colours (light panel and small keys,
dark number keys), a bezel that reaches further up between two silver ends, the white rules around the A and Z rows
in a tinted area under the bezel, and the print. The Japanese model adds its kana, right of the keys: with SHIFT
above in red, without below. Its glass has the indicator KANA, whose place no photo shows: it is put in the gap the
manual's display figure leaves between PRO and SML.

Layers (bottom to top):
  case          dark lower case under the plate
  body          aluminium plate, brushed
  print-areas   the light band behind the A and Z rows, the dark key panel and its silver rules
  lighting      plate shading, bevelled edge
  print-text    printed labels (shift symbols, CA, ON, POWER, P<->NP)
  display       bezel with logo, LCD background, indicators (off unless lit), dots
  power-switch  the POWER slide switch
  keys          key wells, caps and cap labels; data-x/y/w/h = the key well
  print-japanese  the Japanese PC-1350's kana, SML and ¥

Usage: build_svg_1360.py [--model 1360|1350|1350jp] [--text 'line 1|line 2|...'] [--cursor ROW,COL] [--segments RUN,SHIFT]
                         [--power on|off] [--segments-art] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it and <name>-layout.json (key wells by the core's key ids, both
SHIFT wells under `shift`; the dot grid; the indicator boxes by the core's indicator names; the segments'
art; the power switch's frame in whole pixels; the lit-LCD palette). Without --text, --cursor and --segments
the LCD is off: the faceplate. --segments-art: every indicator lit on a clear ground, the LCD rectangle at
SEGMENTS_ART_SCALE pixels to a unit, in place of the faceplate (build.sh: pc1360-segments.webp).
"""
import argparse
import math
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import svgkit  # noqa: E402
from svgkit import FONT_COND, FONT_GEO, FONT_JP, FONT_LOGO, FONT_SANS, emit, end, icon, ink_text, layer, rich  # noqa: E402
from lcdfont import FONT  # noqa: E402

K = 2.4                      # canvas units to a pixel of the scan
W, H = 2592, 1048


def S(v):
    """A length or coordinate of the scan in canvas units."""
    return round(v * K, 2)


# ---------------------------------------------------------------- colours
ALU = "#bcc0c5"
ALU_EDGE = "#8d9298"
BAND = "#cfd0cc"            # the light band behind the A and Z rows
PANEL = "#2a2725"           # the dark key panel
RULE = "#b8bcc0"            # its silver rules
BEZEL = ("#3a3431", "#2b2623", "#1d1916")
SHIFT_INK = "#c9692a"       # the shift symbols, CA, P<->NP
LCD = ("#bcc29e", "#b0b692", "#a4aa88")
LCD_GRAD_OFFSETS = (0, 0.55, 1)
CAPS = {
    #           face       face-top   skirt      label
    "dark":   ("#3c3b3c", "#504f50", "#262526", "#f2f2f0"),
    "light":  ("#b9b9b7", "#cacac8", "#8f8f8d", "#141414"),
    "orange": ("#f29a1e", "#f7b04a", "#c27510", "#8a3a10"),
    "green":  ("#2f6f45", "#3d8455", "#21502f", "#e8f0ea"),
    "red":    ("#e2303a", "#ee4d55", "#b01e27", "#ffffff"),
}

# ---------------------------------------------------------------- models
# What a model has of its own; the PC-1350's inherit the PC-1360's, the Japanese one the PC-1350's.
MODELS = {"1360": dict(
    name="Calc-U-1360", japanese=False, alu=ALU, bezel=BEZEL, panel=PANEL, rule=RULE, shift_ink=SHIFT_INK,
    panel_shift_ink="#e8823a", panel_ink="#eeeeec", caps=CAPS, small_keys="dark", number_keys="light",
    bezel_box=(42, 27, 671, 242), bezel_ends=False, window=(55, 63, 658, 217),
    panel_box=(685, 26, 1055, 168), panel_rules=[(816.5, 26, 816.5, 168), (934, 26, 934, 168), (685, 123.5, 934, 123.5)],
    panel_print=dict(ca=78, on=125, power=(36, 52, 101)), area=None,
    number_sizes={}, guard_y=229.5)}
MODELS["1350"] = dict(
    MODELS["1360"], name="Calc-U-1350", alu="#c9c9cb", bezel=("#412c22", "#302018", "#231610"), panel="#8b8780",
    rule="#d8d7d4", shift_ink="#a9502b", panel_shift_ink="#8f3f20", panel_ink="#2b2826",
    caps=dict(CAPS, taupe=("#a59b8f", "#b8afa4", "#776e64", "#1d1a18"), brown=("#3a3027", "#4d4238", "#241c16", "#f4f3ef"),
              orange=("#ee9a26", "#f5b04c", "#b96f12", "#6b3a14")),
    small_keys="taupe", number_keys="brown",
    bezel_box=(41.5, 17, 669, 241), bezel_ends=True, window=(55, 59, 654, 216),
    panel_box=(690, 21, 1055, 168), panel_rules=[(813, 21, 813, 168), (932, 21, 932, 168), (690, 122, 932, 122)],
    panel_print=dict(ca=75.5, on=123.5, power=(34, 49, 99)), area="#b7b0a6",
    number_sizes=dict(mul=78, dot=36, lpar=46, rpar=46), guard_y=224)
MODELS["1350jp"] = dict(
    MODELS["1350"], japanese=True, alu="#c6c5c4", bezel=("#46423e", "#37332f", "#2a2623"), panel="#90928f",
    rule="#cfc9c4", shift_ink="#b4532f", panel_shift_ink="#9a4526", panel_ink="#3a3c3a", area="#bcbdbb",
    caps=dict(MODELS["1350"]["caps"], taupe=("#9d9591", "#b0a8a4", "#6d6663", "#1a1817"),
              brown=("#332e2b", "#464039", "#1e1a18", "#f4f3ef")))
M = MODELS["1360"]           # selected by build()

# ---------------------------------------------------------------- geometry (scan pixels)
PLATE = (6.5, 6.5, 1072.5, 426)                  # x0, y0, x1, y1
GLASS = (62, 69, 651, 203)
BAND_PATH = "M93,310 H681 V357 H566 V408 H93 Z"
BEZEL_END = 8                                    # the PC-1350: a silver end at either side of the bezel
AREA_BOX = (33.5, 239, 682, 415)                 # the PC-1350: the tinted area of the QWERTY block
AREA_RULE = "M682,314.5 H92.7 V409 H562 V356.5 H682"   # its white rules around the A and Z rows

# key wells: QWERTY block 43 x 28 every 59; numeric block 55 x 40, columns every 70.7, rows every 62;
# the panel's keys 41 x 26
QX = [99, 158, 217, 276, 335, 394, 453, 512, 571, 630]
QY = [268, 321, 374]
LX = 41
NX = [706, 777, 847, 918, 989]
NY = [183, 245, 307, 369]
PX = {"down": 707, "up": 765, "mode": 883, "cls": 942, "left": 707, "right": 765, "del": 825, "ins": 884,
      "brk": 943, "shift-panel": 1001}
PY = [86, 133]
QW, QH, NW, NH, PW, PH = 43, 28, 55, 40, 41, 26
POWER_SWITCH = (1007, 59, 30, 32)                # the slide switch's frame, the slider at its top: ON

# The LCD: 150 x 32 square dots, their pitch from 150 dots across 10.1 % .. 97.7 % of the glass width,
# the grid in the middle of the glass height. Dots fill their pitch but for thin gaps.
COLUMNS, ROWS = 150, 32
_gw, _gh = GLASS[2] - GLASS[0], GLASS[3] - GLASS[1]
PITCH = (0.977 - 0.101) * _gw / COLUMNS
DOTS_X = GLASS[0] + 0.101 * _gw
DOTS_Y = GLASS[1] + (_gh - ROWS * PITCH) / 2
DOT = 0.88 * PITCH
TEXT_LEFT, CELL_W, CELL_H = 6, 6, 8          # 24 characters of 6 x 8 dots a row from column 6
# Indicators: their centre row in dot rows from the grid's top, and their cap height and width in pitches;
# all centred on one column 4 % of the glass width in from its left edge.
IND_X = GLASS[0] + 0.0395 * _gw
INDICATORS = {"RUN": 2.7, "PRO": 6.7, "SML": 17.4, "SHIFT": 23.3, "DEF": 27.7}
IND_H = 2.5
IND_W = {"RUN": 6.7, "PRO": 6.7, "SML": 6.7, "SHIFT": 8.8, "DEF": 6.2}
# The Japanese PC-1350's glass has カナ as well, between PRO and SML: a place by the manual's figure, no photo.
KANA = ("KANA", 12, 6.4)
IND_INK, LCD_DOT_OPACITY, LCD_SEGMENT_OPACITY = "#171c2c", 0.93, 0.92

SEG_BOX = {}
SEGMENTS_ART_SCALE = 3

# The kana right of the keys: key -> (with SHIFT, without); [] a kana in a frame, · the small kana of the one below.
KANA_PRINT = {
    "q": ("·", "[ア]"), "w": ("·", "イ"), "e": ("·", "ウ"), "r": ("·", "エ"), "t": ("·", "オ"),
    "y": ("キ", "[カ]"), "u": ("ケ", "ク"), "i": ("[サ]", "コ"), "o": ("ス", "シ"), "p": ("ソ", "セ"),
    "a": ("チ", "[タ]"), "s": ("·", "ツ"), "d": ("ト", "テ"), "f": ("ニ", "[ナ]"), "g": ("ネ", "ヌ"),
    "h": ("[ハ]", "ノ"), "j": ("フ", "ヒ"), "k": ("ホ", "ヘ"), "l": ("ミ", "[マ]"), "eq": ("メ", "ム"),
    "z": ("", "モ"), "x": ("·", "[ヤ]"), "c": ("·", "ユ"), "v": ("·", "ヨ"), "b": ("リ", "[ラ]"),
    "n": ("レ", "ル"), "m": ("ワ", "ロ"), "plus": ("ヲ", "ン"),
}


# ---------------------------------------------------------------- defs
def defs():
    emit("<defs>")
    emit(f"<style>{svgkit.font_faces()}</style>")
    emit(f"""
{svgkit.PLATE_FILTERS}{svgkit.ALU_LIGHT}<linearGradient id="bezelGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="{M["bezel"][0]}"/><stop offset="0.2" stop-color="{M["bezel"][1]}"/><stop offset="1" stop-color="{M["bezel"][2]}"/>
</linearGradient>
<linearGradient id="bezelRim" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#e4e8ec"/><stop offset="1" stop-color="#7c8188"/>
</linearGradient>
<linearGradient id="frameGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#d9dde1"/><stop offset="1" stop-color="#9ca1a7"/>
</linearGradient>
<linearGradient id="lcdGrad" x1="0" y1="0" x2="1" y2="0.3">
  <stop offset="{LCD_GRAD_OFFSETS[0]}" stop-color="{LCD[0]}"/>
  <stop offset="{LCD_GRAD_OFFSETS[1]}" stop-color="{LCD[1]}"/>
  <stop offset="{LCD_GRAD_OFFSETS[2]}" stop-color="{LCD[2]}"/>
</linearGradient>
{svgkit.CAP_SHADE}<linearGradient id="switchGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#3a3a3a"/><stop offset="1" stop-color="#151515"/>
</linearGradient>
""")
    emit("</defs>")


def rect(box, **attrs):
    x0, y0, x1, y1 = box
    a = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in attrs.items())
    emit(f'<rect x="{S(x0)}" y="{S(y0)}" width="{S(x1 - x0)}" height="{S(y1 - y0)}" {a}/>')


# ---------------------------------------------------------------- body & prints
def body_and_prints():
    x0, y0, x1, y1 = PLATE
    layer("case")
    emit(f'<rect x="{S(x0) + 4}" y="{S(y1) - 40}" width="{S(x1 - x0) - 8}" height="58" rx="14" fill="#141414"/>')
    end()
    emit('<g id="brushed-plate" filter="url(#brushed)">')
    layer("body")
    rect(PLATE, id="plate", rx=22, fill=M["alu"])
    end()
    layer("print-areas")
    if M["area"]:
        rect(AREA_BOX, id="area", rx=10, fill=M["area"])
    else:
        emit(f'<path id="band" transform="scale({K})" d="{BAND_PATH}" fill="{BAND}" fill-opacity="0.8"/>')
    end()
    emit("</g>")
    layer("print-areas-solid")
    if M["area"]:
        emit(f'<path id="area-rule" transform="scale({K})" d="{AREA_RULE}" fill="none" stroke="#eceae7" stroke-width="1.3"/>')
    rect(M["panel_box"], id="key-panel", fill=M["panel"])
    for a, b, c, d in M["panel_rules"]:
        emit(f'<line x1="{S(a)}" y1="{S(b)}" x2="{S(c)}" y2="{S(d)}" stroke="{M["rule"]}" stroke-width="4"/>')
    end()
    layer("lighting")
    rect(PLATE, rx=22, fill="url(#aluLight)")
    rect(PLATE, rx=22, fill="none", stroke="#eef1f4", stroke_opacity="0.7", stroke_width="2")
    rect(PLATE, rx=22, fill="none", stroke=ALU_EDGE, stroke_width="1.5")
    end()


# ---------------------------------------------------------------- keys
def cap_geom(x, y, w, h):
    ml, mr = (6, 13) if h > 90 else (4.5, 12)
    return x + ml, y + h * 0.06, w - ml - mr, h * 0.83


def key(ident, sx, sy, sw, sh, scheme, label, size=34, family=FONT_SANS, weight=700, fit=None):
    """A key well at the scan's (sx, sy, sw, sh)."""
    x, y, w, h = S(sx), S(sy), S(sw), S(sh)
    face, face_top, skirt, lcol = M["caps"][scheme]
    cx, cy, cw, ch = cap_geom(x, y, w, h)
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    emit(f'<rect x="{x + 4}" y="{y + 6}" width="{w}" height="{h}" rx="9" fill="#000" fill-opacity="0.35" filter="url(#soft)"/>')
    emit(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="7" fill="#0d0c0b"/>')
    emit(f'<rect x="{x + 0.8}" y="{y + 0.8}" width="{w - 1.6:.1f}" height="{h - 1.6:.1f}" rx="6.5" fill="none" stroke="#ffffff" stroke-opacity="0.10" stroke-width="1.4"/>')
    emit(f'<rect x="{cx + 2:.1f}" y="{cy + 3:.1f}" width="{cw + 4:.1f}" height="{ch + 6:.1f}" rx="5" fill="#000" fill-opacity="0.6" filter="url(#soft2)"/>')
    emit(f'<rect x="{cx:.1f}" y="{cy:.1f}" width="{cw:.1f}" height="{ch:.1f}" rx="4" fill="{skirt}"/>')
    fh = ch * 0.90
    emit(f'<rect x="{cx:.1f}" y="{cy:.1f}" width="{cw:.1f}" height="{fh:.1f}" rx="4" fill="{face}"/>')
    emit(f'<rect x="{cx + 1:.1f}" y="{cy + 0.8:.1f}" width="{cw - 2:.1f}" height="{ch * 0.08:.1f}" rx="3" fill="{face_top}"/>')
    emit(f'<rect x="{cx:.1f}" y="{cy:.1f}" width="{cw:.1f}" height="{fh:.1f}" rx="4" fill="url(#capShade)"/>')
    emit(f'<line x1="{cx + 3:.1f}" y1="{cy + 0.8:.1f}" x2="{cx + cw - 3:.1f}" y2="{cy + 0.8:.1f}" stroke="#fff" stroke-opacity="0.35" stroke-width="1.2"/>')
    lx, ly = cx + cw / 2, cy + fh / 2
    if isinstance(label, tuple) and label[0] == "icon":
        icon(label[1], lx, ly, size, lcol)
    elif label is not None:
        rich(lx, ly, label, size, color=lcol, family=family, weight=weight, fit=fit, vcap=True)
    emit("</g>")


def keys():
    layer("keys")
    C = dict(family=FONT_COND, weight=700)
    small = M["small_keys"]
    # the column in front of the QWERTY block
    key("shift", LX, QY[0], QW, QH, "orange", "SHIFT", 30, fit=70, **C)
    key("def", LX, QY[1], QW, QH, small, "DEF", 32, **C)
    if M["japanese"]:
        key("sml", LX, QY[2], QW, QH, small, "カナ", 34, family=FONT_JP, weight=400)
    else:
        key("sml", LX, QY[2], QW, QH, small, "SML", 32, **C)
    for i, ch in enumerate("QWERTYUIOP"):
        key(ch.lower(), QX[i], QY[0], QW, QH, small, ch, 38)
    for i, ch in enumerate("ASDFGHJKL="):
        key("eq" if ch == "=" else ch.lower(), QX[i], QY[1], QW, QH, small, ch, 38 if ch != "=" else 46)
    for i, ch in enumerate("ZXCVBNM"):
        key(ch.lower(), QX[i], QY[2], QW, QH, small, ch, 38)
    key("spc", QX[7], QY[2], QW, QH, small, "SPC", 32, **C)
    key("enter", QX[8], QY[2], QX[9] + QW - QX[8], QH, small, "ENTER", 32, **C)
    # the numeric block
    num = [[("7", "7"), ("8", "8"), ("9", "9"), ("lpar", "("), ("rpar", ")")],
           [("4", "4"), ("5", "5"), ("6", "6"), ("div", "/"), ("colon", ":")],
           [("1", "1"), ("2", "2"), ("3", "3"), ("mul", "∗"), ("semicolon", ";")],
           [("0", "0"), ("dot", ("icon", "dot")), ("plus", "+"), ("minus", "−"), ("comma", ",")]]
    for r, row in enumerate(num):
        for i, (n, lab) in enumerate(row):
            size = 54 if n in ("plus", "minus", "mul", "lpar", "rpar", "div") else 52
            if n in ("colon", "semicolon", "comma"):
                size = 60
            size = M["number_sizes"].get(n, size)
            key(n, NX[i], NY[r], NW, NH, M["number_keys"], lab, size, family=FONT_GEO, weight=700)
    # the panel
    P = [("down", 0, ("icon", "down"), small), ("up", 0, ("icon", "up"), small),
         ("mode", 0, "MODE", "green"), ("cls", 0, "CLS", "red"),
         ("left", 1, ("icon", "left"), small), ("right", 1, ("icon", "right"), small),
         ("del", 1, "DEL", small), ("ins", 1, "INS", small), ("brk", 1, "BRK", small),
         ("shift-panel", 1, "SHIFT", "orange")]
    for n, r, lab, sch in P:
        kw = dict(C, fit=66) if n in ("mode", "shift-panel") else C
        size = 24 if isinstance(lab, tuple) else 30
        key(n, PX[n], PY[r], PW, PH, sch, lab, size, **kw)
    end()


# ---------------------------------------------------------------- printed text
def printed_text():
    layer("print-text")
    R = M["shift_ink"]
    # pi and the root sign are drawn, as the plate prints them: pi upright, its bar drooping at the left and
    # its right leg curling out at the foot; the root sign with its long vinculum, in the print's stroke.
    y = S(QY[0] - 10)
    for i, t in enumerate(["!", '"', "#", "$", "%", "&", "?", "π", "√", "@"]):
        x = S(QX[i] + QW / 2 - 2)
        if t == "√":
            k = 1.25
            emit(f'<path d="M{x - 14*k:.1f},{y + 1*k:.1f} L{x - 11*k:.1f},{y - 0.5*k:.1f} L{x - 6*k:.1f},{y + 9*k:.1f} '
                 f'L{x - 1*k:.1f},{y - 9*k:.1f} H{x + 20*k:.1f}" fill="none" stroke="{R}" stroke-width="3" '
                 f'stroke-linejoin="miter"/>')
        elif t == '"':
            # two short bars, narrowing a little to their foot, lower than the font's quote
            for dx in (-4.2, 4.2):
                bx, t0, t1 = x + dx, y - 4, y + 10
                emit(f'<path d="M{bx - 2.1:.1f},{t0:.1f} H{bx + 2.1:.1f} L{bx + 1.3:.1f},{t1:.1f} H{bx - 1.3:.1f} Z" '
                     f'fill="{R}"/>')
        elif t == "π":
            w, h = 26, 22
            top, bot = y - h / 2 + 2, y + h / 2
            emit(f'<path d="M{x - w/2:.1f},{top + 3:.1f} Q{x - w/2 + 2:.1f},{top:.1f} {x - w/2 + 6:.1f},{top:.1f} '
                 f'H{x + w/2:.1f} M{x - w/4:.1f},{top:.1f} Q{x - w/4 + 1:.1f},{y + 3:.1f} {x - w/4 - 3:.1f},{bot:.1f} '
                 f'M{x + w/5:.1f},{top:.1f} V{bot - 4:.1f} Q{x + w/5:.1f},{bot:.1f} {x + w/5 + 5:.1f},{bot - 1:.1f}" '
                 f'fill="none" stroke="{R}" stroke-width="3" stroke-linecap="round"/>')
        else:
            rich(x, y, t, {'"': 44, "@": 28}.get(t, 34), color=R, weight=400)
    # <, > and ^ are wide, flat chevrons on the plate, not the font's: drawn as strokes, sized on the scan
    def chevron(cx, cy, w, h, pointing):
        hw, hh = S(w) / 2, S(h) / 2
        cx, cy = S(cx), S(cy)
        pts = {"left": [(cx + hw, cy - hh), (cx - hw, cy), (cx + hw, cy + hh)],
               "right": [(cx - hw, cy - hh), (cx + hw, cy), (cx - hw, cy + hh)],
               "up": [(cx - hw, cy + hh), (cx, cy - hh), (cx + hw, cy + hh)]}[pointing]
        d = "M" + " L".join(f"{x:.1f},{y:.1f}" for x, y in pts)
        emit(f'<path d="{d}" fill="none" stroke="{R}" stroke-width="{S(1.3)}" stroke-linejoin="miter"/>')
    chevron(NX[3] + NW / 2 - 2, NY[0] - 6.8, 8.5, 8.5, "left")
    chevron(NX[4] + NW / 2 - 2, NY[0] - 6.8, 8.5, 8.5, "right")
    chevron(NX[3] + NW / 2 - 2, NY[3] - 7.5, 10, 5, "up")
    # P<->NP above ENTER, centred on its cap: a short double arrow, about a letter wide, with small solid
    # heads, the letters close to it
    cx, _, cw, _ = cap_geom(S(QX[8]), S(QY[2]), S(QX[9] + QW - QX[8]), S(QH))
    size, file = 27, svgkit.face("PCHeros", 400)[1]
    wp, wnp = svgkit.advance("P", file, size), svgkit.advance("NP", file, size)
    arrow, gap = 0.95 * size, 0.12 * size
    x0 = cx + cw / 2 - (wp + gap + arrow + gap + wnp) / 2
    y = S(QY[2] - 9.5)
    rich(x0, y, "P", size, color=R, weight=400, anchor="start")
    rich(x0 + wp + 2 * gap + arrow, y, "NP", size, color=R, weight=400, anchor="start")
    a0, a1, hl, hw = x0 + wp + gap, x0 + wp + gap + arrow, 0.30 * size, 0.17 * size
    emit(f'<path d="M{a0 + hl - 1:.1f},{y} H{a1 - hl + 1:.1f}" stroke="{R}" stroke-width="{0.11 * size:.1f}"/>'
         f'<path d="M{a0:.1f},{y} l{hl:.1f},{-hw:.1f} v{2 * hw:.1f} z M{a1:.1f},{y} l{-hl:.1f},{-hw:.1f} v{2 * hw:.1f} z" '
         f'fill="{R}"/>')
    # on the panel
    at, ink = M["panel_print"], M["panel_ink"]
    rich(S(PX["cls"] + PW / 2 - 1), S(at["ca"]), "CA", 26, color=M["panel_shift_ink"], weight=400)
    rich(S(PX["brk"] + PW / 2 - 1), S(at["on"]), "ON", 26, color=ink, weight=400)
    sx, sy, sw, sh = POWER_SWITCH
    for t, yy in zip(("POWER", "ON", "OFF"), at["power"]):
        rich(S(sx + sw / 2), S(yy), t, 26, color=ink, weight=400)
    end()


def japanese_print():
    """The Japanese PC-1350's own print, measured on a photo rectified on the key wells (canvas units);
    drawn after the keys, whose wells place it."""
    layer("print-japanese")
    red, ink = M["shift_ink"], M["panel_ink"]
    wells = svgkit.keymap("\n".join(svgkit.out))

    def frame(cx, cy, w, h, color, d=None):
        """A hairline character cell around (cx, cy), or the path d in it (from its top left corner)."""
        d = d or f"h{w} v{h} h{-w} z"
        emit(f'<path d="M{cx - w / 2:.1f},{cy - h / 2:.1f} {d}" fill="none" stroke="{color}" stroke-width="1.8"/>')

    def kana(cx, cy, text, color):
        if text == "·":
            emit(f'<rect x="{cx - 3:.1f}" y="{cy - 3:.1f}" width="6" height="6" fill="{color}"/>')
            return
        if text.startswith("["):
            text = text[1]
            frame(cx, cy, 26, 32, color)
        emit(f'<text x="{cx:.1f}" y="{cy + 9.2:.1f}" font-family="{FONT_JP}" font-size="24" fill="{color}" '
             f'text-anchor="middle">{text}</text>')

    for name, (shifted, plain) in KANA_PRINT.items():
        w = wells[name]
        x = w["x"] + w["w"] + 21
        if name in ("p", "eq"):
            x = S(AREA_BOX[2]) - 11          # the last column: up to the area's edge
        lower = 53 if w["h"] < 80 else 81
        if shifted:
            kana(x, w["y"] + 15, shifted, red)
        kana(x, w["y"] + lower, plain, ink)

    rich(S(LX + QW / 2), S(QY[2] - 8.5), "SML", 27, color=red, weight=400)
    emit(f'<text x="{S(NX[3] + NW / 2 - 2)}" y="{S(NY[2]) - 9:.1f}" font-family="{FONT_JP}" font-size="26" fill="{red}" '
         f'text-anchor="middle">¥</text>')

    # The punctuation, each in its place in a character cell: right of - the handakuten and the full stop, right of
    # : the middle dot and the comma, of ; the brackets, of , the dakuten and the long vowel's bar.
    w, h = 26, 32
    minus, colon, semi, comma = (wells[n] for n in ("minus", "colon", "semicolon", "comma"))
    x = minus["x"] + minus["w"] + 21
    for cy, color, dy, d in ((minus["y"] + 13, red, -1, f"m{w * 0.6:.1f},0 h{w * 0.4:.1f} v{h} h{-w} v{-h * 0.62:.1f}"),
                             (minus["y"] + 81, ink, 1, f"m{w * 0.6:.1f},{h} h{w * 0.4:.1f} v{-h} h{-w} v{h * 0.62:.1f}")):
        frame(x, cy, w, h, color, d)
        emit(f'<circle cx="{x - w / 2 + 5:.1f}" cy="{cy + dy * (h / 2 - 1):.1f}" r="4" fill="none" stroke="{color}" '
             f'stroke-width="1.8"/>')
    x = colon["x"] + colon["w"] + 23
    cy = colon["y"] + 12.5
    frame(x, cy, w, h, red)
    emit(f'<circle cx="{x}" cy="{cy}" r="3.6" fill="{red}"/>')
    cy = colon["y"] + 79
    frame(x, cy, w, h, ink, f"m{w * 0.6:.1f},{h} h{w * 0.4:.1f} v{-h} h{-w} v{h * 0.7:.1f}")
    emit(f'<path d="M{x - w / 2 + 1:.1f},{cy + h / 2 - 5:.1f} q6,2 8,7 q-5,0 -8,-7 z" fill="{ink}" stroke="{ink}" '
         f'stroke-width="1"/>')
    for cy, color, d in ((semi["y"] + 2, red, "v0 m0,12 v-12 h22"), (semi["y"] + 90, ink, "m0,0 h22 v-12")):
        emit(f'<path d="M{x - 11:.1f},{cy:.1f} {d}" fill="none" stroke="{color}" stroke-width="2.6"/>')
    cy = comma["y"] + 14
    frame(x, cy, w, h, red, f"m{w * 0.7:.1f},0 h{w * 0.3:.1f} v{h} h{-w} v{-h * 0.7:.1f}")
    for dx in (-19, -8):
        emit(f'<path d="M{x + dx:.1f},{cy - h / 2 - 6:.1f} q6,2 8,8 q-6,-1 -8,-8 z" fill="{red}" stroke="{red}" stroke-width="1"/>')
    cy = comma["y"] + 78
    frame(x, cy, w, h, ink)
    emit(f'<path d="M{x - 9},{cy} h18" stroke="{ink}" stroke-width="3.6"/>')
    end()


# ---------------------------------------------------------------- display
def display(text, cursor, segments):
    layer("display")
    x0, y0, x1, y1 = M["bezel_box"]
    if M["bezel_ends"]:
        e = BEZEL_END
        emit(f'<rect x="{S(x0 - e)}" y="{S(y0)}" width="{S(x1 - x0 + 2 * e)}" height="{S(y1 - y0)}" rx="10" '
             f'fill="url(#bezelRim)" stroke="#6f7276" stroke-width="1.5"/>')
    else:
        emit(f'<rect x="{S(x0) - 7}" y="{S(y0) - 6}" width="{S(x1 - x0) + 14}" height="{S(y1 - y0) + 12}" rx="12" fill="url(#bezelRim)"/>')
    rect(M["bezel_box"], rx=2 if M["bezel_ends"] else 8, fill="url(#bezelGrad)")
    rich(S(129), S(45), M["name"], 52, color="#f1f1ef", family=FONT_LOGO, weight=700, fit=S(118))
    rich(S(657), S(M["guard_y"]), "MEMORY SAFE GUARD / AUTO POWER OFF", 20, color="#f4f4f2", weight=600, anchor="end",
         fit=S(177))
    rect(M["window"], rx=4, fill="url(#frameGrad)")
    rect(GLASS, id="lcd-bg", fill="url(#lcdGrad)")
    emit(f'<rect x="{S(GLASS[0])}" y="{S(GLASS[1])}" width="{S(_gw)}" height="5" fill="#000" fill-opacity="0.18"/>')
    dots(text, cursor)
    indicators(segments)
    end()


def dots(text, cursor):
    lines = text.split("|") if text else []
    on = []
    for r, line in enumerate(lines[:ROWS // CELL_H]):
        for c in range(COLUMNS // CELL_W - 1):
            ch = line[c] if c < len(line) else " "
            glyph = FONT.get(ch, FONT["?"]) + ["00000"]
            if cursor == (r, c):
                glyph = glyph[:7] + ["11111"]
            for ry, row in enumerate(glyph):
                for rx, bit in enumerate(row):
                    if bit == "1":
                        on.append((TEXT_LEFT + c * CELL_W + rx, r * CELL_H + ry))
    d = "".join(f"M{S(DOTS_X + x * PITCH):.2f},{S(DOTS_Y + y * PITCH):.2f}h{S(DOT)}v{S(DOT)}h-{S(DOT)}z" for x, y in on)
    emit(f'<path id="lcd-on" d="{d}" fill="{IND_INK}" fill-opacity="{LCD_DOT_OPACITY}"/>')


def indicators(segments):
    emit('<g id="lcd-segments">')
    rows = [(name, row, IND_W[name], name) for name, row in INDICATORS.items()]
    if M["japanese"]:
        rows.append((*KANA, "カナ"))
    for name, row, width, caption in rows:
        h, w = IND_H * PITCH, width * PITCH
        x0, y0 = IND_X - w / 2, DOTS_Y + row * PITCH - h / 2
        box = dict(x=S(x0), y=S(y0), w=S(w), h=S(h), caption=caption)
        SEG_BOX[name] = box
        lit = name in segments
        emit(f'<g id="seg-{name}" class="segment" opacity="{LCD_SEGMENT_OPACITY if lit else 0}">')
        family = ("PCHeros", FONT_SANS) if caption == name else ("PCGothicJP", FONT_JP)
        ink_text(box["x"], box["x"] + box["w"], box["y"], box["y"] + box["h"], caption, IND_INK, 400, family)
        emit("</g>")
    emit("</g>")


def power_switch(position):
    layer("power-switch")
    x, y, w, h = (S(v) for v in POWER_SWITCH)
    emit(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="6" fill="#0c0c0c"/>')
    emit(f'<rect x="{x + 7}" y="{y + 7}" width="{w - 14:.1f}" height="{h - 14:.1f}" rx="4" fill="#1b1b1b"/>')
    sh = (h - 18) / 2
    sy = y + 9 if position == "on" else y + h - 9 - sh
    emit(f'<rect x="{x + 9}" y="{sy:.1f}" width="{w - 18:.1f}" height="{sh:.1f}" rx="3" fill="url(#switchGrad)"/>')
    emit(f'<rect x="{x + 9}" y="{sy:.1f}" width="{w - 18:.1f}" height="3" fill="#ffffff" fill-opacity="0.15"/>')
    end()


def build(text="", cursor=None, segments=frozenset(), power="on", model="1360"):
    """The SVG and its layout."""
    global M
    M = MODELS[model]
    svgkit.out.clear()
    SEG_BOX.clear()
    emit(svgkit.svg_open(W, H))
    defs()
    body_and_prints()
    printed_text()
    display(text, cursor, segments)
    power_switch(power)
    keys()
    if M["japanese"]:
        japanese_print()
    emit("</svg>")
    svg = "\n".join(svgkit.out)
    lcd = dict(x=S(GLASS[0]), y=S(GLASS[1]), w=S(_gw), h=S(_gh), dots_x0=S(DOTS_X), dots_y0=S(DOTS_Y),
               dot_pitch=S(PITCH), dot=S(DOT), columns=COLUMNS, rows=ROWS)
    # The switch's frame in whole pixels, around the drawn one: its overlay (overlay.py) is cut out of a
    # render, pixel for pixel.
    x0, y0, x1, y1 = (S(POWER_SWITCH[0]), S(POWER_SWITCH[1]), S(POWER_SWITCH[0] + POWER_SWITCH[2]),
                      S(POWER_SWITCH[1] + POWER_SWITCH[3]))
    x, y = math.floor(x0), math.floor(y0)
    w, h = math.ceil(x1) - x, math.ceil(y1) - y
    return svg, {"size": [W, H], "keys": svgkit.keymap(svg), "lcd": lcd, "segments": dict(SEG_BOX),
                 "segments_art": dict(file=f"pc{model}-segments.webp", scale=SEGMENTS_ART_SCALE),
                 "power_switch": dict(x=x, y=y, w=w, h=h, position=power),
                 "palette": dict(ink=IND_INK, dot_opacity=LCD_DOT_OPACITY)}


def segments_art(model="1360"):
    """The SVG of the segments' art and the layout: every indicator lit, nothing else, on a clear ground; the
    glass at SEGMENTS_ART_SCALE pixels to a unit."""
    _, layout = build(segments=frozenset([*INDICATORS, KANA[0]]), model=model)
    return svgkit.group_art("lcd-segments", layout["lcd"], SEGMENTS_ART_SCALE, ["PCHeros"] + ["PCGothicJP"] * M["japanese"]), layout


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", choices=MODELS, default="1360")
    ap.add_argument("--text", default="", help="LCD text, its rows separated by | (default: LCD off)")
    ap.add_argument("--cursor", default="", help="ROW,COL of the cursor (default: none)")
    ap.add_argument("--segments", default="", help="lit indicators, e.g. RUN,SHIFT")
    ap.add_argument("--power", choices=("on", "off"), default="on")
    ap.add_argument("--segments-art", action="store_true", help="the segments' art in place of the faceplate")
    ap.add_argument("--keep-svg", action="store_true")
    ap.add_argument("--no-png", action="store_true")
    ap.add_argument("-o", "--out", required=True)
    a = ap.parse_args()
    cursor = tuple(int(v) for v in a.cursor.split(",")) if a.cursor else None
    if a.segments_art:
        svg, layout = segments_art(a.model)
    else:
        svg, layout = build(a.text, cursor, set(a.segments.split(",")) - {""}, a.power, a.model)
    svgkit.finish(a.out, svg, layout, a.keep_svg, a.no_png)


if __name__ == "__main__":
    main()
