#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["fonttools", "brotli"]
# ///
"""Build the cue cards' font, one file for every frontend, and app/'s table of its widths.

The letters are Archivo Bold's (frontends/web/fonts/archivo-700.woff2), the Greek letters, arrows and
signs Inter Bold's, brought to Archivo's capital height; the few signs neither has are put together here.
The font has no kerning and no ligatures, and its letter spacing is in the widths: a text is as wide as
the sum of its letters, in every frontend, so that app/CueCardDrawing can place it without asking one.

Writes frontends/swift/App/Fonts/CalcU59Card-Bold.ttf (Qt takes it from there too),
frontends/web/fonts/CalcU59Card-Bold.woff2 and app/CueCardFont.cpp.

Usage: build_card_font.py --inter <Inter[opsz,wght].ttf>
Inter: https://github.com/google/fonts/tree/main/ofl/inter (SIL OFL 1.1), SHA-256 in INTER_SHA256.
"""
import argparse
import hashlib
import sys
from math import cos, radians, sin
from pathlib import Path

from fontTools.fontBuilder import FontBuilder
from fontTools.misc.transform import Transform
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.recordingPen import DecomposingRecordingPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont

HERE = Path(__file__).resolve().parent
PRODUCT = HERE.parent
INTER_SHA256 = "29160a80ff49ddcab2c97711247e08b1fab27a484a329ce8b813d820dc559031"
FAMILY = "Calc-U 59 Card"
UPM = 1000
SPACING = 25   # letter spacing, half on each side of a letter
SIGNS = ("ΑΒΓΔΕΖΗΘΙΚΛΜΝΞΟΠΡΣΤΥΦΧΨΩαβγδεζηθικλμνξοπρςστυφχψω"
         "←→↑↓↔↕√△∞∑∏∫≈≠≤≥−′″")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--inter", required=True, type=Path)
    args = ap.parse_args()
    if hashlib.sha256(args.inter.read_bytes()).hexdigest() != INTER_SHA256:
        sys.exit("another Inter than the one this font is built from (INTER_SHA256)")

    archivo = TTFont(PRODUCT / "frontends/web/fonts/archivo-700.woff2")
    inter = TTFont(args.inter)
    a_set, i_set = archivo.getGlyphSet(), inter.getGlyphSet(location={"wght": 700, "opsz": 14})
    a_map, i_map = archivo.getBestCmap(), inter.getBestCmap()
    a_scale = UPM / archivo["head"].unitsPerEm
    i_scale = a_scale * archivo["OS/2"].sCapHeight / inter["OS/2"].sCapHeight

    glyphs, widths, cmap = {}, {}, {}

    def add(cp, parts, width):
        """A glyph of (glyph set, glyph name, transform) parts or point lists."""
        name = ".notdef" if cp is None else f"u{cp:04X}"
        pen = TTGlyphPen(None)
        quad = Cu2QuPen(pen, 0.5)
        for part in parts:
            if isinstance(part, list):
                quad.moveTo(part[0])
                for pt in part[1:]:
                    quad.lineTo(pt)
                quad.closePath()
                continue
            source, glyph, tr = part
            rec = DecomposingRecordingPen(source)
            source[glyph].draw(rec)
            rec.replay(TransformPen(quad, tr))
        glyphs[name], widths[name] = pen.glyph(), round(width)
        if cp is not None:
            cmap[cp] = name

    half = SPACING / 2
    add(None, [[(50, 0), (50, 686), (450, 686), (450, 0)]], 500)
    for cp, g in sorted(a_map.items()):
        add(cp, [(a_set, g, Transform(a_scale, 0, 0, a_scale, half, 0))], a_set[g].width * a_scale + SPACING)
    for ch in SIGNS:
        if ord(ch) in a_map:
            continue
        g = i_map[ord(ch)]
        add(ord(ch), [(i_set, g, Transform(i_scale, 0, 0, i_scale, half, 0))], i_set[g].width * i_scale + SPACING)

    def at(ch, scale, dx, dy):
        src, m, s = (a_set, a_map, a_scale) if ord(ch) in a_map else (i_set, i_map, i_scale)
        return (src, m[ord(ch)], Transform(s * scale, 0, 0, s * scale, dx, dy))

    arrow = i_set[i_map[ord("→")]].width * i_scale
    add(0x21C4, [at("→", .78, half, 210), at("←", .78, half, -60)], arrow * .78 + SPACING)
    root = i_set[i_map[ord("√")]].width * i_scale
    for cp, digit in ((0x221B, "3"), (0x221C, "4")):
        add(cp, [at(digit, .5, half, 380), at("√", 1, half + 170, 0)], root + 170 + SPACING)
    add(0x2220, [[(half + 40, 0), (half + 440, 560), (half + 520, 505), (half + 232, 100), (half + 560, 100), (half + 560, 0)]],
        600 + SPACING)   # the angle sign

    # The signs of the surveying and navigation cards: curve, rectangle, right angle, Aries.
    def arc(cx, cy, r, a0, a1, n=24):
        return [(cx + r * cos(radians(a0 + (a1 - a0) * k / n)), cy + r * sin(radians(a0 + (a1 - a0) * k / n))) for k in range(n + 1)]
    add(0x2312, [arc(half + 400, -60, 560, 135, 45) + arc(half + 400, -60, 480, 45, 135)], 800 + SPACING)
    add(0x25AD, [[(half + 40, 100), (half + 40, 560), (half + 760, 560), (half + 760, 100)],
                 [(half + 115, 175), (half + 685, 175), (half + 685, 485), (half + 115, 485)]], 800 + SPACING)
    add(0x221F, [[(half + 60, 0), (half + 60, 620), (half + 150, 620), (half + 150, 330), (half + 440, 330), (half + 440, 90), (half + 600, 90), (half + 600, 0)],
                 [(half + 150, 90), (half + 370, 90), (half + 370, 260), (half + 150, 260)]], 640 + SPACING)
    add(0x03D2, [[(half + 255, 0), (half + 255, 420)] + arc(half + 145, 420, 110, 0, 200) + arc(half + 145, 420, 200, 200, 0)[:-1]
                 + [(half + 345, 470)] + arc(half + 545, 420, 200, 180, -20) + arc(half + 545, 420, 110, -20, 180) + [(half + 435, 0), (half + 345, 0), (half + 255, 0)]], 690 + SPACING)

    fb = FontBuilder(UPM, isTTF=True)
    order = [".notdef"] + [n for n in glyphs if n != ".notdef"]
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap(cmap)
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics({n: (widths[n], getattr(glyphs[n], "xMin", 0) or 0) for n in order})
    fb.setupHorizontalHeader(ascent=900, descent=-220)
    fb.setupNameTable({"copyright": "Copyright 2020 The Archivo Project Authors (https://github.com/Omnibus-Type/Archivo); "
                                    "Copyright 2020 The Inter Project Authors (https://github.com/rsms/inter)",
                       "familyName": FAMILY, "styleName": "Bold", "uniqueFontIdentifier": "CalcU59Card-Bold",
                       "fullName": FAMILY + " Bold", "version": "Version 1.0", "psName": "CalcU59Card-Bold",
                       "licenseDescription": "SIL Open Font License 1.1", "licenseInfoURL": "https://scripts.sil.org/OFL"})
    fb.setupOS2(sTypoAscender=900, sTypoDescender=-220, usWinAscent=1000, usWinDescent=300, usWeightClass=700,
                fsSelection=0x20, sCapHeight=686, sxHeight=520)
    fb.setupPost()
    fb.font["head"].macStyle = 1
    fb.font["head"].created = fb.font["head"].modified = 3_880_000_000   # the same bytes at every build
    fb.font.recalcTimestamp = False
    ttf = PRODUCT / "frontends/swift/App/Fonts/CalcU59Card-Bold.ttf"
    ttf.parent.mkdir(exist_ok=True)
    fb.font.save(ttf)
    fb.font.flavor = "woff2"
    fb.font.save(PRODUCT / "frontends/web/fonts/CalcU59Card-Bold.woff2")

    rows = [f"{{0x{cp:04X}, {widths[n]}}}" for cp, n in sorted(cmap.items())]
    lines = ["    " + ", ".join(rows[i:i + 8]) + "," for i in range(0, len(rows), 8)]
    (PRODUCT / "app/CueCardFont.cpp").write_bytes(("""#include "CueCardFont.hpp"
#include <algorithm>
#include <iterator>

// Generated by faceplate/build_card_font.py with the font itself. Do not edit.

namespace cu59 {

namespace {
struct Width { char32_t cp; short width; };   // width in 1/1000 of the size
constexpr Width kWidths[] = {
""" + "\n".join(lines) + """
};
} // namespace

double cueCardCharWidth(char32_t cp) {
    const auto* w = std::lower_bound(std::begin(kWidths), std::end(kWidths), cp, [](const Width& a, char32_t b) { return a.cp < b; });
    if (w != std::end(kWidths) && w->cp == cp) return w->width / 1000.0;
    if (cp >= 0x300 && cp <= 0x36F) return 0;   // a combining mark
    return cp >= 0x2E80 ? 1.0 : 0.65;           // the system's font draws it
}

} // namespace cu59
""").encode())
    print(len(order), "glyphs,", ttf.stat().st_size, "bytes")


if __name__ == "__main__":
    main()
