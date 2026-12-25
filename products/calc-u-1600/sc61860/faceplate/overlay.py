#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10,<3.15"
# dependencies = ["pillow", "pyoxipng"]
# ///
"""Cut a switch's overlay out of a faceplate rendered with the switch in its other position.

The overlay is the switch's frame (`power_switch` of the layout JSON, in platekit's `switches`) cut out of `other.png`, so it
covers the same frame of `faceplate.png` pixel for pixel. The two renders must differ inside the
frame only: else the overlay would not fit seamlessly, and the script stops.

Usage: overlay.py faceplate.png other.png layout.json out.png   (build.sh runs it)
"""

import json
import sys
from pathlib import Path

sys.dont_write_bytecode = True   # keep the source folders free of __pycache__
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools" / "faceplate"))

import oxipng  # noqa: E402
from PIL import Image, ImageChops  # noqa: E402

import svgkit  # noqa: E402  (tag_srgb)


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    face_path, other_path, layout_path, out = sys.argv[1:]
    layout = json.loads(Path(layout_path).read_text())
    r = layout["power_switch"] if "power_switch" in layout else layout["switches"]["power"]   # platekit's layouts
    box = (r["x"], r["y"], r["x"] + r["w"], r["y"] + r["h"])
    face, other = (Image.open(p).convert("RGBA") for p in (face_path, other_path))
    if face.size != other.size:
        sys.exit(f"{other_path}: {other.size}, not the faceplate's {face.size}")
    # Per band: getbbox of an RGBA image looks at the alpha band alone.
    for band in ImageChops.difference(face, other).split():
        b = band.getbbox()
        if b and not (b[0] >= box[0] and b[1] >= box[1] and b[2] <= box[2] and b[3] <= box[3]):
            sys.exit(f"the renders differ outside the switch's frame {box}: {b}")
    other.crop(box).save(out)
    oxipng.optimize(out, level=4, strip=oxipng.StripChunks.safe())
    svgkit.tag_srgb(out)   # as the faceplate: the same colours on a wide-gamut display
    print(f"{Path(out).name}: {r['w']} x {r['h']} at ({r['x']}, {r['y']})")


if __name__ == "__main__":
    main()
