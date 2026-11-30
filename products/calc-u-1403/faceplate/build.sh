#!/bin/sh
# build.sh: regenerate the faceplates (LCD off, POWER on), the PC-1403/1403H switch overlay and their layout table
# from the generator:
#   pc1401.png, pc1402.png, pc1403.png, pc1403h.png, pc1421.png  (next to this script)
#   pc1403h-power-off.png                                         (overlay.py: the POWER switch at OFF, its frame only;
#                                                                  the PC-1403's frame is the same, checked here)
#   frontends/qt6/resources/faceplates/pc1403.png, pc1403h.png,
#   frontends/qt6/resources/faceplates/pc1403h-power-off.png      (used by Qt and Web)
#   app/Faceplate1403Layout.cpp                                   (keys.py: keys, LCD, segments, switch, palette)
# Run by hand after changing the generator, and commit the outputs: the builds do not render.
# Needs uv, Google Chrome (render.sh) and the tools/faceplate/ kit.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
PRODUCT=$(dirname "$HERE")
OUT=$PRODUCT/frontends/qt6/resources/faceplates
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

for model in 1401 1402 1403 1403h 1421; do
    uv run "$HERE/build_svg.py" --model "$model" -o "$TMP/pc$model.svg"
    cp "$TMP/pc$model.png" "$HERE/pc$model.png"
done
uv run "$HERE/build_svg.py" --model 1403h --power off -o "$TMP/pc1403h-off.svg"
uv run --script "$HERE/overlay.py" "$TMP/pc1403h.png" "$TMP/pc1403h-off.png" "$TMP/pc1403h-layout.json" \
    "$HERE/pc1403h-power-off.png"
# The PC-1403 takes the same overlay: its switch frame must be the PC-1403H's.
uv run "$HERE/build_svg.py" --model 1403 --power off -o "$TMP/pc1403-off.svg"
uv run --script "$HERE/overlay.py" "$TMP/pc1403.png" "$TMP/pc1403-off.png" "$TMP/pc1403-layout.json" \
    "$TMP/pc1403-power-off.png"
cmp -s "$TMP/pc1403-power-off.png" "$HERE/pc1403h-power-off.png" || {
    echo "the PC-1403's POWER switch differs from the PC-1403H's overlay" >&2; exit 1; }
mkdir -p "$OUT"
cp "$HERE/pc1403.png" "$HERE/pc1403h.png" "$HERE/pc1403h-power-off.png" "$OUT/"
uv run --script "$HERE/keys.py"
