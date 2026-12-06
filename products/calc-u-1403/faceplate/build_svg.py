#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools", "pyoxipng"]
# ///
"""Generate the layered, semantic SVG of the PC-1401 / PC-1402 / PC-1403 / PC-1403H / PC-1421 faceplate.

Coordinate system: 2576 x 1150 units; the geometry was measured on a photo of a PC-1403H scaled
to 2576 px width. The five models share the panel; their differences are listed in MODELS.
Fonts, font metrics, the output buffer, rich text and the rendering are in tools/faceplate/svgkit.py.

Layers (bottom to top); body and print-areas lie in the group brushed-plate, whose filter
brushes the plate and the print together:
  case              dark lower case under the plate
  body              aluminium plate
  print-areas       tinted areas: power panel, BASIC panel, grey bands (PC-1421: cream panels)
  lighting          plate shading, bevelled edge
  print-areas-solid unbrushed bars: MATRIX bar, STAT bar (PC-1421: the dark COMP box)
  print-lines       printed frame lines
  print-text        printed labels (shift functions, captions)
  display           bezel with logo, model and memory badge, LCD background, glass captions,
                    dots and status segments (off unless lit)
  power-switch      the POWER slide switch
  keys              key wells, caps and cap labels; data-x/y/w/h = the key well

Usage: build_svg.py [--model 1401|1402|1403|1403h|1421] [--text '10PRINT"Hello, World!"'] [--cursor N]
                    [--segments SML,DE,G,PRO] [--power on|off] [--keep-svg] [--no-png] -o out.svg
Writes the SVG to -o, the PNG next to it (rendered with headless Chrome, losslessly optimised
with oxipng; the SVG is deleted unless --keep-svg) and <name>-layout.json (key wells, LCD dot geometry,
segment boxes named as the core's indicators, the power switch, the lit-LCD palette).
Without --text, --cursor and --segments the LCD is off: the faceplate; with them, a preview.
build() gives the SVG and the layout without writing anything (keys.py uses it).
"""
import argparse
import sys
from pathlib import Path
from xml.sax.saxutils import escape

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools" / "faceplate"))
import svgkit  # noqa: E402  (fonts, output buffer, rich text, rendering)
from svgkit import (BLACK_PRINT, FONT_COND, FONT_GEO, FONT_LOGO, FONT_SANS,  # noqa: E402
                    emit, end, icon, layer, rich)
from lcdfont import FONT  # noqa: E402

W, H = 2576, 1150

# ---------------------------------------------------------------- colours
ALU = "#b9bec4"
ALU_EDGE = "#8d9298"
BAND = "#a7a49d"          # grey printed bands (right section)
PANEL = "#bdb6a8"         # warm grey printed panels (left)
SHIFT_BROWN = "#784421"   # second-function labels and the MATRIX/STAT bars
ORANGE_1403 = "#ee9820"   # PC-1403/1403H: the logo rule and the 32KB badge
ORANGE_1402 = "#efb81c"   # PC-1402: the logo rule and the 10.2KB badge, yellower than the 32KB
FIN_PANEL = "#cdc8a3"     # PC-1421: cream printed areas (power panel, financial keys)
FIN_BOX = "#2b221b"       # PC-1421: dark box behind COMP
FIN_ORANGE = "#e08a45"    # PC-1421: RCL on the dark box

CAPS = {
    #          face      face-top  skirt     label
    "grey":   ("#c3c0ba", "#d2cfc9", "#9d9a94", "#121212"),
    "brown":  ("#3d3123", "#54452f", "#2a2219", "#f4f3ef"),
    "green":  ("#2f5a4a", "#3d6c5b", "#21423a", "#e2ece6"),
    "yellow": ("#f2ab14", "#f7bd3a", "#c98a08", "#121212"),
    "orange": ("#fea101", "#feb43a", "#c97d00", "#121212"),   # PC-1403/1403H SHIFT
    "red":    ("#ee5530", "#f46a45", "#c03e20", "#ffffff"),
    # PC-1401/1402: brushed-metal caps in the plate colour (ALU), deep red C·CE
    "metal":  ("#b9bdc2", "#cbcfd3", "#868a8e", "#161616"),
    "darkred": ("#b5252a", "#c63a3c", "#83181c", "#ffffff"),
}
BLUE_LABEL = "#4db6ee"

# ---------------------------------------------------------------- models
# The PC-1403H is the base; the others only list what differs from it.
#   badge       memory badge, a key of BADGES, or None
#   matrix      MATRIX frame/bar/caption on the keyboard, MATRIX caption + segment on the LCD
#   sml         SML key and SML status segment
#   lowercase   LCD can show lower case (otherwise the text is upper-cased)
#   glass       printed captions right of the LCD: name -> (caption x, segment bar x)
#   panels      warm grey tinted power panel and BASIC keyword panel (A-, and Z-SPC rows)
#   divider     interrupted vertical line between the left and right keyboard halves
#   grey_keys   cap scheme of all grey keys; cce = cap scheme of C·CE
#   fse         legend of the F<->E key
#   shift_cap   cap scheme of SHIFT; shift_ink = colour of the second-function labels
#   stat_bar, logo_rule, bezel (3 stops), lcd (3 stops)   colours
#   lcd_glass   the generation's glass, a key of GLASSES
#   fin         PC-1421 financial keyboard: cream panels, financial keys + labels, other glass captions
#   subtitle    printed text right of the logo, or None
MODELS = {"1403h": dict(
    name="Calc-U-1403H", badge="32KB", matrix=True, sml=True, lowercase=True,
    glass={"MATRIX": (1161, 1188), "STAT": (1250, 1250), "PRINT": (1327, 1312)}, segments="SML,DE,G,PRO",
    panels=True, divider=False, grey_keys="grey", cce="red", fse="FSE", shift_cap="orange", shift_ink=SHIFT_BROWN,
    stat_bar=SHIFT_BROWN, logo_rule=ORANGE_1403, bezel=("#6f6557", "#5a5044", "#3c3328"),
    lcd=("#c6cc8c", "#b9c07c", "#a9b16f"), lcd_glass="1403", fin=False, subtitle=None)}
_PC140X = dict(
    matrix=False, sml=False, lowercase=False,
    glass={"STAT": (1180, 1189.5), "PRINT": (1254, 1252)}, segments="DE,G,PRO",
    panels=False, divider=True, grey_keys="metal", cce="darkred", fse=[("F", ""), ("↔", ""), ("E", "")],
    shift_cap="yellow",
    bezel=("#4a3727", "#33251a", "#1e150e"), lcd=("#bfc39b", "#b2b78e", "#a5a983"), lcd_glass="1401")
MODELS["1403"] = dict(MODELS["1403h"], name="Calc-U-1403", badge=None)
MODELS["1402"] = dict(MODELS["1403h"], **_PC140X, name="Calc-U-1402", badge="10.2KB", logo_rule=ORANGE_1402)
MODELS["1401"] = dict(MODELS["1403h"], **_PC140X, name="Calc-U-1401", badge=None, logo_rule="#cfc8bc",
                      stat_bar="#a8592b")
MODELS["1421"] = dict(MODELS["1401"], name="Calc-U-1421", fin=True, subtitle="Business/Financial Computer", grey_keys="grey",
                      glass={}, segments="PRO")
# PC-1421 glass captions (measured on the photo): text -> (caption x, segment bar x or None, inverted box width)
FIN_GLASS = {"PRINT": (587, 587, 0), "FIN": (665, 665, 0), "STAT": (719, 719, 0), "CAL": (800, None, 70),
             "RUN": (1157, 1157, 0), "PRO": (1220, 1220, 0), "BASIC": (1310, None, 88)}
M = MODELS["1403h"]  # selected in main()

# ---------------------------------------------------------------- defs
def defs():
    emit("<defs>")
    emit(f"<style>{svgkit.font_faces()}</style>")
    # brushed aluminium: horizontal streak noise mixed into the source graphic
    emit("""
<filter id="brushed" x="0" y="0" width="1" height="1" filterUnits="objectBoundingBox" color-interpolation-filters="sRGB">
  <feTurbulence type="fractalNoise" baseFrequency="0.0018 0.42" numOctaves="3" seed="7" result="n1"/>
  <feTurbulence type="fractalNoise" baseFrequency="0.02 0.9" numOctaves="2" seed="3" result="n2"/>
  <feComposite in="n1" in2="n2" operator="arithmetic" k2="0.6" k3="0.4" result="n"/>
  <feColorMatrix in="n" type="matrix" values="0.33 0.33 0.33 0 0  0.33 0.33 0.33 0 0  0.33 0.33 0.33 0 0  0 0 0 0 1" result="g"/>
  <feComposite in="SourceGraphic" in2="g" operator="arithmetic" k2="1" k3="0.46" k4="-0.23" result="mix"/>
  <feComposite in="mix" in2="SourceGraphic" operator="in"/>
</filter>
<filter id="soft" x="-20%" y="-20%" width="140%" height="160%"><feGaussianBlur stdDeviation="4"/></filter>
<filter id="soft2" x="-20%" y="-20%" width="140%" height="160%"><feGaussianBlur stdDeviation="1.6"/></filter>
<filter id="lcdshadow" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="1.4"/></filter>
<linearGradient id="aluLight" x1="0" y1="0" x2="0.35" y2="1">
  <stop offset="0" stop-color="#ffffff" stop-opacity="0.18"/>
  <stop offset="0.5" stop-color="#ffffff" stop-opacity="0"/>
  <stop offset="1" stop-color="#000000" stop-opacity="0.10"/>
</linearGradient>
<linearGradient id="bezelGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="{bz[0]}"/>
  <stop offset="0.2" stop-color="{bz[1]}"/>
  <stop offset="1" stop-color="{bz[2]}"/>
</linearGradient>
<linearGradient id="bezelRim" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#e4e8ec"/>
  <stop offset="1" stop-color="#7c8188"/>
</linearGradient>
<linearGradient id="lcdGrad" x1="0" y1="0" x2="1" y2="0.3">
  <stop offset="{lo[0]}" stop-color="{lc[0]}"/>
  <stop offset="{lo[1]}" stop-color="{lc[1]}"/>
  <stop offset="{lo[2]}" stop-color="{lc[2]}"/>
</linearGradient>
<linearGradient id="glassGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#5c6566"/>
  <stop offset="1" stop-color="#76807f"/>
</linearGradient>
<linearGradient id="capShade" x1="0" y1="0" x2="1" y2="0">
  <stop offset="0" stop-color="#ffffff" stop-opacity="0.10"/>
  <stop offset="0.75" stop-color="#000000" stop-opacity="0"/>
  <stop offset="1" stop-color="#000000" stop-opacity="0.18"/>
</linearGradient>
<linearGradient id="switchGrad" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#3a3a3a"/>
  <stop offset="1" stop-color="#151515"/>
</linearGradient>
<clipPath id="bodyClip"><rect x="20" y="24" width="2532" height="1072" rx="22"/></clipPath>
<filter id="brushedCap" x="0" y="0" width="1" height="1" filterUnits="objectBoundingBox" color-interpolation-filters="sRGB">
  <feTurbulence type="fractalNoise" baseFrequency="0.006 0.55" numOctaves="2" seed="11" result="n"/>
  <feColorMatrix in="n" type="matrix" values="0.33 0.33 0.33 0 0  0.33 0.33 0.33 0 0  0.33 0.33 0.33 0 0  0 0 0 0 1" result="g"/>
  <feComposite in="SourceGraphic" in2="g" operator="arithmetic" k2="1" k3="0.55" k4="-0.27" result="mix"/>
  <feComposite in="mix" in2="SourceGraphic" operator="in"/>
</filter>
""".replace("{bz[0]}", M["bezel"][0]).replace("{bz[1]}", M["bezel"][1]).replace("{bz[2]}", M["bezel"][2])
       .replace("{lc[0]}", M["lcd"][0]).replace("{lc[1]}", M["lcd"][1]).replace("{lc[2]}", M["lcd"][2])
       .replace("{lo[0]}", f"{LCD_GRAD_OFFSETS[0]:g}").replace("{lo[1]}", f"{LCD_GRAD_OFFSETS[1]:g}")
       .replace("{lo[2]}", f"{LCD_GRAD_OFFSETS[2]:g}"))
    emit("</defs>")


# ---------------------------------------------------------------- body & prints
def body_and_prints():
    layer("case")
    # dark plastic lower case visible under the plate
    emit('<rect x="24" y="1060" width="2524" height="58" rx="14" fill="#141414"/>')
    emit('<rect x="24" y="1060" width="2524" height="58" rx="14" fill="none" stroke="#2c2c2c" stroke-width="2"/>')
    end()

    # body + printed areas inside one filtered group -> brushing goes through ink
    emit('<g id="brushed-plate" filter="url(#brushed)">')
    layer("body")
    emit(f'<rect id="plate" x="20" y="24" width="2532" height="1072" rx="22" fill="{ALU}"/>')
    end()
    layer("print-areas")
    if M["fin"]:
        emit(f'<rect id="power-panel" x="72" y="62" width="182" height="368" fill="{FIN_PANEL}"/>')
        emit(f'<rect id="fin-panel" x="1606" y="68" width="894" height="358" fill="{FIN_PANEL}"/>')
    if M["panels"]:
        # power panel
        emit(f'<rect id="power-panel" x="72" y="62" width="182" height="368" fill="{PANEL}"/>')
        # keyboard BASIC panel (L-shape)
        emit(f'<path id="basic-panel" d="M100,779 H1597 V910 H1298 V1051 H100 Z" fill="{PANEL}" fill-opacity="0.75"/>')
    # right-hand grey bands (with a divider line they start right next to it)
    x0 = 1606 if M["divider"] else 1615
    if not M["fin"]:
        emit(f'<rect id="band1" x="{x0}" y="68" width="{2500 - x0}" height="119" fill="{BAND}"/>')
        emit(f'<rect id="band2" x="{x0}" y="193" width="{2352 - x0}" height="112" fill="{BAND}"/>')
        emit(f'<path id="band3" d="M{x0},311 H2500 V382 H2205 V426 H{x0} Z" fill="{BAND}"/>')
    end()
    emit("</g>")

    layer("lighting")
    emit('<rect x="20" y="24" width="2532" height="1072" rx="22" fill="url(#aluLight)"/>')
    # bevelled plate edge
    emit('<rect x="21" y="25" width="2530" height="1070" rx="21" fill="none" stroke="#eef1f4" stroke-opacity="0.7" stroke-width="2"/>')
    emit(f'<rect x="20" y="24" width="2532" height="1072" rx="22" fill="none" stroke="{ALU_EDGE}" stroke-width="1.5"/>')
    end()

    layer("print-areas-solid")
    if M["matrix"]:
        emit(f'<rect id="matrix-bar" x="703" y="503" width="296" height="37" fill="{SHIFT_BROWN}"/>')
    if M["fin"]:
        emit(f'<rect id="comp-box" x="1604" y="68" width="154" height="122" fill="{FIN_BOX}"/>')
    else:
        emit(f'<rect id="stat-bar" x="2355" y="193" width="145" height="24" fill="{M["stat_bar"]}"/>')
    end()

    layer("print-lines")
    s = f'fill="none" stroke="{BLACK_PRINT}" stroke-width="2.4"'
    # MODE frame with gap for the word
    emit(f'<path {s} d="M196,541 H100 V642 H397 V541 H300"/>')
    if M["matrix"]:
        emit(f'<path {s} d="M703,503 V642 H999 V503"/>')
    if M["divider"]:
        # BASIC outline is open to the right; the divider (interrupted where the outline meets it) closes it
        emit(f'<path {s} d="M1600,779 H100 V1051 H1298 V910 H1600"/>')
        emit(f'<path id="divider" {s} d="M1604,70 V774 M1604,784 V905 M1604,915 V1052"/>')
    else:
        emit(f'<path {s} d="M100,779 H1597 V910 H1298 V1051 H100 Z"/>')
    if M["fin"]:
        # financial key frame, separators between the financial keys, CD/(x,y)/DATA column
        emit(f'<path id="fin-frame" {s} d="M1604,68 H2352 V308 H2058 V426 H1604 Z"/>')
        seps = "".join(f"M{x},{RG_Y[1] - 12} V{RG_Y[1] + KH} " for x in (1760.5, 1909.5, 2058, 2205.5))
        seps += "".join(f"M{x},{RG_Y[2] - 12} V{RG_Y[2] + KH} " for x in (1760.5, 1909.5))
        emit(f'<path id="fin-separators" fill="none" stroke="{BLACK_PRINT}" stroke-width="1.8" d="{seps.strip()}"/>')
        emit(f'<path {s} d="M2320,433 H2500 V900 H2320 Z M2320,590 H2500 M2320,746 H2500"/>')
        end()
        return
    # STAT frame + right column
    emit(f'<path {s} d="M2355,217 V305 H2500"/>')
    emit(f'<path {s} d="M2500,193 V930 H2320 V465"/>')
    emit(f'<path {s} d="M2205,382 H2229 M2335,382 H2377 M2484,382 H2506"/>')
    emit(f'<path {s} d="M2205,382 V465 H2500 M2352,382 V465"/>')
    emit(f'<path {s} d="M2320,620 H2500 M2320,776 H2500"/>')
    end()


# ---------------------------------------------------------------- keys
LEFT_X = [114, 265, 415, 566, 716, 867, 1017, 1167, 1317, 1467]
LEFT_Y = [557, 692, 827, 962]
RG_X = [1630, 1779, 1928, 2076, 2223, 2370]
RG_Y = [106, 225, 345]
BR_X = [1631, 1810, 1988, 2165, 2341]
BR_Y = [471, 628, 784, 940]
KW, KH = 112, 75
BW, BH = 140, 105


def cap_geom(x, y, w, h):
    # fixed margins (not proportional) so wide keys like ENTER get the same black rim
    big = h > 90
    ml, mr = (7.7, 15.4) if big else (4.5, 14.0)
    cx = x + ml
    cy = y + h * (0.07 if big else 0.06)
    cw = w - ml - mr
    ch = h * 0.83
    return cx, cy, cw, ch


def key(ident, x, y, w, h, scheme, label, size=34, family=FONT_SANS, weight=600, fit=None, label_color=None,
        lpos=None, medium=False):
    scheme = {"grey": M["grey_keys"], "red": M["cce"]}.get(scheme, scheme)  # model-specific cap colours
    face, face_top, skirt, lcol = CAPS[scheme]
    lcol = label_color or lcol
    cx, cy, cw, ch = cap_geom(x, y, w, h)
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    # drop shadow on the plate
    emit(f'<rect x="{x + 4}" y="{y + 6}" width="{w}" height="{h}" rx="9" fill="#000" fill-opacity="0.35" filter="url(#soft)"/>')
    # well
    emit(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="7" fill="#0d0c0b"/>')
    emit(f'<rect x="{x + 0.8}" y="{y + 0.8}" width="{w - 1.6}" height="{h - 1.6}" rx="6.5" fill="none" stroke="#ffffff" stroke-opacity="0.10" stroke-width="1.4"/>')
    # cap body shadow inside well (cap side towards bottom/right)
    emit(f'<rect x="{cx + 2}" y="{cy + 3}" width="{cw + 4}" height="{ch + 6}" rx="5" fill="#000" fill-opacity="0.6" filter="url(#soft2)"/>')
    # skirt (front face of cap)
    emit(f'<rect x="{cx:.1f}" y="{cy:.1f}" width="{cw:.1f}" height="{ch:.1f}" rx="4" fill="{skirt}"/>')
    # top face
    fh = ch * 0.90
    brushed = ' filter="url(#brushedCap)"' if scheme == "metal" else ""
    emit(f'<rect x="{cx:.1f}" y="{cy:.1f}" width="{cw:.1f}" height="{fh:.1f}" rx="4" fill="{face}"{brushed}/>')
    if scheme == "brown":
        emit(f'<rect x="{cx:.1f}" y="{cy:.1f}" width="{cw:.1f}" height="{ch*0.10:.1f}" rx="3" fill="{face_top}"/>')
    else:
        emit(f'<rect x="{cx + 1:.1f}" y="{cy + 0.8:.1f}" width="{cw - 2:.1f}" height="{ch*0.08:.1f}" rx="3" fill="{face_top}"/>')
    emit(f'<rect x="{cx:.1f}" y="{cy:.1f}" width="{cw:.1f}" height="{fh:.1f}" rx="4" fill="url(#capShade)"/>')
    emit(f'<line x1="{cx + 3:.1f}" y1="{cy + 0.8:.1f}" x2="{cx + cw - 3:.1f}" y2="{cy + 0.8:.1f}" stroke="#fff" stroke-opacity="0.35" stroke-width="1.2"/>')
    # label
    lx, ly = cx + cw / 2, cy + fh / 2
    if lpos:
        lx, ly = lx + lpos[0], ly + lpos[1]
    if isinstance(label, tuple) and label[0] == "icon":
        icon(label[1], lx, ly, size, lcol)
    elif label is not None:
        rich(lx, ly, label, size, color=lcol, family=family, weight=weight, fit=fit, vcap=True,
             style=f"stroke:{lcol};stroke-width:0.9;stroke-linejoin:round" if medium else "")
    emit("</g>")


def keys():
    layer("keys")
    C = dict(family=FONT_COND, weight=700)                  # bold condensed (SML, C-CE)
    CM = dict(family=FONT_COND, weight=400, medium=True)    # medium condensed (CAL, BASIC, ...)
    # --- left block, row 0
    r0 = [("cal", "green", "CAL", CM), ("basic", "green", "BASIC", dict(CM, fit=80)), ("brk", "grey", "BRK", CM),
          ("def", "grey", "DEF", CM), ("down", "grey", ("icon", "down"), {}), ("up", "grey", ("icon", "up"), {}),
          ("left", "grey", ("icon", "left"), {}), ("right", "grey", ("icon", "right"), {}),
          ("sml", "grey", "SML", C), ("shift", M["shift_cap"], "SHIFT", dict(CM, fit=80))]
    for i, (n, sch, lab, kw) in enumerate(r0):
        if n == "sml" and not M["sml"]:
            continue
        key(n, LEFT_X[i], LEFT_Y[0], KW, KH, sch, lab, size=37 if kw else 26, **kw)
    for i, ch in enumerate("QWERTYUIOP"):
        key(ch.lower(), LEFT_X[i], LEFT_Y[1], KW, KH, "grey", ch, size=36)
    for i, ch in enumerate("ASDFGHJKL,"):
        key("comma" if ch == "," else ch.lower(), LEFT_X[i], LEFT_Y[2], KW, KH, "grey", ch, size=36 if ch != "," else 44)
    for i, ch in enumerate("ZXCVBNM"):
        key(ch.lower(), LEFT_X[i], LEFT_Y[3], KW, KH, "grey", ch, size=36)
    key("spc", LEFT_X[7], LEFT_Y[3], KW, KH, "grey", "SPC", size=38, **CM)
    key("enter", 1317, 960, 262, KH, "grey", "ENTER", size=38, **CM)

    # --- right grey keys
    rg = [
        [("hyp", "grey", "hyp", {}), ("sin", "grey", "sin", {}), ("cos", "grey", "cos", {}),
         ("tan", "grey", "tan", {}), ("fse", "grey", M["fse"], {}), ("cce", "red", "C·CE", C)],
        [("hex", "grey", [("→", "sab"), ("HEX", "c")], {"weight": 700, "size": 31}), ("deg", "grey", [("→", "sab"), ("DEG", "c")], {"weight": 700, "size": 31}),
         ("ln", "grey", "ln", {}), ("log", "grey", "log", {}),
         ("recip", "grey", [("1/", ""), ("x", "ib")], {}), ("stat", "grey", ("icon", "updown"), {})],
        [("exp", "grey", "EXP", {}), ("pow", "grey", [("y", "ib"), ("x", "ib^")], {}), ("sqrt", "grey", ("icon", "sqrt"), {}),
         ("sq", "grey", [("x", "ib"), ("2", "^")], {}), ("lpar", "grey", "(", {}), ("rpar", "grey", ")", {})],
    ]
    if M["fin"]:
        P = [("P", "c"), ("1", "_c"), ("/", "c"), ("P", "c"), ("2", "_c")]
        rg = [
            [("comp", "grey", "COMP", C), ("amrt", "grey", "AMRT", C), ("p1p2", "grey", P, C),
             ("acc", "grey", "ACC", C), ("cfi", "grey", [("CF", ""), ("i", "ib")], {}), ("cce", "red", "C·CE", C)],
            [("fin-n", "grey", "n", {}), ("fin-i", "grey", "i", {}), ("pv", "grey", "PV", C),
             ("fv", "grey", "FV", C), ("pmt", "grey", "PMT", C), ("pct", "grey", "%", {})],
            [("cst", "grey", "CST", C), ("sel", "grey", "SEL", C), ("mar", "grey", "MAR", C),
             ("pow", "grey", [("y", "ib"), ("x", "ib^")], {}), ("recip", "grey", [("1/", ""), ("x", "ib")], {}),
             ("sqrt", "grey", ("icon", "sqrt"), {})],
        ]
    for r, row in enumerate(rg):
        for i, (n, sch, lab, kw) in enumerate(row):
            kw = dict(kw)
            size = 36 if kw.get("family") != FONT_COND else 40
            if n in ("hex", "deg"):
                size = kw.pop("size")
            if isinstance(lab, tuple):
                size = 24
            if n in ("comp", "amrt", "p1p2", "pmt"):
                kw["fit"] = 78
            kw.setdefault("weight", 700)
            key(n, RG_X[i], RG_Y[r], KW, KH, sch, lab, size=size, **kw)

    # --- brown keys
    br = [
        [("7", "7"), ("8", "8"), ("9", "9"), ("div", [("÷", ""), ("/", "")]), ("xm", [("X", "i"), ("→", "sab"), ("M", "b")])],
        [("4", "4"), ("5", "5"), ("6", "6"), ("mul", [("×", ""), ("∗", "")]), ("rm", "RM(" if M["fin"] else "RM")],
        [("1", "1"), ("2", "2"), ("3", "3"), ("minus", "−"), ("mplus", "M+)" if M["fin"] else "M+")],
        [("0", "0"), ("sign", "+/−"), ("dot", ("icon", "dot")), ("plus", "+"), ("eq", "=")],
    ]
    for r, row in enumerate(br):
        for i, (n, lab) in enumerate(row):
            col = BLUE_LABEL if i == 4 and r < 3 else None
            size = 44
            if n in ("xm", "rm", "mplus"):
                size = 40
            if n in ("minus", "plus", "eq", "mul", "div", "sign"):
                size = 54
            if isinstance(lab, tuple):
                size = 24
            key(n, BR_X[i], BR_Y[r], BW, BH, "brown", lab, size=size, family=FONT_GEO, weight=700, label_color=col)
    end()


# ---------------------------------------------------------------- printed text
def label_pos(x, y, w, dy):
    cx, _, cw, _ = cap_geom(x, y, w, KH)
    return cx + cw / 2, y + dy


def printed_text():
    layer("print-text")
    R, K = M["shift_ink"], BLACK_PRINT
    # power area
    for t, yy in (("POWER", 160), ("ON", 222), ("OFF", 365)):
        rich(165, yy, t, 27, color="#2a2a2a", weight=400)
    # row 0 captions
    rich(248, 541, "MODE", 27, color=K, weight=400)
    rich(*label_pos(LEFT_X[2], LEFT_Y[0], KW, -19), "ON", 27, color=K, weight=400)
    if M["matrix"]:
        rich(851, 521, "MATRIX", 28, color="#f4f0ec", weight=500)
    rich(*label_pos(LEFT_X[6], LEFT_Y[0], KW, -19), "DEL", 27, color=K, weight=400)
    rich(*label_pos(LEFT_X[7], LEFT_Y[0], KW, -19), "INS", 27, color=K, weight=400)
    # row 1 shift symbols
    for i, t in enumerate(['!', '"', '#', '$', '%', '&', '?', '@', ':', ';']):
        rich(*label_pos(LEFT_X[i], LEFT_Y[1], KW, -21 + (7 if t == '"' else 0)), t, 29 if t != '"' else 40, color=R, weight=400)
    for i, t in enumerate(["INPUT", "IF", "THEN", "GOTO", "FOR", "TO", "STEP", "NEXT", "LIST", "RUN"]):
        rich(*label_pos(LEFT_X[i], LEFT_Y[2], KW, -18), t, 27, color=R, weight=400)
    for i, t in enumerate(["PRINT", "USING", "GOSUB", "RETURN", "DIM", "END", "CSAVE", "CLOAD"]):
        rich(*label_pos(LEFT_X[i], LEFT_Y[3], KW, -18), t, 27, color=R, weight=400)
    # P<->NP
    rich(1410, 942, "P", 27, color=R, weight=400)
    rich(1478, 942, "NP", 27, color=R, weight=400)
    emit(f'<path d="M1424,942 h28" stroke="{R}" stroke-width="2.6"/>'
         f'<path d="M1421,942 l8,-6 v12 z M1455,942 l-8,-6 v12 z" fill="{R}"/>')

    if M["fin"]:
        fin_text()
        end()
        return
    # right gray rows
    rows = [
        [[("archyp", "")], [("sin", ""), ("−1", "^")], [("cos", ""), ("−1", "^")], [("tan", ""), ("−1", "^")],
         [("TAB", "")], [("CA", "")]],
        [[("→", "sab"), ("DEC", "")], [("→", "sab"), ("D.MS", "")], [("e", "i"), ("x", "i^"), (" E", "k")], [("10", ""), ("x", "i^"), (" F", "k")],
         [("→", "sab"), ("rθ", "i")], None],
        [[("π", "i"), ("  A", "k")], [("x", "i^"), ("√", ""), ("y", "i"), ("  B", "k")], [("3", "^"), ("√", ""), ("  C", "k")],
         [("Δ%", ""), (" D", "k")], [("→", "sab"), ("xy", "i")], [("n", "i"), ("!", "")]],
    ]
    for r, row in enumerate(rows):
        for i, segs in enumerate(row):
            if segs is None:
                continue
            x, y = label_pos(RG_X[i], RG_Y[r], KW, -16)
            rich(x, y, segs, 28, color=R, weight=400)
    rich(2427, 205, "STAT", 23, color="#f4f0ec", weight=500)
    # STAT sub labels
    rich(2232, 444, "n", 28, color=K, weight=400)
    rich(2300, 444, [("Σ", ""), ("xy", "i")], 28, color=R, weight=400)
    rich(2388, 444, [("Σ", ""), ("x", "i")], 28, color=K, weight=400)
    rich(2466, 444, [("Σ", ""), ("x", "i"), ("2", "^")], 28, color=R, weight=400)
    rich(2376, 600, [("Σ", ""), ("y", "i")], 28, color=K, weight=400)
    rich(2464, 600, [("Σ", ""), ("y", "i"), ("2", "^")], 28, color=R, weight=400)
    rich(2412, 757, [("(", ""), ("x", "i"), (", ", ""), ("y", "i"), (")", "")], 28, color=K, weight=500)
    rich(2369, 913, "DATA", 25, color=K, weight=500)
    rich(2470, 913, "CD", 25, color=R, weight=400)

    # brown key shift labels
    brl = [
        [[("y", "i")], [("s", ""), ("y", "i")], [("σ", "i"), ("y", "i")], None],
        [[("x", "i")], [("s", ""), ("x", "i")], [("σ", "i"), ("x", "i")], [("<", "")]],
        [[("r", "")], [("a", "")], [("b", "")], [(">", "")]],
        [[("x", "i"), ("′", "g")], [("y", "i"), ("′", "g")], [("DRG", "")], [("∧", "g")]],
    ]
    for r, row in enumerate(brl):
        for i, segs in enumerate(row):
            if segs is None:
                continue
            cx, _, cw, _ = cap_geom(BR_X[i], BR_Y[r], BW, BH)
            x, y = cx + cw / 2, BR_Y[r] - 20
            rich(x, y, segs, 28, color=R, weight=400)
            if r < 2 and i == 0:  # mean bar over x / y
                emit(f'<line x1="{x - 7:.1f}" y1="{y - 15:.1f}" x2="{x + 7:.1f}" y2="{y - 15:.1f}" stroke="{R}" stroke-width="2"/>')
    end()


def fin_text():
    """PC-1421: shift labels of the financial keys, statistics labels on the brown keys, DAYS line."""
    R = M["shift_ink"]
    rows = [
        [None, [("STO", "")], [("NPV", "")], [("IRR", "")], [("N", ""), ("i", "i")], [("CA", "")]],
        [[("×12", "")], [("÷12", "")], [("→", "sab"), ("APR", "")], [("→", "sab"), ("EFF", "")],
         [("n", "i"), ("!", "")], [("Δ%", "")]],
        [[("BGN", "")], [("TAB", "")], [("MU", "")], [("e", "i"), ("x", "i^")], [("ln", "")],
         [("x", "i"), ("2", "^")]],
    ]
    for r, row in enumerate(rows):
        for i, segs in enumerate(row):
            if segs is not None:
                rich(*label_pos(RG_X[i], RG_Y[r], KW, -16), segs, 28, color=R, weight=400)
    rich(*label_pos(RG_X[0], RG_Y[0], KW, -16), "RCL", 28, color=FIN_ORANGE, weight=400)
    brl = [
        [[("y", "i")], [("s", ""), ("y", "i")], [("σ", "i"), ("y", "i")], [("r", "")], [("CD", "k")]],
        [[("x", "i")], [("s", ""), ("x", "i")], [("σ", "i"), ("x", "i")], [("a <", "")],
         [("(", "k"), ("x", "ik"), (", ", "k"), ("y", "ik"), (")", "k")]],
        [[("Σ", ""), ("xy", "i")], [("Σ", ""), ("y", "i")], [("Σ", ""), ("y", "i"), ("2", "^")], [("b >", "")],
         [("DATA", "k")]],
        [[("n", "i")], [("Σ", ""), ("x", "i")], [("Σ", ""), ("x", "i"), ("2", "^")],
         [("x", "i"), ("′", "g"), (" ∧", "g")], [("y", "i"), ("′", "g")]],
    ]
    for r, row in enumerate(brl):
        for i, segs in enumerate(row):
            cx, _, cw, _ = cap_geom(BR_X[i], BR_Y[r], BW, BH)
            x, y = cx + cw / 2, BR_Y[r] - 20
            rich(x, y, segs, 28, color=R, weight=400)
            if r < 2 and i == 0:  # mean bar over x / y
                emit(f'<line x1="{x - 7:.1f}" y1="{y - 15:.1f}" x2="{x + 7:.1f}" y2="{y - 15:.1f}" stroke="{R}" stroke-width="2"/>')
    # day count basis under the bottom row: I(360) -- II(365) -- [DAYS]
    y = 1068
    rich(1703, y, "I(360)", 24, color=R, weight=400)
    rich(1878, y, "II(365)", 24, color=R, weight=400)
    emit(f'<path d="M1746,{y} H1832 M1922,{y} H1962" stroke="{R}" stroke-width="2.2"/>')
    emit(f'<rect x="1964" y="{y - 13}" width="64" height="26" fill="{R}"/>')
    rich(1996, y, "DAYS", 21, color="#f4f0ec", weight=500, fit=54)


# ---------------------------------------------------------------- display
# Each generation has its glass (G, selected in build()): the LCD rectangle, the dot grid, the
# top row of status segments and the mode bars; the model's `glass` adds its own captioned bars.
CELL_COLUMNS, CELL_ROWS = 5, 7


def _bx(xb):  # x on a close-up of the PC-1403H's display -> panel x (via character cells: 190 -> 484, pitch 93.3 -> 36.5)
    return 484 + (xb - 190) * 0.391


# The lit-LCD palette: dot and segment opacity and the light letter of the inverted M; the ink and
# the faint ghost of an off dot or segment are the glass's (GLASSES); the background is the model's
# lcd gradient at these offsets.
LCD_DOT_OPACITY, LCD_SEGMENT_OPACITY = 0.93, 0.92
LCD_INVERTED_TEXT = "#bcc37e"
LCD_INVERTED = ("M",)
LCD_GRAD_OFFSETS = (0, 0.55, 1)
SEG_FONT_WEIGHT = 700
SEG_FONT = svgkit.face("PCHerosCn", SEG_FONT_WEIGHT)[1]   # FONT_COND bold: the segments' letters
SEG_FONT_SIZE = 24.5
# The segments as the PC-1401's glass draws them: Heros bold, each caption's ink fitted to its measured box.
SEG_BOX_FONT_SIZE = 29.5   # cap height 21.5 (Heros' caps are 0.729 em)
# Each top-row segment shows its name as its caption, but these; every caption is stretched to its
# segment's width (textLength). The mode bars have none.
SEG_CAPTIONS = {"KANA": "カナ", "SMALL": "小"}


def _split_deg(top):
    """DE and G in place of the measured word DEG: its letters are stretched to the word's width,
    so each part gets the share of the word's advance that its letters have."""
    x0, x1 = top["DEG"]
    adv = lambda t: svgkit.advance(t, SEG_FONT, SEG_FONT_SIZE)  # noqa: E731
    cut = x0 + (x1 - x0) * adv("DE") / adv("DEG")
    out = {}
    for n, r in top.items():
        out.update({"DE": (x0, cut), "G": (cut, x1)} if n == "DEG" else {n: r})
    return out


GLASSES = {
    # PC-1403H and PC-1403: 24 cells. Status segments of the top row, named as the core's indicators
    # (Sc61860Lcd), mapped from an oblique close-up of the display via the 24-cell character grid, which
    # lies in the same plane as the segments. The photo shows DE and G as one word DEG; they are two
    # segments (bits 5 and 4 of 7C), split below by the letters drawn. Mode bars: unlabeled ones from
    # the close-up, labeled ones directly above their printed ticks.
    "1403": dict(
        lcd=dict(x=488, y=195, w=878, h=187), chars=24,
        dot_pitch=(6.08, 10.75), dot=(5.0, 9.3), text=(492, 255),
        top_y=222, top=_split_deg({n: (_bx(a), _bx(b)) for n, a, b in (
            ("BUSY", 225, 385), ("DEF", 400, 525), ("SHIFT", 690, 850), ("HYP", 865, 1000),
            ("KANA", 1290, 1370), ("SMALL", 1395, 1470), ("SML", 1490, 1630), ("DEG", 1650, 1755),
            ("RAD", 1760, 1900), ("(", 2150, 2178), (")", 2212, 2240), ("M", 2285, 2333), ("E", 2345, 2385))}),
        bars={"BAR1": 507, "CAL": 583, "RUN": 647, "PRO": 712, "BAR5": 776},
        stride=6, ink="#1d2218", ghost=("#000000", 0.010), dot_shadow=True),
    # PC-1401 and PC-1402 (the PC-1421's dots too): 16 cells, measured on close-ups of the glass, each
    # tied to the dot grid seen in it (PC-1403-Ref PC-140x/PC-140x-Display.md, glass geometry). A cell
    # every 6.35 pitches; the dots fill their pitch but for thin gaps, without a shadow; lit blue-black,
    # unlit a faint blue. Segments, bars and captions as measured, in panel units: the segments' and
    # captions' ink boxes (top_ink, caption_ink), the M's letter inset in its box; the ticks hang from
    # the window's edge on the bars' centres; the bracket runs from RUN's tick into the BASIC box.
    "1401": dict(
        lcd=dict(x=497, y=195, w=895, h=187), chars=16,
        dot_pitch=(8.08, 10.85), dot=(7.13, 9.93), text=(539.3, 264.0),
        stride=6.35, ink="#171c2c", ghost=("#1c2a4a", 0.03), dot_shadow=False,
        top_y=232.25, top_ink=(221.5, 243.0), inverted_inset=(2.5, 2.4), top={
            "BUSY": (540.8, 611.4), "DEF": (621.7, 671.2), "SHIFT": (730.8, 812.1), "HYP": (826.7, 883.7),
            "DE": (1077.3, 1111.5), "G": (1114.6, 1132.4), "RAD": (1135.8, 1192.8), "(": (1249.9, 1258.5),
            ")": (1278.5, 1286.5), "M": (1302.0, 1325.6), "E": (1334.2, 1349.4)},
        bars={"CAL": 584, "RUN": 646, "PRO": 708}, bar=(23.2, 354.2, 11.4),
        captions={"CAL": (560.1, 604.9), "RUN": (622.7, 669.9), "PRO": (685.0, 733.4),
                  "STAT": (1156.8, 1212.6), "PRINT": (1229.1, 1300.8)}, caption_ink=(390.0, 407.9),
        basic=(747.5, 830.5, 384.6, 414.0), basic_ink=(753.0, 827.3), edge=382.0, tick=(4.2, 4.6),
        bracket=(384.6, 2.0)),
}
G = GLASSES["1403"]  # selected in build()
SEG_BOX = {}
POWER_SWITCH = dict(x=113, y=246, w=88, h=96)   # the slide switch's frame; all of the switch lies in it
POWER_POSITIONS = ("on", "off")                  # the slider at the track's top end (the faceplate's) or bottom end


def display(text, cursor, segments):
    layer("display")
    # metallic rim + bezel
    emit('<rect x="254" y="43" width="1312" height="458" rx="12" fill="url(#bezelRim)"/>')
    emit('<rect x="261" y="49" width="1298" height="446" rx="8" fill="url(#bezelGrad)"/>')
    emit(f'<rect x="275" y="138" width="1281" height="3.2" fill="{M["logo_rule"]}"/>')
    # logo + model
    rich(525, 104, M["name"], 50, color="#f1f1ef", family=FONT_LOGO, weight=700, fit=330)
    if M["subtitle"]:
        rich(735, 106, M["subtitle"], 36, color="#f1f1ef", weight=400, anchor="start")
    if M["badge"]:
        badge(BADGES[M["badge"]])
    rich(1469, 468, "MEMORY SAFE GUARD / AUTO POWER OFF", 21, color="#f4f4f2", weight=600, anchor="end", fit=455)

    # window
    emit('<rect x="355" y="150" width="1112" height="298" rx="9" fill="#0d0d0d"/>')
    emit('<rect x="396" y="183" width="1052" height="258" rx="3" fill="url(#glassGrad)"/>')
    lcd = G["lcd"]
    emit(f'<rect id="lcd-bg" x="{lcd["x"]}" y="{lcd["y"]}" width="{lcd["w"]}" height="{lcd["h"]}" fill="url(#lcdGrad)"/>')
    # printed annunciator captions on the glass
    if M["fin"]:
        for t, (xx, _, box) in FIN_GLASS.items():
            if box:
                emit(f'<rect x="{xx - box / 2}" y="390" width="{box}" height="27" fill="#141414"/>')
            rich(xx, 403, t, 24, color="#b7c0bf" if box else "#141414", weight=500)
        tick = 'stroke="#141414" stroke-width="2.4" fill="none"'
        emit(f'<path {tick} d="M665,390 V383 H719 V390 M692,383 V378 M1157,390 V383 H1220 V390 M1188,383 V378"/>')
        emit(f'<path {tick} d="M587,390 V378"/>')
    elif "captions" in G:
        glass_captions_measured()
    else:
        glass_captions()
    # glass reflection
    emit('<path d="M396,183 L1448,183 L1448,200 L396,212 Z" fill="#ffffff" fill-opacity="0.04"/>')
    dots(text, cursor, segments)


# Memory badges: one block in the badge's orange, the digits cut out of it, KB in orange in a cut-out box. Each
# badge has its own units (`unit` = the block's height); measured on photos of a PC-1403H and a PC-1402, the
# 10.2KB's KB the 32KB's letters scaled to its box.
KB_BOX = (15.484, 8.063)    # the units of KB_LETTERS: the 32KB's box
KB_LETTERS = [
    (0.73, 0.407, [(0, 0), (0, 7.078), (1.406, 7.078), (1.406, 4.594), (2.14, 4.594), (4.624, 7.078), (6.687, 7.078),
                   (3.488, 3.875), (3.488, 3.469), (6.687, 0), (4.921, 0), (2.202, 2.859), (1.406, 2.859),
                   (1.406, 0)]),                                                             # K
    (8.293, 0.487, [(0, 0), (0, 7), (6.109, 7), (7.031, 5.902), (7.031, 3.838), (5.92, 3.061), (6.359, 2.342),
                    (6.359, 0.906), (5.453, 0)]),                                            # B
    (9.728, 1.735, [(0, 0), (3.4, 0), (3.4, 1.11), (0, 1.11)]),                          # B's holes
    (9.683, 4.297, [(0, 0), (3.969, 0), (3.969, 1.797), (0, 1.797)]),
]
BADGES = {
    "32KB": dict(unit=10.582, width=36.463, ink=ORANGE_1403, kb=(19.877, 1.283, 15.484, 8.063), digits=[
        (1.096, 1.253, [(0, 0), (0, 1.718), (5.92, 1.718), (5.92, 3.224), (0, 3.224), (0, 4.919), (5.92, 4.919),
                        (5.92, 6.425), (0, 6.425), (0, 8.076), (6.354, 8.076), (8.087, 6.902), (8.087, 4.941),
                        (7.166, 4.258), (8.087, 3.622), (8.087, 1.26), (6.354, 0)]),       # 3
        (10.2, 1.253, [(0, 0), (0, 1.718), (5.922, 1.718), (5.922, 3.224), (1.719, 3.224), (0, 4.519),
                       (0, 8.076), (8.087, 8.076), (8.087, 6.423), (2.168, 6.423), (2.168, 4.915), (6.354, 4.915),
                       (8.087, 3.621), (8.087, 1.26), (6.354, 0)])]),                        # 2
    "10.2KB": dict(unit=1, width=3.76, ink=ORANGE_1402, kb=(2.192, 0.153, 1.446, 0.729), digits=[
        (0, 0, [(0.29, 0.105), (0.432, 0.105), (0.432, 0.908), (0.262, 0.908), (0.262, 0.275), (0.18, 0.275),
                (0.18, 0.195)]),                                                             # 1, its flag
        (0, 0, [(0.631, 0.105), (1.164, 0.105), (1.284, 0.225), (1.284, 0.793), (1.164, 0.913), (0.631, 0.913),
                (0.511, 0.793), (0.511, 0.225)]),                                            # 0
        (0, 0, [(0.68, 0.275), (1.11, 0.275), (1.11, 0.734), (0.68, 0.734)]),                # 0's hole
        (0, 0, [(1.371, 0.777), (1.493, 0.777), (1.493, 0.908), (1.371, 0.908)]),            # .
        (0, 0, [(1.598, 0.406), (2.01, 0.406), (2.066, 0.46), (2.066, 0.62), (1.97, 0.716), (1.686, 0.716),
                (1.686, 0.803), (2.066, 0.803), (2.066, 0.913), (1.576, 0.913), (1.576, 0.607), (1.966, 0.607),
                (1.966, 0.515), (1.598, 0.515)])]),                                          # 2
}


def badge(b):
    k = 37.4 / b["unit"]                   # as tall as the bezel text line
    x0, y0 = 1471 - k * b["width"], 86.8   # ending at the bezel's right text edge
    bx, by, bw, bh = b["kb"]
    sx, sy = bw / KB_BOX[0], bh / KB_BOX[1]
    shapes = [(0, 0, [(0, 0), (b["width"], 0), (b["width"], b["unit"]), (0, b["unit"])])] + b["digits"]
    shapes += [(0, 0, [(bx, by), (bx + bw, by), (bx + bw, by + bh), (bx, by + bh)])]
    shapes += [(bx + sx * ox, by + sy * oy, [(sx * x, sy * y) for x, y in pts]) for ox, oy, pts in KB_LETTERS]
    d = " ".join("M" + " L".join(f"{x0 + k * (ox + x):.2f},{y0 + k * (oy + y):.2f}" for x, y in pts) + " Z"
                 for ox, oy, pts in shapes)
    emit(f'<path id="badge-{M["badge"].replace(".", "")}" fill="{b["ink"]}" fill-rule="evenodd" d="{d}"/>')


def glass_captions():
    rich(582, 403, "CAL", 24, color="#141414", weight=500)
    rich(646, 403, "RUN", 24, color="#141414", weight=500)
    rich(711, 403, "PRO", 24, color="#141414", weight=500)
    emit('<rect x="750" y="390" width="80" height="27" fill="#141414"/>')
    rich(790, 403, "BASIC", 24, color="#b7c0bf", weight=500)
    for t, (xx, _) in M["glass"].items():
        rich(xx, 403, t, 24, color="#141414", weight=500)
    tick = 'stroke="#141414" stroke-width="2.4" fill="none"'
    # RUN and PRO each tick their segment; one bar joins them and runs on to the BASIC box: RUN or PRO, of BASIC
    emit(f'<path {tick} d="M646,378 V390 H750 M711,378 V390"/>')
    emit(f'<path {tick} d="M583,390 V378{"".join(f" M{bx},390 V378" for _, bx in M["glass"].values())}"/>')


def ink_text(x0, x1, y0, y1, text, fill, weight=700):
    """Text whose ink box is stretched to x0..x1, y0..y1 (as measured on the photos)."""
    file = svgkit.face("PCHeros", weight)[1]
    boxes = [(x + b[0], b[1], x + b[2], b[3]) for x, b in svgkit.glyph_runs(text, file, 100) if b]
    ia, ib = min(b[0] for b in boxes), max(b[2] for b in boxes)
    ymin, ymax = min(b[1] for b in boxes), max(b[3] for b in boxes)
    sx, sy = (x1 - x0) / (ib - ia), (y1 - y0) / (ymax - ymin)
    emit(f'<text transform="matrix({sx:.5f} 0 0 {sy:.5f} {x0 - ia * sx:.2f} {y0 + ymax * sy:.2f})" '
         f'font-family="{FONT_SANS}" font-size="100" font-weight="{weight}" fill="{fill}">{escape(text)}</text>')


def glass_captions_measured():
    ink = "#141414"
    c0, c1 = G["caption_ink"]
    for t, (x0, x1) in G["captions"].items():
        ink_text(x0, x1, c0, c1, t, ink, 400)
    bx0, bx1, by0, by1 = G["basic"]
    emit(f'<rect x="{bx0}" y="{by0}" width="{bx1 - bx0:.1f}" height="{by1 - by0:.1f}" fill="{ink}"/>')
    ink_text(*G["basic_ink"], c0, c1, "BASIC", "#b7c0bf", 400)
    tw, th = G["tick"]
    bars = {**G["bars"], **{n: bx for n, (_, bx) in M["glass"].items()}}
    for bx in bars.values():
        emit(f'<rect x="{bx - tw / 2:.2f}" y="{G["edge"]}" width="{tw}" height="{th}" fill="{ink}"/>')
    ly, lh = G["bracket"]   # RUN's tick on to the BASIC box: RUN or PRO, of BASIC
    x0 = G["bars"]["RUN"] - tw / 2
    emit(f'<rect x="{x0:.2f}" y="{ly}" width="{bx0 - x0 + 2:.2f}" height="{lh}" fill="{ink}"/>')


def dots(text, cursor, segments):

    # dots
    emit('<g id="lcd-dots">')
    on, ghost = [], []
    (px, py), (dw, dh), (tx, ty) = G["dot_pitch"], G["dot"], G["text"]
    for c in range(G["chars"]):
        ch = text[c] if c < len(text) else " "
        glyph = FONT.get(ch, FONT["?"])
        if c == cursor:
            glyph = glyph[:6] + ["11111"]
        for ry, row in enumerate(glyph):
            for rx, bit in enumerate(row):
                x = tx + (c * G["stride"] + rx) * px
                y = ty + ry * py
                (on if bit == "1" else ghost).append((x, y))
    def rects(pts, dx=0, dy=0):
        return "".join(f"M{x + dx:.2f},{y + dy:.2f}h{dw}v{dh}h-{dw}z" for x, y in pts)
    ghost_ink, ghost_opacity = G["ghost"]
    emit(f'<path id="lcd-ghost" d="{rects(ghost)}" fill="{ghost_ink}" fill-opacity="{ghost_opacity:.3f}"/>')
    if G["dot_shadow"]:
        emit(f'<path id="lcd-dot-shadow" d="{rects(on, 2.2, 2.6)}" fill="#3d4520" fill-opacity="0.35" filter="url(#lcdshadow)"/>')
    emit(f'<path id="lcd-on" d="{rects(on)}" fill="{G["ink"]}" fill-opacity="{LCD_DOT_OPACITY}"/>')
    emit("</g>")

    # status segments (GLASSES)
    emit('<g id="lcd-segments">')
    ink = G["ink"]
    ghost_ink, ghost_opacity = G["ghost"]
    top_y = G["top_y"]
    for name, (x0, x1) in G["top"].items():
        if name == "SML" and not M["sml"]:
            continue
        op = LCD_SEGMENT_OPACITY if name in segments else 0.0
        cx, w = (x0 + x1) / 2, x1 - x0
        txt = SEG_CAPTIONS.get(name, name)
        if "top_ink" in G:
            y0, y1 = G["top_ink"]
            SEG_BOX[name] = dict(x=x0, y=y0, w=w, h=y1 - y0, caption=txt)
            lit = name in segments
            fill = ink if lit else ghost_ink
            emit(f'<g id="seg-{name}" class="segment" opacity="{op if lit else ghost_opacity}">')
            if name in LCD_INVERTED:
                emit(f'<rect x="{x0}" y="{y0}" width="{w:.1f}" height="{y1 - y0:.1f}" fill="{fill}"/>')
                if lit:
                    ix, iy = G["inverted_inset"]
                    ink_text(x0 + ix, x1 - ix, y0 + iy, y1 - iy, txt, LCD_INVERTED_TEXT)
            else:
                ink_text(x0, x1, y0, y1, txt, fill)
            emit("</g>")
            continue
        SEG_BOX[name] = dict(x=x0, y=top_y - 10, w=w, h=20, caption=txt)
        emit(f'<g id="seg-{name}" class="segment" opacity="{op}">')
        if name in LCD_INVERTED:
            emit(f'<rect x="{x0 - 2:.1f}" y="{top_y - 11:.1f}" width="{w + 4:.1f}" height="22" fill="{ink}"/>')
            fill = LCD_INVERTED_TEXT
        else:
            fill = ink
        fam = "'Hiragino Sans', sans-serif" if name in ("KANA", "SMALL") else FONT_COND
        emit(f'<text x="{cx:.1f}" y="{top_y + 8.5:.1f}" font-family="{fam}" font-size="{SEG_FONT_SIZE}" font-weight="{SEG_FONT_WEIGHT}" '
             f'fill="{fill}" text-anchor="middle" textLength="{w:.1f}" lengthAdjust="spacingAndGlyphs">{escape(txt)}</text>')
        emit("</g>")
    bars = ({n: bx for n, (_, bx, _) in FIN_GLASS.items() if bx} if M["fin"]
            else {**G["bars"], **{n: bx for n, (_, bx) in M["glass"].items()}})
    for name, bx in bars.items():
        op = LCD_SEGMENT_OPACITY if name in segments else 0.0
        bw, by, bh = G.get("bar", (20, 355, 7))
        if "top_ink" in G and name not in segments:
            SEG_BOX[name] = dict(x=bx - bw / 2, y=by, w=bw, h=bh, caption="")
            emit(f'<rect id="seg-{name}" class="segment" x="{bx - bw / 2:.2f}" y="{by}" width="{bw}" height="{bh}" '
                 f'fill="{ghost_ink}" opacity="{ghost_opacity}"/>')
            continue
        SEG_BOX[name] = dict(x=bx - bw / 2, y=by, w=bw, h=bh, caption="")
        emit(f'<rect id="seg-{name}" class="segment" x="{bx - bw / 2:.2f}" y="{by}" width="{bw}" height="{bh}" fill="{ink}" opacity="{op}"/>')
    emit("</g>")
    end()


def power_switch(position):
    layer("power-switch")
    p = POWER_SWITCH
    emit(f'<rect x="{p["x"]}" y="{p["y"]}" width="{p["w"]}" height="{p["h"]}" rx="6" fill="#0c0c0c"/>')
    emit('<rect x="122" y="254" width="70" height="80" rx="4" fill="#1b1b1b"/>')
    # The slider 2 units inside the track's top end (ON) or its bottom end (OFF).
    sy = 256 if position == "on" else 296
    emit(f'<rect x="124" y="{sy}" width="66" height="36" rx="3" fill="url(#switchGrad)"/>')
    emit(f'<rect x="124" y="{sy}" width="66" height="3" fill="#ffffff" fill-opacity="0.15"/>')
    end()


def main():
    global M
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", choices=MODELS, default="1403h")
    ap.add_argument("--text", default="", help='LCD text, e.g. \'10PRINT"Hello, World!"\' (default: LCD off)')
    ap.add_argument("--cursor", type=int, default=-1, help="cursor column (default: none)")
    ap.add_argument("--segments", default="", help="lit status segments, e.g. SML,DEG,PRO; 'model' for the model's own")
    ap.add_argument("--power", choices=POWER_POSITIONS, default="on", help="the POWER switch's position (default: on)")
    ap.add_argument("--keep-svg", action="store_true", help="keep the SVG next to the PNG")
    ap.add_argument("--no-png", action="store_true", help="write the SVG and layout only")
    ap.add_argument("-o", "--out", required=True, help="SVG path (PNG and layout JSON next to it)")
    a = ap.parse_args()
    segments = MODELS[a.model]["segments"] if a.segments == "model" else a.segments
    svg, layout = build(a.model, a.text, a.cursor, set(segments.split(",")) - {""}, a.power)
    svgkit.finish(a.out, svg, layout, a.keep_svg, a.no_png)


def build(model, text="", cursor=-1, segments=frozenset(), power="on"):
    """The SVG of a model and its layout: key wells, LCD, segment boxes, power switch, palette;
    `power` the switch's position."""
    global M, G
    M = MODELS[model]
    G = GLASSES[M["lcd_glass"]]
    if not M["lowercase"]:
        text = text.upper()
    svgkit.out.clear()
    SEG_BOX.clear()
    emit(svgkit.svg_open(W, H))
    defs()
    body_and_prints()
    printed_text()
    display(text, cursor, segments)
    power_switch(power)
    keys()
    emit("</svg>")
    svg = "\n".join(svgkit.out)
    lcd = dict(G["lcd"], text_x0=G["text"][0], text_y0=G["text"][1], dot_pitch_x=G["dot_pitch"][0],
               dot_pitch_y=G["dot_pitch"][1], dot_w=G["dot"][0], dot_h=G["dot"][1], chars=G["chars"],
               cell_columns=CELL_COLUMNS, cell_rows=CELL_ROWS, cell_stride=G["stride"])
    palette = dict(ink=G["ink"], dot_opacity=LCD_DOT_OPACITY, segment_opacity=LCD_SEGMENT_OPACITY,
                   ghost=G["ghost"][0], ghost_opacity=G["ghost"][1], inverted_text=LCD_INVERTED_TEXT,
                   inverted=list(LCD_INVERTED), background=[[o, c] for o, c in zip(LCD_GRAD_OFFSETS, M["lcd"])])
    # How a GUI draws a segment's caption: stretched across its box's width (the PC-1403's glass) or its
    # ink filling the box (the PC-1401's: the boxes are the measured ink), an inverted one's letter inset.
    if "top_ink" in G:
        segment_font = dict(size=SEG_BOX_FONT_SIZE, weight=SEG_FONT_WEIGHT, fit="box", inset=list(G["inverted_inset"]))
    else:
        segment_font = dict(size=SEG_FONT_SIZE, weight=SEG_FONT_WEIGHT, fit="width", inset=[0, 0])
    return svg, {"size": [W, H], "keys": svgkit.keymap(svg), "lcd": lcd, "segments": dict(SEG_BOX),
                 "segment_font": segment_font,
                 "power_switch": dict(POWER_SWITCH, position=power), "palette": palette}


if __name__ == "__main__":
    main()
