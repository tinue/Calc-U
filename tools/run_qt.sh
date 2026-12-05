#!/usr/bin/env bash
# Builds a product's Qt6 app (Release, Ninja) from the root CMake project
# into build/app-<n>, only that product on (configured the first time
# only), the app's target alone (no test programs), and starts it: on
# macOS the .app through `open`, else the binary. First it fetches what the
# build needs and a clone does not hold, each script skipping what is
# already there: the product's ROMs and, off macOS (which links the
# committed library), libsharpdx for Calc-U-1600 and Calc-U-1403.
# The local development build; the release packages come from CI
# (docs/Building.md).
#
#   tools/run_qt.sh 59 [args]      # build and start; args go to the app (a preset)
#   tools/run_qt.sh 1600 --build   # build only
#   tools/run_qt.sh 1403 --app-dir # print the directory holding the built app
#   tools/run_qt.sh 59 --clean [--build | args]
#                                  # rebuild from scratch, to see every
#                                  # compiler warning again
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
case "${1:-}" in
  59|calc-u-59) N=59 ;;
  1600|calc-u-1600) N=1600 ;;
  1403|calc-u-1403) N=1403 ;;
  *) echo "usage: tools/run_qt.sh 59|1600|1403 [--app-dir | [--clean] [--build | <app args>...]]" >&2; exit 2 ;;
esac
PRODUCTS=()
for p in 59 1600 1403; do
  if [[ $p == "$N" ]]; then PRODUCTS+=("-DCALCU_PRODUCT_$p=ON"); else PRODUCTS+=("-DCALCU_PRODUCT_$p=OFF"); fi
done
shift
CLEAN=()
if [[ "${1:-}" == "--clean" ]]; then CLEAN=(--clean-first); shift; fi
TREE="$ROOT/build/app-$N"
APP_DIR="$TREE/products/calc-u-$N/frontends/qt6"
APP="Calc-U-$N"

if [[ "${1:-}" == "--app-dir" ]]; then echo "$APP_DIR"; exit 0; fi
# Before configuring: the app's CMake collects the ROM files by name.
"$ROOT/products/calc-u-$N/roms/fetch_roms.sh"
if [[ $N != 59 && "$(uname -s)" != "Darwin" ]]; then
  "$ROOT/tools/sharpdx/fetch.sh"
fi
if [[ ! -f "$TREE/build.ninja" ]]; then
  cmake -S "$ROOT" -B "$TREE" -G Ninja -DCMAKE_BUILD_TYPE=Release "${PRODUCTS[@]}"
fi
cmake --build "$TREE" --target "CalcU${N}Qt" ${CLEAN[@]+"${CLEAN[@]}"}
if [[ "${1:-}" == "--build" ]]; then exit 0; fi

if [[ "$(uname -s)" == "Darwin" ]]; then
  open "$APP_DIR/$APP.app" --args "$@"
  # `open` returns once launchd has the app; a terminal closed right after
  # could otherwise warn that the session ended before its child finished.
  sleep 2
else
  exec "$APP_DIR/$APP" "$@"
fi
