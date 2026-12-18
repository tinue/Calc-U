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
#   tools/run_qt.sh 1600 --local [--build | args]
#                                  # with the local libsharpdx of
#                                  # tools/sharpdx/refresh.sh --local, in
#                                  # build/local-<n> (ReleaseIt's
#                                  # `release train --local`); not for a release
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
LOCAL=()
TREE="$ROOT/build/app-$N"
if [[ "${1:-}" == "--local" ]]; then
  [[ $N != 59 ]] || { echo "run_qt.sh: Calc-U-59 has no libsharpdx to take locally" >&2; exit 2; }
  [[ -f "$ROOT/build/sharpdx-local/include/sharpdx/sharpdx.h" ]] ||
    { echo "run_qt.sh: no local libsharpdx; run tools/sharpdx/refresh.sh --local <sde checkout> first" >&2; exit 1; }
  LOCAL=("-DCALCU_SHARPDX_DIR=$ROOT/build/sharpdx-local")
  TREE="$ROOT/build/local-$N"
  shift
fi
CLEAN=()
if [[ "${1:-}" == "--clean" ]]; then CLEAN=(--clean-first); shift; fi
APP_DIR="$TREE/products/calc-u-$N/frontends/qt6"
APP="Calc-U-$N"

if [[ "${1:-}" == "--app-dir" ]]; then echo "$APP_DIR"; exit 0; fi
# Before configuring: the app's CMake collects the ROM files by name.
"$ROOT/products/calc-u-$N/roms/fetch_roms.sh"
if [[ $N != 59 && "$(uname -s)" != "Darwin" && ${#LOCAL[@]} -eq 0 ]]; then
  "$ROOT/tools/sharpdx/fetch.sh"
fi
if [[ ! -f "$TREE/build.ninja" ]]; then
  cmake -S "$ROOT" -B "$TREE" -G Ninja -DCMAKE_BUILD_TYPE=Release "${PRODUCTS[@]}" ${LOCAL[@]+"${LOCAL[@]}"}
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
