#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["fonttools"]
# ///
"""Cut Noto Sans JP down to fonts/notosansjp-faceplate.otf: printable ASCII, the characters of svgkit.JAPANESE and
of the constant KANJI of every generator. A generator that prints another Japanese character names it in its KANJI; then run this once.

Usage: cutfont.py NotoSansJP-Regular.otf   (SIL Open Font License, https://github.com/notofonts/noto-cjk)
"""
import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__

from fontTools import subset  # noqa: E402
from fontTools.ttLib import TTFont  # noqa: E402

import svgkit  # noqa: E402


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    text = svgkit.JAPANESE + "".join(map(chr, range(32, 127)))
    for generator in (svgkit.HERE.parents[1] / "products").glob("**/faceplate/build_svg*.py"):
        text += "".join(re.findall(r'^KANJI = "([^"]*)"', generator.read_text(), re.M))
    options = subset.Options(name_IDs=["*"], hinting=False, layout_features=[])
    font = TTFont(sys.argv[1], recalcTimestamp=False)
    if missing := [c for c in sorted(set(text)) if ord(c) not in font.getBestCmap()]:
        sys.exit(f"{Path(sys.argv[1]).name} lacks {' '.join(missing)}")
    cut = subset.Subsetter(options)
    cut.populate(text=text)
    cut.subset(font)
    font.save(svgkit.FONTS / svgkit.FONT_JP_FILE)
    print(f"{svgkit.FONT_JP_FILE}: {len(set(text))} characters")


if __name__ == "__main__":
    main()
