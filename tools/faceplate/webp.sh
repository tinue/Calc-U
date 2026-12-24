#!/bin/sh
# webp.sh [--lossless] in.png out.webp  -- a render as the WebP file the frontends show
# A faceplate is lossy: its brushed metal takes megabytes as PNG or lossless. What is drawn over it or cut out of it
# (a switch's overlay, the segments' art) is --lossless: small as it is, and exact.
# Needs cwebp (brew install webp).
set -e
HOW="-q 90 -sharp_yuv"
if [ "$1" = --lossless ]; then HOW="-lossless"; shift; fi
[ $# -eq 2 ] || { echo "usage: webp.sh [--lossless] in.png out.webp" >&2; exit 2; }
command -v cwebp >/dev/null || { echo "webp.sh: cwebp not found (brew install webp)" >&2; exit 1; }
# shellcheck disable=SC2086  # HOW is a list of options
cwebp -quiet $HOW -m 6 -metadata none "$1" -o "$2"
