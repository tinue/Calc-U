#!/bin/sh
# build.sh: regenerate the faceplates (LCD off) and the key rectangles from the generators.
#   frontends/qt6/resources/faceplates/pc1500.webp, pc1500A.webp, pc1600.webp   (used by Qt and Web)
#   frontends/qt6/resources/faceplates/pc1600K.webp                            (the PC-1600K; shares the PC-1600's key table)
#   app/KeyLayout/PC1500KeyLayout.cpp, PC1600KeyLayout.cpp                      (the key tables)
# Run by hand after changing a generator, and commit the outputs: the builds do not render.
# Needs uv, Google Chrome (render.sh), cwebp (webp.sh) and the tools/faceplate/ kit.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
PRODUCT=$(dirname "$HERE")
WEBP=$PRODUCT/../../tools/faceplate/webp.sh
OUT=$PRODUCT/frontends/qt6/resources/faceplates
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

uv run "$HERE/build_svg_1500.py" --keep-svg -o "$TMP/pc1500.svg"
uv run "$HERE/build_svg_1500.py" --model 1500a --keep-svg -o "$TMP/pc1500a.svg"
uv run "$HERE/build_svg_1600.py" --keep-svg -o "$TMP/pc1600.svg"
uv run "$HERE/build_svg_1600.py" --model 1600k --keep-svg -o "$TMP/pc1600k.svg"
"$WEBP" "$TMP/pc1500.png" "$OUT/pc1500.webp"
"$WEBP" "$TMP/pc1500a.png" "$OUT/pc1500A.webp"
"$WEBP" "$TMP/pc1600.png" "$OUT/pc1600.webp"
"$WEBP" "$TMP/pc1600k.png" "$OUT/pc1600K.webp"
python3 "$HERE/keys.py" "$TMP"
