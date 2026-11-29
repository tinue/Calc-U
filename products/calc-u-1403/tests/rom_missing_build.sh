#!/bin/sh
# A build of the product with one ROM file taken away. The ROM folder is
# copied without one file (default PC1403-BANK0B.bin; another as $1), the
# web client's dist/ is built from it, and it starts without the PC-1403H's
# files: the page shows the lookup's text naming the file and no calculator
# (Playwright, frontends/web/tests/rom-missing.spec.js). The build itself
# succeeds: a missing ROM is found when the calculator starts, not when it
# is built. Run from anywhere (CTest CalcU1403RomMissingBuild, Longer);
# needs emcmake, node and Playwright.
set -eu
cd "$(dirname "$0")/.."
MISSING="${1:-PC1403-BANK0B.bin}"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

mkdir "$TMP/roms"
for f in roms/*.bin; do cp "$f" "$TMP/roms/"; done
[ -f "$TMP/roms/$MISSING" ] || { echo "no ROM file $MISSING in roms/" >&2; exit 2; }
rm "$TMP/roms/$MISSING"
echo "rom_missing_build: roms/ without $MISSING"

# The web client, built from that folder into its own dist/.
CALCU1403_ROMS_DIR="$TMP/roms" CALCU_WEB_DIST="$TMP/dist" frontends/web/build.sh >/dev/null
[ ! -e "$TMP/dist/bundle/$MISSING" ] || { echo "FAIL: dist/ has $MISSING" >&2; exit 1; }
CALCU_WEB_DIST="$TMP/dist" CALCU1403_ROM_TAKEN_AWAY="$MISSING" \
  frontends/web/run-tests.sh tests/rom-missing.spec.js -g "taken_away" --project root
echo "rom_missing_build: web names $MISSING: ok"
