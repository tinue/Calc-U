#!/bin/sh
# The CTest CalcU1600Sc61860TraceReader: the harness writes a short PC-1403H trace
# through the library's trace session, and sc61860/tools/read_trace.py reads it:
# --check parses it whole, --json shows the header, the session's start,
# the instructions and the end. Run from products/calc-u-1600 with CALCU set
# to the harness program.
set -eu
: "${CALCU:?CALCU must name the calcu program}"
[ -f roms/PC1403-INTROM.bin ] || { echo "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)"; exit 77; }
out=$(mktemp -d "${TMPDIR:-/tmp}/calcu1403-read-trace.XXXXXX")
trap 'rm -rf "$out"' EXIT
"$CALCU" --product c1403 --output-folder "$out" trace t.bin then wait 300ms then trace off >/dev/null
python3 -I -B sc61860/tools/read_trace.py --check "$out/t.bin"
python3 -I -B sc61860/tools/read_trace.py --json "$out/t.bin" > "$out/t.json"
for record in header start instruction end; do
    grep -q "\"record\": \"$record\"" "$out/t.json" || { echo "no $record record in the trace" >&2; exit 1; }
done
python3 -I -B sc61860/tools/read_trace.py "$out/t.bin" > "$out/t.txt"
echo "read_trace.py read $(grep -c . "$out/t.txt") lines of a PC-1403H trace"
