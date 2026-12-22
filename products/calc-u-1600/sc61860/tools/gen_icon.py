#!/usr/bin/env python3
"""Generates the Calc-U-1403 app icon: a simplified PC-1403 drawn on the grid
of the Calc-U-1600 icon (display with "1403" in 5x7 dots, the scientific keys,
the dark number block, the letter rows), in the faceplate's colours (the
PC-1403H's dark brown bezel).

    python3 tools/gen_icon.py [MASTER.svg]

writes the macOS Icon Composer layer
frontends/qt6/resources/macos/AppIcon.icon/Assets/pc1403.svg (without the
backdrop; the icon.json fill replaces it) and, with MASTER.svg, the full icon
there. tools/gen_qt_icons.sh runs it and writes the platform icons.
"""
import pathlib
import sys

BACKDROP = """  <g id="backdrop">
    <path fill="{bg}" d="M 870.03 0.00 Q 873.25 0.32 876.49 0.57 C 954.63 6.69 1017.19 68.55 1023.40 147.26 Q 1023.66 150.48 1024.00 153.68 L 1024.00 870.15 Q 1023.65 873.94 1023.33 877.74 C 1016.82 955.10 955.20 1016.65 877.98 1023.31 Q 874.11 1023.64 870.24 1024.00 L 153.84 1024.00 Q 150.56 1023.67 147.25 1023.41 C 104.45 1020.07 65.28 999.76 37.70 967.07 Q 5.35 928.73 0.72 877.74 Q 0.38 874.02 0.00 870.32 L 0.00 153.86 Q 2.82 97.96 37.55 57.03 Q 82.38 4.19 153.74 0.00 Z"/>
  </g>"""

# 5x7 cells, rows top to bottom, as on the LCD.
FONT = {
    '1': ['00100', '01100', '00100', '00100', '00100', '00100', '01110'],
    '4': ['00010', '00110', '01010', '10010', '11111', '00010', '00010'],
    '0': ['01110', '10001', '10011', '10101', '11001', '10001', '01110'],
    '3': ['11111', '00010', '00100', '00010', '00001', '10001', '01110'],
}


def rect(x, y, w, h, fill, rx=0):
    return f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="{rx}" fill="{fill}"/>'


def dots(text, cx, cy, pitch, ink):
    """The text in 5x7 cells, one character every 6 dot pitches, centred on (cx, cy)."""
    x0 = cx - (len(text) * 6 - 1) * pitch / 2
    y0 = cy - 3.5 * pitch
    d = pitch * 0.86
    return [rect(x0 + (i * 6 + c) * pitch, y0 + r * pitch, d, d, ink)
            for i, ch in enumerate(text) for r in range(7) for c in range(5) if FONT[ch][r][c] == '1']


def keys(x0, y, n, w, h, gap, fill, rx, special=None):
    special = special or {}
    return [rect(x0 + i * (w + gap), y, w, h, special.get(i, fill), rx) for i in range(n)]


def build(v):
    C = v['colors']
    BW, BH = 900, v['body_h']
    bx, by = (1024 - BW) / 2, (1024 - BH) / 2
    pad = 30
    top, bot = by + pad, by + BH - pad
    split = bx + v['left_w']
    kg = v['kgap']
    parts = [rect(bx, by, BW, BH, C['body'], 40)]

    # Display (top left): the bezel with the logo rule, the window, the LCD.
    dx0, dx1 = bx + pad, split
    dh = v['disp_h']
    parts.append(rect(dx0, top, dx1 - dx0, dh, C['bezel'], 16))
    rule_y = top + dh * 0.22
    parts.append(rect(dx0, rule_y, dx1 - dx0, 5, C['rule']))
    b = v['bezel_w']
    wx, wy = dx0 + b, rule_y + 16
    ww, wh = dx1 - dx0 - 2 * b, top + dh - b - wy
    parts.append(rect(wx, wy, ww, wh, C['window'], 8))
    li = v['lcd_inset']
    lx, ly, lw, lh = wx + li, wy + li, ww - 2 * li, wh - 2 * li
    parts.append(rect(lx, ly, lw, lh, C['lcd'], 4))
    pitch = min(lh / 10, lw / (len(v['lcd']) * 6 + 3))
    parts += dots(v['lcd'], lx + lw / 2, ly + lh / 2, pitch, C['ink'])

    # Right: the scientific keys (C-CE red), then the dark number block.
    rx0, rx1 = split + v['mid_gap'], bx + BW - pad
    sw = (rx1 - rx0 - 5 * kg) / 6
    y = top
    for r in range(v['sci_rows']):
        parts += keys(rx0, y, 6, sw, v['sci_h'], kg, C['grey'], 7, {5: C['red']} if r == 0 else None)
        y += v['sci_h'] + kg
    y += v['sci_gap'] - kg
    cols, rows = 5, 4
    nw = (rx1 - rx0 - (cols - 1) * kg) / cols
    nh = (bot - y - (rows - 1) * kg) / rows
    for r in range(rows):
        parts += keys(rx0, y + r * (nh + kg), cols, nw, nh, kg, C['brown'], 9)

    # Left: the function row (CAL and BASIC green, SHIFT yellow), set apart,
    # then the letter rows; the last one ends in ENTER.
    n = v['q_cols']
    qw = (dx1 - dx0 - (n - 1) * kg) / n
    qrows = v['q_rows']
    y = top + dh + v['disp_gap']
    qh = (bot - y - (qrows - 1) * kg - v['fn_gap']) / qrows
    for r in range(qrows):
        if r == 0:
            parts += keys(dx0, y, n, qw, qh, kg, C['grey'], 7, {0: C['green'], 1: C['green'], n - 1: C['yellow']})
        elif r == qrows - 1:
            parts += keys(dx0, y, n - 2, qw, qh, kg, C['grey'], 7)
            ex = dx0 + (n - 2) * (qw + kg)
            parts.append(rect(ex, y, dx1 - ex, qh, C['grey'], 7))
        else:
            parts += keys(dx0, y, n, qw, qh, kg, C['grey'], 7)
        y += qh + kg + (v['fn_gap'] if r == 0 else 0)

    body = '\n    '.join(parts)
    backdrop = BACKDROP.format(bg=C['bg']) + '\n' if v.get('backdrop', True) else ''
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024" width="1024" height="1024">\n'
            f'{backdrop}  <g id="pc1403">\n    {body}\n  </g>\n</svg>\n')


# Colours from faceplate/build_svg.py: the aluminium, the PC-1403H's bezel,
# the logo rule, the LCD, the key caps.
BASE = dict(
    body_h=520, left_w=520, mid_gap=30, kgap=12, disp_h=230, bezel_w=22, lcd_inset=14, lcd='1403',
    disp_gap=28, fn_gap=22, q_cols=8, q_rows=4, sci_rows=2, sci_h=52, sci_gap=26,
    colors=dict(bg='#2d271f', body='#b9bec4', bezel='#4a3727', rule='#c46c34', window='#0d0d0d',
                lcd='#c6cc8c', ink='#1d2218', grey='#e6e4df', brown='#3d3123', green='#2f5a4a',
                yellow='#f2ab14', red='#ee5530'),
)

if __name__ == '__main__':
    root = pathlib.Path(__file__).resolve().parent.parent
    (root / 'frontends/qt6/resources/macos/AppIcon.icon/Assets/pc1403.svg').write_text(build(dict(BASE, backdrop=False)))
    if len(sys.argv) > 1:
        pathlib.Path(sys.argv[1]).write_text(build(BASE))
