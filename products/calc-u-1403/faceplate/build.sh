#!/bin/sh
# build.sh: regenerate the faceplates (LCD off) and the PC-1403H's layout table from the generator:
#   pc1401.png, pc1402.png, pc1403h.png, pc1421.png              (next to this script)
#   frontends/qt6/resources/faceplates/pc1403h.png                (used by Qt and Web)
#   app/Faceplate1403Layout.cpp                                   (keys.py: keys, LCD, segments, palette)
# Run by hand after changing the generator, and commit the outputs: the builds do not render.
# Needs uv, Google Chrome (render.sh) and the tools/faceplate/ kit.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
PRODUCT=$(dirname "$HERE")
OUT=$PRODUCT/frontends/qt6/resources/faceplates
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

for model in 1401 1402 1403h 1421; do
    uv run "$HERE/build_svg.py" --model "$model" -o "$TMP/pc$model.svg"
    cp "$TMP/pc$model.png" "$HERE/pc$model.png"
done
mkdir -p "$OUT"
cp "$HERE/pc1403h.png" "$OUT/pc1403h.png"
uv run --script "$HERE/keys.py"
