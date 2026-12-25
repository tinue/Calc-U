#!/bin/sh
# build.sh: regenerate what the apps show of the faceplates in faceplates.json, and their layout tables:
#   frontends/qt6/resources/faceplates/ (used by Qt and Web):
#   pc<model>.webp             the faceplate: LCD off, the switch as the art shows it
#   the switch's overlays      its frame only, one per other position (overlay.py); a group's models share them, so
#                              their frames must be the same (checked here)
#   the segments' art          every indicator lit on a clear ground, which the GUIs cut a lit indicator from
#   app/Faceplate1403Layout.cpp (keys.py)
# Usage: build.sh [MODEL...]   only the art of these models' groups (PC-1475), else of every model.
# Run by hand after changing a generator, and commit the outputs: the builds do not render.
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
# One model, by its line of keys.py --jobs. The first of a group writes the overlays and the segments' art.
model() {
    generator=$HERE/$1; drawn=$2; first=$3; option=$4; overlays=$(echo "$5" | tr , ' '); segments=$6
    render "$TMP/pc$drawn" "$generator" --model "$drawn"
    "$WEBP" "$TMP/pc$drawn.png" "$OUT/pc$drawn.webp"
    for overlay in $overlays; do
        position=${overlay%%=*}
        render "$TMP/pc$drawn-$position-face" "$generator" --model "$drawn" "$option$position"
        uv run --script "$HERE/overlay.py" "$TMP/pc$drawn.png" "$TMP/pc$drawn-$position-face.png" \
            "$TMP/pc$drawn-layout.json" "$TMP/pc$drawn-$position.png"
        [ "$drawn" != "$first" ] || "$WEBP" --lossless "$TMP/pc$drawn-$position.png" "$OUT/${overlay#*=}"
    done
    [ "$drawn" = "$first" ] || return 0
    render "$TMP/seg$drawn" "$generator" --model "$drawn" --segments-art
    "$WEBP" --lossless "$TMP/seg$drawn.png" "$OUT/$segments"
}
uv run --script "$HERE/keys.py" --jobs "$@" > "$TMP/jobs"
pids=
running=0
while read -r generator drawn first option overlays segments; do
    # Four browsers at a time.
    if [ "$running" -eq 4 ]; then
        for pid in $pids; do wait "$pid"; done
        pids=; running=0
    fi
    model "$generator" "$drawn" "$first" "$option" "$overlays" "$segments" </dev/null & pids="$pids $!"
    running=$((running + 1))
done < "$TMP/jobs"
for pid in $pids; do wait "$pid"; done
while read -r generator drawn first option overlays segments; do
    for overlay in $(echo "$overlays" | tr , ' '); do
        position=${overlay%%=*}
        cmp -s "$TMP/pc$first-$position.png" "$TMP/pc$drawn-$position.png" || {
            echo "the switch of pc$drawn at $position differs from the overlay of pc$first" >&2; exit 1; }
    done
done < "$TMP/jobs"
uv run --script "$HERE/keys.py"
