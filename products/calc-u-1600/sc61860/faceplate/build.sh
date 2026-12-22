#!/bin/sh
# build.sh: regenerate the faceplates (LCD off, POWER on), the switch overlay of each layout group and their layout
# tables from the generator:
#   frontends/qt6/resources/faceplates/ (used by Qt and Web):
#   pc1401.png, pc1402.png, pc1403.png, pc1403h.png               (build_svg.py)
#   pc1360.png                                                    (build_svg_1360.py, the PC-1360's own generator)
#   pc1403h-power-off.png, pc1401-power-off.png, pc1360-power-off.png
#                                                                 (overlay.py: the POWER switch at OFF, its frame only,
#                                                                  of the PC-1403H, the PC-1401 and the PC-1360; the
#                                                                  PC-1403's and the PC-1402's frames are the same as
#                                                                  their group's, checked here)
#   pc1403-segments.png, pc1401-segments.png, pc1360-segments.png (each glass's segments' art)
#   app/Faceplate1403Layout.cpp                                   (keys.py: keys, LCD, segments, switch, palette;
#                                                                  the PC-1360's table from build_svg_1360.py)
#   pc1261.png, pc1261-segments.png, pc1261-mode-pro.png, pc1261-mode-rsv.png, pc1261-power-off.png
#                                                                 (build_svg_1261.py: the slide switch at RUN, its
#                                                                  other positions as overlays; no table yet)
# Run by hand after changing the generator, and commit the outputs: the builds do not render.
# Needs uv, Google Chrome (render.sh) and the tools/faceplate/ kit.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
PRODUCT=$(dirname "$(dirname "$HERE")")
OUT=$PRODUCT/frontends/qt6/resources/faceplates
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$OUT"

for model in 1401 1402 1403 1403h; do
    uv run "$HERE/build_svg.py" --model "$model" -o "$TMP/pc$model.svg"
    cp "$TMP/pc$model.png" "$OUT/pc$model.png"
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
    cp "$TMP/pc$1-power-off.png" "$OUT/pc$1-power-off.png"
done
# The PC-1360: its faceplate, its switch's overlay and its segments' art.
uv run "$HERE/build_svg_1360.py" -o "$TMP/pc1360.svg"
uv run "$HERE/build_svg_1360.py" --power off -o "$TMP/pc1360-off.svg"
uv run --script "$HERE/overlay.py" "$TMP/pc1360.png" "$TMP/pc1360-off.png" "$TMP/pc1360-layout.json" \
    "$OUT/pc1360-power-off.png"
cp "$TMP/pc1360.png" "$OUT/pc1360.png"
uv run "$HERE/build_svg_1360.py" --segments-art -o "$TMP/seg1360.svg"
# Each glass's segments' art (every indicator lit on a clear ground), which the GUIs cut a lit indicator from.
for model in 1403h 1401; do
    uv run "$HERE/build_svg.py" --model "$model" --segments-art -o "$TMP/seg$model.svg"
done
cp "$TMP/seg1403h.png" "$OUT/pc1403-segments.png"
cp "$TMP/seg1401.png" "$OUT/pc1401-segments.png"
cp "$TMP/seg1360.png" "$OUT/pc1360-segments.png"
# The PC-1261: its faceplate, the slide switch at RUN, its segments' art and the switch's overlays.
uv run "$HERE/build_svg_1261.py" -o "$TMP/pc1261.svg"
cp "$TMP/pc1261.png" "$OUT/pc1261.png"
uv run "$HERE/build_svg_1261.py" --segments-art -o "$TMP/seg1261.svg"
cp "$TMP/seg1261.png" "$OUT/pc1261-segments.png"
for position in pro:mode-pro rsv:mode-rsv off:power-off; do
    uv run "$HERE/build_svg_1261.py" --switch "${position%%:*}" -o "$TMP/pc1261-at.svg"
    uv run --script "$HERE/overlay.py" "$TMP/pc1261.png" "$TMP/pc1261-at.png" "$TMP/pc1261-layout.json" \
        "$OUT/pc1261-${position#*:}.png"
done
uv run --script "$HERE/keys.py"
