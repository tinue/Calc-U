#!/usr/bin/env python3
"""Rewrite the key hit rectangles in app/KeyLayout/ from the generated faceplate SVGs (tools/faceplate/keys.py).

Usage: keys.py DIR [--check]   (DIR holds pc1500.svg, pc1500a.svg, pc1500d.svg, pc1501.svg, pc1600.svg, pc1600k.svg; build.sh runs it)
  --check  exit 1 if a table differs from the SVG instead of rewriting it.
"""

import sys
from pathlib import Path

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT.parents[1] / "tools" / "faceplate"))
import keys  # noqa: E402

# SVG ids that differ from the named-key vocabulary. The PC-1600 has two
# SHIFT keys (svg ids shift2 at the top, shift at the bottom), one machine
# key: the table lists both under one name, top to bottom.
SVG_TO_KEY = {
    "lpar": "(", "rpar": ")", "slash": "/", "aster": "*",
    "minus": "-", "dot": ".", "equal": "=", "plus": "+",
    "shift2": "shift",
}

# (SVG, C++ table). The other PC-1500s share the PC-1500 table, the PC-1600K the
# PC-1600 table; their SVGs must have the same rectangles.
TABLES = [
    ("pc1500.svg", "app/KeyLayout/PC1500KeyLayout.cpp"),
    ("pc1600.svg", "app/KeyLayout/PC1600KeyLayout.cpp"),
]
SAME_AS = [("pc1500a.svg", "pc1500.svg"), ("pc1500d.svg", "pc1500.svg"), ("pc1501.svg", "pc1500.svg"),
           ("pc1600k.svg", "pc1600.svg")]

if __name__ == "__main__":
    sys.exit(keys.main(sys.argv[1:], ROOT, TABLES, SVG_TO_KEY, SAME_AS, __doc__))
