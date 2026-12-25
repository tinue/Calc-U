#!/bin/sh
# build.sh: regenerate the faceplates (LCD off, POWER on), the switch overlay of each layout group and their layout
# tables from the generator:
#   frontends/qt6/resources/faceplates/ (used by Qt and Web):
#   pc1401.webp, pc1402.webp, pc1403.webp, pc1403h.webp               (build_svg.py)
#   pc1360.webp                                                    (build_svg_1360.py, the PC-1360's own generator)
#   pc1350.webp, pc1350jp.webp                                     (build_svg_1360.py: the PC-1350 and the Japanese one;
#                                                                  no frontend shows them yet, git-ignored)
#   pc1403h-power-off.webp, pc1401-power-off.webp, pc1360-power-off.webp
#                                                                 (overlay.py: the POWER switch at OFF, its frame only,
#                                                                  of the PC-1403H, the PC-1401 and the PC-1360; the
#                                                                  PC-1403's and the PC-1402's frames are the same as
#                                                                  their group's, checked here)
#   pc1403-segments.webp, pc1401-segments.webp, pc1360-segments.webp (each glass's segments' art)
#   app/Faceplate1403Layout.cpp                                   (keys.py: keys, LCD, segments, switch, palette;
#                                                                  the PC-1360's table from build_svg_1360.py)
# Run by hand after changing the generator, and commit the outputs: the builds do not render.
# Needs uv, Google Chrome (render.sh), cwebp (webp.sh) and the tools/faceplate/ kit.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
PRODUCT=$(dirname "$(dirname "$HERE")")
WEBP=$PRODUCT/../../tools/faceplate/webp.sh
OUT=$PRODUCT/frontends/qt6/resources/faceplates
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$OUT"

for model in 1401 1402 1403 1403h; do
    uv run "$HERE/build_svg.py" --model "$model" -o "$TMP/pc$model.svg"
    "$WEBP" "$TMP/pc$model.png" "$OUT/pc$model.webp"
done
# overlay <model>: the POWER switch at OFF cut out of the model's render
overlay() {
    uv run "$HERE/build_svg.py" --model "$1" --power off -o "$TMP/pc$1-off.svg"
    uv run --script "$HERE/overlay.py" "$TMP/pc$1.png" "$TMP/pc$1-off.png" "$TMP/pc$1-layout.json" \
        "$TMP/pc$1-power-off.png"
}
# One overlay per layout group; its other model takes it: their switch frames must be the same.
for group in "1403h 1403" "1401 1402"; do
    set -- $group
    overlay "$1"
    overlay "$2"
    cmp -s "$TMP/pc$1-power-off.png" "$TMP/pc$2-power-off.png" || {
        echo "the PC-$2's POWER switch differs from the PC-$1's overlay" >&2; exit 1; }
    "$WEBP" --lossless "$TMP/pc$1-power-off.png" "$OUT/pc$1-power-off.webp"
done
# The PC-1360: its faceplate, its switch's overlay and its segments' art.
uv run "$HERE/build_svg_1360.py" -o "$TMP/pc1360.svg"
uv run "$HERE/build_svg_1360.py" --power off -o "$TMP/pc1360-off.svg"
uv run --script "$HERE/overlay.py" "$TMP/pc1360.png" "$TMP/pc1360-off.png" "$TMP/pc1360-layout.json" \
    "$TMP/pc1360-power-off.png"
"$WEBP" --lossless "$TMP/pc1360-power-off.png" "$OUT/pc1360-power-off.webp"
"$WEBP" "$TMP/pc1360.png" "$OUT/pc1360.webp"
for model in 1350 1350jp; do
    uv run "$HERE/build_svg_1360.py" --model "$model" -o "$TMP/pc$model.svg"
    "$WEBP" "$TMP/pc$model.png" "$OUT/pc$model.webp"
done
uv run "$HERE/build_svg_1360.py" --segments-art -o "$TMP/seg1360.svg"
# Each glass's segments' art (every indicator lit on a clear ground), which the GUIs cut a lit indicator from.
for model in 1403h 1401; do
    uv run "$HERE/build_svg.py" --model "$model" --segments-art -o "$TMP/seg$model.svg"
done
"$WEBP" --lossless "$TMP/seg1403h.png" "$OUT/pc1403-segments.webp"
"$WEBP" --lossless "$TMP/seg1401.png" "$OUT/pc1401-segments.webp"
"$WEBP" --lossless "$TMP/seg1360.png" "$OUT/pc1360-segments.webp"
uv run --script "$HERE/keys.py"
