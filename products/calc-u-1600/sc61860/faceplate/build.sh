#!/bin/sh
# build.sh: regenerate the faceplates (LCD off, POWER on), the switch overlay of each layout group and their layout
# tables from the generator:
#   frontends/qt6/resources/faceplates/ (used by Qt and Web):
#   pc1401.webp, pc1402.webp, pc1403.webp, pc1403h.webp               (build_svg.py)
#   pc1421.webp                                                    (build_svg.py)
#   pc1460.webp                                                    (build_svg_1450.py)
#   pc1360.webp                                                    (build_svg_1360.py, the PC-1360's own generator)
#   pc1261.webp, pc1261-off.webp, pc1261-pro.webp, pc1261-rsv.webp, pc1261-segments.webp
#                                                                 (build_svg_1261.py: the slide switch at RUN, overlays for the rest)
#   pc1350.webp, pc1350jp.webp                                     (build_svg_1360.py: the PC-1350 and the PC-1350J)
#   pc1403h-power-off.webp, pc1401-power-off.webp, pc1421-power-off.webp, pc1460-power-off.webp, pc1360-power-off.webp,
#   pc1350-power-off.webp, pc1350jp-power-off.webp
#                                                                 (overlay.py: the POWER switch at OFF, its frame only,
#                                                                  of the PC-1403H, the PC-1401, the PC-1421, the PC-1460, the PC-1360, the
#                                                                  PC-1350 and the PC-1350J; the PC-1403's and the PC-1402's frames are the same as
#                                                                  their group's, checked here)
#   pc1403-segments.webp, pc1401-segments.webp, pc1421-segments.webp, pc1460-segments.webp, pc1360-segments.webp, pc1350-segments.webp,
#   pc1350jp-segments.webp                                         (each glass's segments' art)
#   app/Faceplate1403Layout.cpp                                   (keys.py: keys, LCD, segments, switch, palette;
#                                                                  the tables of the glasses of dots from build_svg_1360.py)
# Run by hand after changing the generator, and commit the outputs: the builds do not render.
# Needs uv, Google Chrome (render.sh), cwebp (webp.sh) and the tools/faceplate/ kit.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
PRODUCT=$(dirname "$(dirname "$HERE")")
KIT=$PRODUCT/../../tools/faceplate
WEBP=$KIT/webp.sh
OUT=$PRODUCT/frontends/qt6/resources/faceplates
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$OUT"
# render <out> <generator> [its options]: <out>.svg, its layout and <out>.png; the PNG is only the input of webp.sh and
# overlay.py, so it is rendered without the generator's slow lossless compression
render() {
    out=$1; shift
    uv run "$@" --no-png -o "$out.svg"
    "$KIT/render.sh" "$out.svg" "$out.png"
}

pids=
for model in 1401 1402 1403 1403h; do
    { render "$TMP/pc$model" "$HERE/build_svg.py" --model "$model"
      "$WEBP" "$TMP/pc$model.png" "$OUT/pc$model.webp"; } & pids="$pids $!"
done
for pid in $pids; do wait "$pid"; done
# overlay <model>: the POWER switch at OFF cut out of the model's render
overlay() {
    render "$TMP/pc$1-off" "$HERE/build_svg.py" --model "$1" --power off
    uv run --script "$HERE/overlay.py" "$TMP/pc$1.png" "$TMP/pc$1-off.png" "$TMP/pc$1-layout.json" \
        "$TMP/pc$1-power-off.png"
}
# One overlay per layout group; its other model takes it: their switch frames must be the same.
for group in "1403h 1403" "1401 1402"; do
    set -- $group
    overlay "$1" & first=$!
    overlay "$2" & second=$!
    wait "$first"; wait "$second"
    cmp -s "$TMP/pc$1-power-off.png" "$TMP/pc$2-power-off.png" || {
        echo "the PC-$2's POWER switch differs from the PC-$1's overlay" >&2; exit 1; }
    "$WEBP" --lossless "$TMP/pc$1-power-off.png" "$OUT/pc$1-power-off.webp"
done
# The models with a faceplate of their own, side by side: each one's faceplate, switch overlay (around it the panel,
# whose colour is the model's own) and segments' art.
# own <generator> <model> <the options that move POWER to OFF>
own() {
    generator=$1; model=$2; shift 2
    render "$TMP/pc$model" "$HERE/$generator" --model "$model"
    render "$TMP/pc$model-off" "$HERE/$generator" --model "$model" "$@"
    set -- "$model"
    uv run --script "$HERE/overlay.py" "$TMP/pc$1.png" "$TMP/pc$1-off.png" "$TMP/pc$1-layout.json" \
        "$TMP/pc$1-power-off.png"
    render "$TMP/seg$1" "$HERE/$generator" --model "$1" --segments-art
    "$WEBP" "$TMP/pc$1.png" "$OUT/pc$1.webp"
    "$WEBP" --lossless "$TMP/pc$1-power-off.png" "$OUT/pc$1-power-off.webp"
    "$WEBP" --lossless "$TMP/seg$1.png" "$OUT/pc$1-segments.webp"
}
pids=
for model in 1360 1350 1350jp; do
    own build_svg_1360.py "$model" --power off & pids="$pids $!"
done
own build_svg.py 1421 --power off & pids="$pids $!"
own build_svg_1450.py 1460 --switch power=off & pids="$pids $!"
# The PC-1261: the slide switch at RUN, an overlay for each other position.
{ render "$TMP/pc1261" "$HERE/build_svg_1261.py"
  "$WEBP" "$TMP/pc1261.png" "$OUT/pc1261.webp"
  for position in off pro rsv; do
      render "$TMP/pc1261-$position-face" "$HERE/build_svg_1261.py" --switch "$position"
      uv run --script "$HERE/overlay.py" "$TMP/pc1261.png" "$TMP/pc1261-$position-face.png" "$TMP/pc1261-layout.json" \
          "$TMP/pc1261-$position.png"
      "$WEBP" --lossless "$TMP/pc1261-$position.png" "$OUT/pc1261-$position.webp"
  done
  render "$TMP/seg1261" "$HERE/build_svg_1261.py" --segments-art
  "$WEBP" --lossless "$TMP/seg1261.png" "$OUT/pc1261-segments.webp"; } & pids="$pids $!"
# The layout groups' segments' art (every indicator lit on a clear ground), which the GUIs cut a lit indicator from.
for model in 1403h 1401; do
    render "$TMP/seg$model" "$HERE/build_svg.py" --model "$model" --segments-art & pids="$pids $!"
done
for pid in $pids; do wait "$pid"; done
"$WEBP" --lossless "$TMP/seg1403h.png" "$OUT/pc1403-segments.webp"
"$WEBP" --lossless "$TMP/seg1401.png" "$OUT/pc1401-segments.webp"
uv run --script "$HERE/keys.py"
