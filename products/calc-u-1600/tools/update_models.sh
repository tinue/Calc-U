#!/bin/sh
# update_models.sh: after a change of a model's row, everything written from it, in the order in which one needs the other:
#   1. the faceplate art and layouts of the models named (sc61860/faceplate/build.sh; none named: left out)
#   2. the build of the test tree build/groups
#   3. models.json, from the rows
#   4. the lists that cannot read C++ (tools/gen_models.py) and what a model lacks in the lists kept by hand
#   5. the help's settings keys, and the help's check
# Usage: products/calc-u-1600/tools/update_models.sh [MODEL...]
# A new model of the desktop or Web app needs 1 (PC-1475), a changed row none. The build tree: CALCU_BUILD_DIR.
set -eu
PRODUCT=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$PRODUCT/../.." && pwd)
BUILD=${CALCU_BUILD_DIR:-$ROOT/build/groups}
cd "$PRODUCT"
[ -f "$BUILD/CMakeCache.txt" ] || { echo "no build tree in $BUILD (docs/Building.md)" >&2; exit 1; }
[ $# -eq 0 ] || sc61860/faceplate/build.sh "$@"
cmake --build "$BUILD" --target CalcU1600CoreTests CalcU1600HelpTests
CALCU1600_MODELS_JSON=1 "$BUILD/products/calc-u-1600/CalcU1600CoreTests" models_json
lacking=0
python3 -B tools/gen_models.py || lacking=1
CALCU1600_HELP_KEYS=1 "$BUILD/products/calc-u-1600/CalcU1600HelpTests"
"$ROOT/tools/help" check calc-u-1600
[ "$lacking" -eq 0 ] || { echo "a list kept by hand lacks an entry, named above" >&2; exit 1; }
