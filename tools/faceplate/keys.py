#!/usr/bin/env python3
"""Rewrite the key rectangles of a product's C++ key tables from its generated faceplate SVGs.

Every key of a faceplate SVG carries its rectangle in the faceplate's pixels
(svgkit.svg_keys: data-x/y/w/h). rewrite() sets the x, y, w, h of every
`{"<key>", x, y, w, h},` entry of a C++ table in place, keeping the table's
order, comments and key names (the product's key vocabulary). Calc-U-1600's
faceplate/keys.py calls main() with its tables and the SVG ids that differ
from its key names; Calc-U-59 and the SC61860 models write their tables with keys.py
scripts of their own.

Several entries may share a name (two keys that are one machine key): they
take that name's rectangles by occurrence, top to bottom, then left to right.
"""

import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import svgkit  # noqa: E402

ENTRY_RE = re.compile(r'\{"([^"]+)", [\d.]+, [\d.]+, [\d.]+, [\d.]+\},')


def svg_keys(svg_path, id_map):
    """Ordered list of (name, (x, y, w, h)) in the SVG's document order, ids mapped by `id_map`."""
    keys = svgkit.svg_keys(Path(svg_path).read_text())
    return [(id_map.get(n, n), tuple(f"{v:g}" for v in r)) for n, r in keys.items()]


def rewrite(keys, cpp_path):
    """(old, new) text of the table at `cpp_path` with the rectangles of `keys`.

    The entry "lcd" is not a key (the display rectangle) and stays as it is. Exits with a message when a table entry has no rectangle left or
    a rectangle no entry.
    """
    pending = {}
    for name, rect in sorted(keys, key=lambda k: (float(k[1][1]), float(k[1][0]))):
        pending.setdefault(name, []).append(rect)

    def entry(m):
        name = m.group(1)
        if name == "lcd":
            return m.group(0)
        if not pending.get(name):
            sys.exit(f"{cpp_path}: key '{name}' has no rectangle left in the SVG")
        x, y, w, h = pending[name].pop(0)
        return f'{{"{name}", {x}, {y}, {w}, {h}}},'

    text = Path(cpp_path).read_text()
    new = ENTRY_RE.sub(entry, text)
    left = {n: r for n, r in pending.items() if r}
    if left:
        sys.exit(f"{cpp_path}: keys in the SVG without a table entry: {sorted(left)}")
    return text, new


def main(argv, root, tables, id_map=None, same_as=(), usage=__doc__):
    """The command line of a product's keys.py: `keys.py DIR [--check]`.

    DIR holds the SVGs. `tables`: (SVG name, table path relative to `root`);
    `same_as`: (SVG, SVG) pairs that share one table and so must have the same
    rectangles. --check exits 1 if a table differs from its SVG instead of
    rewriting it.
    """
    id_map = id_map or {}
    args = [a for a in argv if a != "--check"]
    if len(args) != 1:
        sys.exit(usage)
    check, svg_dir = "--check" in argv, Path(args[0])
    for a, b in same_as:
        if svg_keys(svg_dir / a, id_map) != svg_keys(svg_dir / b, id_map):
            sys.exit(f"{a} and {b} differ in their key rectangles; they share one table")
    differ = False
    for svg, cpp in tables:
        old, new = rewrite(svg_keys(svg_dir / svg, id_map), Path(root) / cpp)
        if old != new:
            differ = True
            if check:
                print(f"{cpp} differs from {svg}")
            else:
                (Path(root) / cpp).write_text(new)
                print(f"updated {cpp}")
    return 1 if check and differ else 0
