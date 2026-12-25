"""What the generators of the Sharp pocket computers' faceplates share on top of svgkit.py: the plate, the key caps
in the styles of the bodies, labels placed by their ink, the liquid crystal glass with its dots and indicators, the
slide switches, and the command line with its outputs.

A generator is data and a few drawing functions: it draws in canvas units (W x H, the canvas about 2592 wide), its
geometry measured on a flat scan of the machine and scaled by one factor. It gives `run()` its models and a
`draw(model, state)` that emits the layers between <svg> and </svg> and returns a `Plate`:

    def draw(model, state):
        kit.defs(...)
        ...
        return kit.Plate(size=(W, H), glass=glass, switches=[...])

    if __name__ == "__main__":
        kit.run(__doc__, MODELS, draw)

State is what the picture shows besides the machine: `text` (the lines), `cursor` (row, column) or None, `segments`
(the lit indicators' names), `switch` (switch name -> position).
"""
import argparse
from dataclasses import dataclass, field
from pathlib import Path

import svgkit
from lcdfont import FONT
from svgkit import FONT_COND, FONT_GEO, FONT_JP, FONT_SANS, emit, end, face, glyph_runs, icon, ink_text, layer

SEGMENTS_ART_SCALE = 3
INK = "#171c2c"             # a lit dot or indicator


@dataclass
class State:
    text: list = field(default_factory=list)
    cursor: tuple = None
    segments: frozenset = frozenset()
    switch: dict = field(default_factory=dict)


@dataclass
class Mark:
    """One indicator of a glass: its box (x0, y0, x1, y1) in canvas units and how it is drawn:
    word (bold letters filling the box), bar, inverted (light letters in a dark box), kana (a Japanese word),
    small (the sign 小), lparen, rparen, path (`d` in the box's own units 0..100 x 0..100, filled)."""
    box: tuple
    kind: str = "word"
    text: str = None        # default: the indicator's name
    weight: int = 700
    d: str = ""


@dataclass
class Glass:
    """The liquid crystal glass. Either `chars` x `lines` cells of `cell` dots, `cell_pitch` apart, or, with
    `matrix` (columns, rows), one full dot matrix whose text cells are `cell_pitch` dots wide and high from the
    dot `text_origin`."""
    box: tuple              # x0, y0, x1, y1
    origin: tuple           # the top left dot's corner
    pitch: tuple            # from dot to dot, x and y
    dot: tuple              # a dot's width and height
    chars: int
    lines: int = 1
    cell: tuple = (5, 7)
    cell_pitch: tuple = (0, 0)   # canvas units (cells) or dots (matrix)
    matrix: tuple = None
    text_origin: tuple = (0, 0)
    marks: dict = field(default_factory=dict)
    colours: tuple = ("#bfc79c", "#b3bc90", "#a6af85")   # left, middle, right
    ink: str = INK
    dot_opacity: float = 0.93
    mark_opacity: float = 0.92
    radius: float = 6
    cursor_row: int = 6     # the underline cursor's dot row in the cell


@dataclass
class Switch:
    """A slide switch: `frame` (x, y, w, h) in whole pixels holds all that differs between its positions."""
    name: str
    frame: tuple
    positions: tuple        # as they lie in the slot, downwards or to the right
    rest: str = ""          # the faceplate's position (default: the first)

    def at(self, state):
        """The position the state gives the slider."""
        return state.switch.get(self.name, self.rest or self.positions[0])


@dataclass
class Plate:
    size: tuple
    glass: Glass
    switches: list = field(default_factory=list)


# ---------------------------------------------------------------- basics
def defs(glass, bezel=("#45352c", "#35281f", "#241a14"), extra="", japanese=""):
    """The fonts, the filters and gradients of the kit: #brushed, #soft, #soft2, #aluLight, #capShade, #bezelGrad (top
    to bottom), #lcdGrad, #lcdShadow, #switchGrad. `extra`: the generator's own; `japanese`: characters that are not
    among svgkit.JAPANESE."""
    emit("<defs>")
    emit(f"<style>{svgkit.font_faces(extra=japanese)}</style>")
    c = glass.colours
    emit(f"""
{svgkit.PLATE_FILTERS}{svgkit.ALU_LIGHT}{svgkit.CAP_SHADE}{gradient("bezelGrad", bezel)}
{gradient("lcdGrad", c, (0, 0, 1, 0.3))}
<linearGradient id="lcdShadow" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#000" stop-opacity="0.45"/><stop offset="1" stop-color="#000" stop-opacity="0"/>
</linearGradient>
{gradient("switchGrad", ("#3a3a3a", "#151515"))}
{extra}""")
    emit("</defs>")


def gradient(ident, colours, axis=(0, 0, 0, 1)):
    """A linear gradient, its colours evenly apart; `axis` x1, y1, x2, y2 in the shape's box (default: downwards)."""
    x1, y1, x2, y2 = axis
    return f'<linearGradient id="{ident}" x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}">{stops(colours)}</linearGradient>'


def stops(colours):
    """A gradient's stops, evenly apart."""
    n = max(1, len(colours) - 1)
    return "".join(f'<stop offset="{i / n:.3g}" stop-color="{c}"/>' for i, c in enumerate(colours))


class Scan:
    """The kit's drawing in the pixels of a generator's scan, `k` canvas units each; `digits`: the places u() rounds to."""

    def __init__(self, k, digits=None):
        self.k, self.digits = k, digits

    def u(self, *v):
        """Scan pixels to canvas units."""
        return tuple(x * self.k if self.digits is None else round(x * self.k, self.digits) for x in v)

    def box(self, x, y, w, h):
        return self.u(x, y, x + w, y + h)

    def line(self, points, colour, width, **kw):
        path("M" + " L".join(f"{x * self.k:.2f},{y * self.k:.2f}" for x, y in points), colour, width, **kw)

    def text(self, x, y, s, cap, colour, width=None, **kw):
        """label() in scan pixels."""
        label(x * self.k, y * self.k, s, cap * self.k, colour, width=width and width * self.k, **kw)

    def legend(self, s, cap, width=None, **kw):
        """text_legend() in scan pixels, bold."""
        return text_legend(s, cap * self.k, width=width and width * self.k, **{"weight": 700, **kw})


def rect(box, **attrs):
    """A rectangle x0, y0, x1, y1; attributes with _ for -."""
    x0, y0, x1, y1 = box
    a = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in attrs.items())
    emit(f'<rect x="{x0:.2f}" y="{y0:.2f}" width="{x1 - x0:.2f}" height="{y1 - y0:.2f}" {a}/>')


def path(d, stroke=None, width=3, fill="none", at=None, scale=None, **attrs):
    """A path; `at` moves its origin, `scale` scales it."""
    t = (f"translate({at[0]:.2f} {at[1]:.2f})" if at else "") + (f" scale({scale})" if scale else "")
    a = "".join(f' {k.replace("_", "-")}="{v}"' for k, v in attrs.items())
    s = f' stroke="{stroke}" stroke-width="{width}"' if stroke else ""
    emit(f'<path{f""" transform="{t.strip()}" """ if t else " "}d="{d}" fill="{fill}"{s}{a}/>')


def plate(box, colour, radius=26, areas=(), brushed=True, edge="#8d9298", light="#eef1f4", case="#141414", foot=18):
    """The machine's top: the dark lower case showing `foot` units under it, the plate with its tinted `areas`
    ((x0, y0, x1, y1), colour), brushed metal or plain plastic, its shading and its edge."""
    x0, y0, x1, y1 = box
    layer("case")
    if foot:
        rect((x0 + 4, y1 - 40, x1 - 4, y1 + foot), rx=radius * 0.55, fill=case)
    end()
    emit(f'<g id="plate-body"{" filter=" + chr(34) + "url(#brushed)" + chr(34) if brushed else ""}>')
    layer("body")
    rect(box, id="plate", rx=radius, fill=colour)
    end()
    layer("print-areas")
    for area, tint in areas:
        rect(area, fill=tint)
    end()
    emit("</g>")
    layer("lighting")
    rect(box, rx=radius, fill="url(#aluLight)")
    rect(box, rx=radius, fill="none", stroke=light, stroke_opacity="0.7", stroke_width="2")
    rect(box, rx=radius, fill="none", stroke=edge, stroke_width="1.5")
    end()


# ---------------------------------------------------------------- labels
FAMILIES = {"sans": ("PCHeros", FONT_SANS), "cond": ("PCHerosCn", FONT_COND), "geo": ("PCAdventor", FONT_GEO),
            "math": ("PCTermes", svgkit.FONT_MATH), "jp": ("PCGothicJP", FONT_JP)}
WEIGHTS = {"geo": 700, "jp": 400}


def ink_width(text, cap, family="sans", weight=400, stretch=1.0):
    """The width of a text's ink with capitals `cap` high."""
    boxes, k = _ink(text, cap, family, weight)
    return (max(b[2] for b in boxes) - min(b[0] for b in boxes)) * k * stretch


def _ink(text, cap, family, weight):
    file = face(FAMILIES[family][0], WEIGHTS.get(family, weight))[1]
    ref = [b for _, b in glyph_runs("漢" if family == "jp" else "H", file, 100) if b][0]
    boxes = [(x + b[0], b[1], x + b[2], b[3]) for x, b in glyph_runs(text, file, 100) if b]
    return boxes, cap / (ref[3] - ref[1] if family != "jp" else 88)


def cap_geom(x, y, w, h):
    """The cap in the well of the PC-1360's and the PC-1475's body: x, y, width, height."""
    ml, mr = (6, 13) if h > 90 else (4.5, 12)
    return x + ml, y + h * 0.06, w - ml - mr, h * 0.83


def dakuten_label(x, y, colour):
    """The voicing marks, the comma and the ring of a Japanese model's second kana key."""
    for dx in (-31, -20):
        emit(f'<path transform="translate({x + dx:.1f},{y - 15:.1f})" d="M0,0 q7,1 11,11 q-1,4 -5,1 q-6,-6 -6,-12 z" fill="{colour}"/>')
    emit(f'<circle cx="{x + 24:.1f}" cy="{y - 9:.1f}" r="6" fill="none" stroke="{colour}" stroke-width="4"/>')
    emit(f'<path transform="translate({x:.1f},{y + 7:.1f})" d="M-5,0 a5,5 0 0 1 10,0 q0,8 -8,13 l-1,-2 q4,-3 4,-6 q-5,0 -5,-5 z" '
         f'fill="{colour}"/>')


def label(x, y, text, cap, colour, family="sans", weight=400, width=None, stretch=1.0, stroke=0.0, anchor="middle",
          italic=0.0):
    """A one-line label by its ink: the middle of a capital's height at `y`, the capitals `cap` high; its ink's middle
    (anchor start: left, end: right) at `x`. `width` fits the ink to a width, else `stretch` widens the letters;
    `stroke` thickens them; `italic` slants (0.2 is an ordinary slant)."""
    weight = WEIGHTS.get(family, weight)
    boxes, sy = _ink(text, cap, family, weight)
    a, b = min(q[0] for q in boxes), max(q[2] for q in boxes)
    sx = width / (b - a) if width else sy * stretch
    left = x - {"start": 0, "middle": 0.5, "end": 1}[anchor] * (b - a) * sx - a * sx
    base = y + cap / 2 - (0.08 * cap if family == "jp" else 0)
    s = f' stroke="{colour}" stroke-width="{stroke / min(sx, sy):.2f}" stroke-linejoin="round"' if stroke else ""
    st = ' font-style="italic"' if family == "math" else ""
    emit(f'<text transform="matrix({sx:.5f} 0 {-italic * sy:.5f} {sy:.5f} {left - italic * cap / 2:.2f} {base:.2f})" '
         f'font-family="{FAMILIES[family][1]}" font-size="100" font-weight="{weight}"{st} fill="{colour}"{s} '
         f'style="font-kerning:none">{svgkit.escape(text)}</text>')


def words(x, y, parts, cap, colour, gap=0.12, anchor="middle", **kw):
    """Labels in a row, set as one: `parts` of (text, options of label(), and `cap` a factor, `up` a lift, both of
    the cap height), e.g. [("y", dict(family="math")), ("x", dict(family="math", cap=0.7, up=0.45))]."""
    laid, w = [], 0.0
    for text, o in parts:
        o = {**kw, **o}
        c, up, sp = cap * o.pop("cap", 1), cap * o.pop("up", 0), o.pop("gap", gap)
        iw = o.get("width") or ink_width(text, c, o.get("family", "sans"), o.get("weight", 400), o.get("stretch", 1.0))
        laid.append((w, iw, text, c, up, o))
        w += iw + sp * cap
    w -= laid[-1][5].get("gap", gap) * cap
    left = x - {"start": 0, "middle": 0.5, "end": 1}[anchor] * w
    for dx, iw, text, c, up, o in laid:
        col = o.pop("colour", colour)
        label(left + dx + iw / 2, y + (cap - c) / 2 - up, text, c, col, **o)


# ---------------------------------------------------------------- keys
# Signs drawn as strokes, 100 units high, around the origin: (path, stroke width), dots (x, y, radius).
SIGNS = {
    "plus": ([("M-48,0 H48 M0,-48 V48", 16)], []), "minus": ([("M-48,0 H48", 16)], []),
    "eq": ([("M-48,-20 H48 M-48,20 H48", 15)], []), "times": ([("M-40,-40 L40,40 M40,-40 L-40,40", 16)], []),
    "slash": ([("M-30,50 L30,-50", 13)], []), "div": ([("M-48,0 H48", 15)], [(0, -34, 12), (0, 34, 12)]),
    "ast": ([("M0,-50 V50 M-45,-26 L45,26 M-45,26 L45,-26", 13)], []), "dot": ([], [(0, 0, 14)]),
    "caret": ([("M-32,22 L0,-26 L32,22", 12)], []), "lt": ([("M36,-36 L-36,0 L36,36", 12)], []),
    "gt": ([("M-36,-36 L36,0 L-36,36", 12)], []), "sqrt": ([("M-56,6 L-42,-2 L-22,44 L4,-44 H60", 11)], []),
}


def sign(name, x, y, size, colour):
    """A sign of SIGNS around (x, y), `size` units high."""
    k = size / 100
    strokes, spots = SIGNS[name]
    for d, w in strokes:
        path(d, colour, w, at=(x, y), scale=round(k, 4), stroke_linejoin="miter")
    for dx, dy, r in spots:
        emit(f'<circle cx="{x + dx * k:.2f}" cy="{y + dy * k:.2f}" r="{r * k:.2f}" fill="{colour}"/>')


def key(ident, box, scheme, legend=None, style="cap", radius=None):
    """A key: a group with its rectangle x, y, w, h (the well, or the cap where it has none) as data. `scheme` (face,
    face's light edge, skirt, legend colour); `legend(x, y, colour)` draws around the cap's middle, or is None.
    Styles: `cap` a hard cap standing in a dark well (the silver bodies), `chiclet` a rounded cap on the plate, its
    shadow around it (PC-E500, PC-G800), `disc` a flat round or pill key printed on a foil (PC-1246S, PC-1248),
    `tile` a flat rectangle on a foil, `board` a typewriter's sloped cap (PC-2500)."""
    x, y, w, h = (round(v, 1) for v in box)
    top, light, skirt, ink = scheme
    emit(f'<g id="key-{ident}" class="key" data-x="{x}" data-y="{y}" data-w="{w}" data-h="{h}">')
    r = lambda bx, by, bw, bh, rad, more: emit(   # noqa: E731
        f'<rect x="{bx:.1f}" y="{by:.1f}" width="{bw:.1f}" height="{bh:.1f}" rx="{rad:.1f}" {more}/>')
    if style == "cap":
        rad = radius or 11
        ml, mr = 0.045 * h + 1.5, 0.12 * h + 1.5
        cx, cy, cw, ch = x + ml, y + h * 0.06, w - ml - mr, h * 0.83
        fh = ch * 0.90
        r(x + 4, y + 6, w, h, rad + 1, 'fill="#000" fill-opacity="0.35" filter="url(#soft)"')
        r(x, y, w, h, rad, 'fill="#14110f"')
        r(x + 0.8, y + 0.8, w - 1.6, h - 1.6, rad, 'fill="none" stroke="#fff" stroke-opacity="0.14" stroke-width="1.4"')
        r(cx + 2, cy + 3, cw + 4, ch + 6, 6, 'fill="#000" fill-opacity="0.6" filter="url(#soft2)"')
        r(cx, cy, cw, ch, 5, f'fill="{skirt}"')
        r(cx, cy, cw, fh, 5, f'fill="{top}"')
        r(cx + 1, cy + 0.8, cw - 2, ch * 0.08, 3, f'fill="{light}"')
        r(cx, cy, cw, fh, 5, 'fill="url(#capShade)"')
        mx, my = cx + cw / 2, cy + fh / 2
    elif style == "chiclet":
        rad = radius or 0.2 * h
        r(x - 2, y - 1, w + 5, h + 7, rad + 2, 'fill="#000" fill-opacity="0.55" filter="url(#soft2)"')
        r(x, y, w, h, rad, f'fill="{skirt}"')
        r(x + 1.5, y + 1, w - 3, h * 0.9, rad, f'fill="{light}"')
        r(x + 3, y + 4, w - 6, h * 0.9 - 6, rad * 0.8, f'fill="{top}"')
        mx, my = x + w / 2, y + h * 0.47
    elif style in ("disc", "tile"):
        rad = radius if radius is not None else (min(w, h) / 2 if style == "disc" else 4)
        r(x, y, w, h, rad, f'fill="{top}" stroke="{light}" stroke-width="2"')
        r(x + 3, y + 3, w - 6, h - 6, max(0, rad - 3), f'fill="none" stroke="{skirt}" stroke-width="2.5" stroke-opacity="0.8"')
        mx, my = x + w / 2, y + h / 2
    elif style == "board":
        rad = radius or 7
        r(x + 3, y + 6, w, h, rad, 'fill="#000" fill-opacity="0.35" filter="url(#soft)"')
        r(x, y, w, h, rad, f'fill="{skirt}"')
        r(x + 0.09 * h, y + 0.04 * h, w - 0.18 * h, h * 0.8, rad, f'fill="{light}"')
        r(x + 0.12 * h, y + 0.07 * h, w - 0.24 * h, h * 0.74, rad * 0.8, f'fill="{top}"')
        mx, my = x + w / 2, y + 0.44 * h
    else:
        raise ValueError(style)
    if legend:
        legend(mx, my, ink)
    emit("</g>")


def text_legend(text, cap, **kw):
    """The legend `text` for key(): label()'s options."""
    return lambda x, y, ink: label(x, y, text, cap, ink, **kw)


def words_legend(parts, cap, **kw):
    return lambda x, y, ink: words(x, y, parts, cap, ink, **kw)


def sign_legend(name, size):
    return lambda x, y, ink: sign(name, x, y, size, ink)


def icon_legend(kind, size):
    """svgkit.icon: down, up, left, right, updown."""
    return lambda x, y, ink: icon(kind, x, y, size, ink)


# ---------------------------------------------------------------- the glass
def paren(x0, x1, y0, y1, t, fill, left):
    """A parenthesis as the glass shows it: a thin arc of an ellipse (stroke t) across 120 degrees,
    its ends cut square to the stroke, in the box x0..x1, y0..y1."""
    import math
    phi = math.radians(60)
    rx = (x1 - x0 - t) / (1 - math.cos(phi))
    ry = ((y1 - y0) - t) / 2 / math.sin(phi)
    ym = (y0 + y1) / 2
    pts = []
    for i in range(25):
        th = -phi + 2 * phi * i / 24
        dx = rx * (1 - math.cos(th))   # 0 at the bulge
        x = x0 + t / 2 + dx if left else x1 - t / 2 - dx
        pts.append(f"{x:.2f},{ym + ry * math.sin(th):.2f}")
    emit(f'<path d="M{" L".join(pts)}" fill="none" stroke="{fill}" stroke-width="{t}" stroke-linecap="butt"/>')


def small_strokes(x0, x1, y0, y1, fill):
    """小 as the glass shows it: a full-height stem between two short slants in the middle band, the
    strokes' corners as measured in its box (fractions of its width and height)."""
    X = lambda f: x0 + f * (x1 - x0)  # noqa: E731
    Y = lambda f: y0 + f * (y1 - y0)  # noqa: E731
    left = [(0.192, 0.233), (0.319, 0.233), (0.127, 0.672), (0, 0.672)]
    right = [(0.700, 0.255), (0.827, 0.255), (1, 0.644), (0.873, 0.644)]
    for poly in (left, right):
        emit(f'<path d="M{" L".join(f"{X(a):.2f},{Y(b):.2f}" for a, b in poly)} Z" fill="{fill}"/>')
    emit(f'<rect x="{X(0.407):.2f}" y="{y0}" width="{X(0.540) - X(0.407):.2f}" height="{y1 - y0:.1f}" fill="{fill}"/>')


def glass(g, state, shadow=14):
    """The glass's ground (#lcd-bg), the lit dots (#lcd-on) and the indicators (#lcd-segments)."""
    x0, y0, x1, y1 = g.box
    rect(g.box, id="lcd-bg", rx=g.radius, fill="url(#lcdGrad)")
    if shadow:
        rect((x0, y0, x1, y0 + shadow), rx=g.radius, fill="url(#lcdShadow)")
    on = []
    for r in range(g.lines):
        line = state.text[r] if r < len(state.text) else ""
        for c in range(g.chars):
            glyph = FONT.get(line[c] if c < len(line) else " ", FONT["?"])
            if state.cursor == (r, c):
                glyph = (glyph + ["00000"])[:g.cursor_row] + ["11111"]
            if g.matrix:
                cx = g.origin[0] + (g.text_origin[0] + c * g.cell_pitch[0]) * g.pitch[0]
                cy = g.origin[1] + (g.text_origin[1] + r * g.cell_pitch[1]) * g.pitch[1]
            else:
                cx, cy = g.origin[0] + c * g.cell_pitch[0], g.origin[1] + r * g.cell_pitch[1]
            on += [(cx + x * g.pitch[0], cy + y * g.pitch[1])
                   for y, row in enumerate(glyph) for x, bit in enumerate(row) if bit == "1"]
    w, h = g.dot
    d = "".join(f"M{x:.2f},{y:.2f}h{w:.2f}v{h:.2f}h-{w:.2f}z" for x, y in on)
    emit(f'<path id="lcd-on" d="{d}" fill="{g.ink}" fill-opacity="{g.dot_opacity}"/>')
    emit('<g id="lcd-segments">')
    for name, m in g.marks.items():
        emit(f'<g id="seg-{name}" class="segment" opacity="{g.mark_opacity if name in state.segments else 0}">')
        mark(m, m.text or name, g)
        emit("</g>")
    emit("</g>")


def mark(m, text, g):
    x0, y0, x1, y1 = m.box
    if m.kind == "bar":
        rect(m.box, fill=g.ink)
    elif m.kind == "word":
        ink_text(x0, x1, y0, y1, text, g.ink, m.weight)
    elif m.kind == "inverted":
        ix, iy = 0.14 * (y1 - y0), 0.16 * (y1 - y0)
        rect(m.box, fill=g.ink)
        ink_text(x0 + ix, x1 - ix, y0 + iy, y1 - iy, text, g.colours[1], m.weight)
    elif m.kind == "kana":
        ink_text(x0, x1, y0, y1, text, g.ink, 400, ("PCGothicJP", FONT_JP), 1.4)
    elif m.kind == "small":
        small_strokes(x0, x1, y0, y1, g.ink)
    elif m.kind in ("lparen", "rparen"):
        paren(x0, x1, y0, y1, 0.16 * (y1 - y0), g.ink, m.kind == "lparen")
    elif m.kind == "path":
        emit(f'<path transform="translate({x0:.2f} {y0:.2f}) scale({(x1 - x0) / 100:.5f} {(y1 - y0) / 100:.5f})" '
             f'd="{m.d}" fill="{g.ink}"/>')
    else:
        raise ValueError(m.kind)


# ---------------------------------------------------------------- the slide switch
def slide_switch(switch, position, vertical=True, slider=0.5, well="#0c0c0c", slot="#1b1b1b", fill="url(#switchGrad)",
                 radius=7):
    """A slide switch in its frame, its slider (`slider` of the slot's length) at `position`, the positions evenly
    along the slot in their order (downwards, or to the right)."""
    x, y, w, h = switch.frame
    f = switch.positions.index(position) / max(1, len(switch.positions) - 1)
    layer(f"switch-{switch.name}")
    rect((x, y, x + w, y + h), rx=radius, fill=well)
    e = 0.1 * min(w, h)
    sx0, sy0, sx1, sy1 = x + e, y + e, x + w - e, y + h - e
    rect((sx0, sy0, sx1, sy1), rx=radius / 2, fill=slot)
    if vertical:
        n = (sy1 - sy0) * slider
        a = sy0 + f * (sy1 - sy0 - n)
        b = (sx0 + 2, a, sx1 - 2, a + n)
    else:
        n = (sx1 - sx0) * slider
        a = sx0 + f * (sx1 - sx0 - n)
        b = (a, sy0 + 2, a + n, sy1 - 2)
    rect(b, rx=3, fill=fill)
    rect((b[0], b[1], b[2], b[1] + 3), fill="#ffffff", fill_opacity="0.15")
    end()


# ---------------------------------------------------------------- the picture, its layout and the command line
def build(model, draw, state):
    """The SVG and its layout."""
    svgkit.out.clear()
    p = draw(model, state)
    w, h = p.size
    svg = "\n".join([svgkit.svg_open(w, h), *svgkit.out, "</svg>"])
    g = p.glass
    x0, y0, x1, y1 = g.box
    lcd = dict(x=round(x0, 2), y=round(y0, 2), w=round(x1 - x0, 2), h=round(y1 - y0, 2),
               dots_x0=round(g.origin[0], 3), dots_y0=round(g.origin[1], 3), dot_pitch_x=round(g.pitch[0], 4),
               dot_pitch_y=round(g.pitch[1], 4), dot_w=round(g.dot[0], 3), dot_h=round(g.dot[1], 3),
               chars=g.chars, lines=g.lines, cell_columns=g.cell[0], cell_rows=g.cell[1],
               cell_x=g.cell_pitch[0], cell_y=g.cell_pitch[1])
    if g.matrix:
        lcd |= dict(columns=g.matrix[0], rows=g.matrix[1], text_x=g.text_origin[0], text_y=g.text_origin[1])
    segments = {n: dict(x=round(m.box[0], 2), y=round(m.box[1], 2), w=round(m.box[2] - m.box[0], 2),
                        h=round(m.box[3] - m.box[1], 2), caption="" if m.kind == "bar" else m.text or n)
                for n, m in g.marks.items()}
    switches = {s.name: dict(zip("xywh", s.frame), positions=list(s.positions),
                             position=s.at(state)) for s in p.switches}
    return svg, p, {"size": [w, h], "keys": svgkit.keymap(svg), "lcd": lcd, "segments": segments,
                    "segments_art": dict(scale=SEGMENTS_ART_SCALE), "switches": switches,
                    "palette": dict(ink=g.ink, dot_opacity=g.dot_opacity)}


def run(doc, models, draw):
    """The command line of a generator (its docstring says the same):
    --model NAME [--text 'line 1|line 2'] [--cursor ROW,COL] [--segments A,B | all] [--switch NAME=POSITION]...
    [--segments-art] [--real] [--list] [--keep-svg] [--no-png] -o out.svg"""
    import realname
    ap = argparse.ArgumentParser(description=doc.strip().splitlines()[0])
    names = list(models)
    ap.add_argument("--model", choices=names, default=names[0])
    ap.add_argument("--list", action="store_true", help="print the models and end")
    ap.add_argument("--text", default="", help="LCD text, its lines separated by | (default: LCD off)")
    ap.add_argument("--cursor", default="", help="ROW,COL of the cursor (default: none)")
    ap.add_argument("--segments", default="", help="lit indicators, or all")
    ap.add_argument("--switch", action="append", default=[], metavar="NAME=POSITION", help="a slide switch's position")
    ap.add_argument("--segments-art", action="store_true", help="the segments' art in place of the faceplate")
    realname.option(ap)
    ap.add_argument("--keep-svg", action="store_true")
    ap.add_argument("--no-png", action="store_true")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    if a.list:
        print("\n".join(names))
        return
    if not a.out:
        ap.error("-o is required")
    realname.choose(a)
    state = State(a.text.split("|") if a.text else [], tuple(int(v) for v in a.cursor.split(",")) if a.cursor else None,
                  frozenset(), dict(s.split("=", 1) for s in a.switch))
    _, p, _ = build(a.model, draw, State())
    lit = svgkit.lit_indicators(ap, "all" if a.segments_art else a.segments, p.glass.marks)
    for n, pos in state.switch.items():
        if not any(s.name == n and pos in s.positions for s in p.switches):
            ap.error(f"no such switch position: {n}={pos}")
    state.segments = frozenset(lit)
    svg, p, layout = build(a.model, draw, state)
    if a.segments_art:
        svg = svgkit.group_art("lcd-segments", layout["lcd"], SEGMENTS_ART_SCALE, ["PCHeros", "PCGothicJP"])
    svgkit.finish(Path(a.out), svg, layout, a.keep_svg, a.no_png)
