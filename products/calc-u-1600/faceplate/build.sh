#!/bin/sh
# build.sh: regenerate the faceplates (LCD off) and the key rectangles from the generators.
#   frontends/qt6/resources/faceplates/pc1500.webp, pc1500A.webp, pc1500d.webp, pc1501.webp, pc1600.webp   (used by Qt and Web)
#   frontends/qt6/resources/faceplates/pc1500-segments.webp, pc1600-segments.webp   (the indicators, all lit, which the GUIs cut a lit one from)
#   frontends/qt6/resources/faceplates/pc1600K.webp                            (the PC-1600K; no app shows it, git-ignored)
#   app/KeyLayout/PC1500KeyLayout.cpp, PC1600KeyLayout.cpp                      (the key tables)
# Run by hand after changing a generator, and commit the outputs: the builds do not render.
# Needs uv, Google Chrome (render.sh), cwebp (webp.sh) and the tools/faceplate/ kit.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
PRODUCT=$(dirname "$HERE")
KIT=$PRODUCT/../../tools/faceplate
WEBP=$KIT/webp.sh
OUT=$PRODUCT/frontends/qt6/resources/faceplates
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
# render <out> <generator> [its options]: <out>.svg, its layout and <out>.png; the PNG is only the input of webp.sh, so it is
# rendered without the generator's slow lossless compression
render() {
    out=$1; shift
    uv run "$@" --no-png -o "$out.svg"
    "$KIT/render.sh" "$out.svg" "$out.png"
}

render "$TMP/pc1500" "$HERE/build_svg_1500.py"
render "$TMP/pc1500a" "$HERE/build_svg_1500.py" --model 1500a
render "$TMP/pc1500d" "$HERE/build_svg_1500.py" --model 1500d
render "$TMP/pc1501" "$HERE/build_svg_1500.py" --model 1501
render "$TMP/pc1500-segments" "$HERE/build_svg_1500.py" --segments-art
render "$TMP/pc1600" "$HERE/build_svg_1600.py"
render "$TMP/pc1600-segments" "$HERE/build_svg_1600.py" --segments-art
render "$TMP/pc1600k" "$HERE/build_svg_1600.py" --model 1600k
"$WEBP" "$TMP/pc1500.png" "$OUT/pc1500.webp"
"$WEBP" "$TMP/pc1500a.png" "$OUT/pc1500A.webp"
"$WEBP" "$TMP/pc1500d.png" "$OUT/pc1500d.webp"
"$WEBP" "$TMP/pc1501.png" "$OUT/pc1501.webp"
"$WEBP" --lossless "$TMP/pc1500-segments.png" "$OUT/pc1500-segments.webp"
"$WEBP" "$TMP/pc1600.png" "$OUT/pc1600.webp"
"$WEBP" --lossless "$TMP/pc1600-segments.png" "$OUT/pc1600-segments.webp"
"$WEBP" "$TMP/pc1600k.png" "$OUT/pc1600K.webp"
python3 "$HERE/keys.py" "$TMP"
