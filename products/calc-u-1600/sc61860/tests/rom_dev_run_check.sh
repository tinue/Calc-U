#!/bin/sh
# The CTest CalcU1600Sc61860RomDevRun: the example ROM-Dev pass
# (examples/pc1403/rom-dev/all-reset.sh) runs through the harness, and
# sc61860/tools/read_trace.py checks its three outputs (--check) and reads what
# ALL RESET is known to do: code in bank 0A, the BASIC pointers FF01-FF04
# written (marks), by 41CA, 41FD and 45AA in bank 0A (watch log). Run from
# products/calc-u-1600 with CALCU set to the harness program.
set -eu
: "${CALCU:?CALCU must name the calcu program}"
[ -f roms/PC1403-INTROM.bin ] || { echo "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)"; exit 77; }
out=$(mktemp -d "${TMPDIR:-/tmp}/calcu1403-rom-dev.XXXXXX")
trap 'rm -rf "$out"' EXIT
export CALCU
sh examples/pc1403/rom-dev/all-reset.sh "$out" >/dev/null
read_trace() { python3 -I -B sc61860/tools/read_trace.py "$@"; }
fail() { echo "$1" >&2; exit 1; }
read_trace --check "$out/all-reset.trace"
read_trace --coverage --check "$out/all-reset.cov"
read_trace --watch-log --check "$out/all-reset.watch"

read_trace "$out/all-reset.trace" > "$out/trace.txt"
grep -q '^ *[0-9]* 0A:41FD ' "$out/trace.txt" || fail "the trace has no instruction at 0A:41FD"

read_trace --coverage "$out/all-reset.cov" > "$out/cov.txt"
grep -Eq '^SC61860 memory 0A:4262  exec +[1-9]' "$out/cov.txt" || fail "the coverage has no exec at 0A:4262 (ALL RESET)"
grep -Eq '^SC61860 memory +FF01  exec +[0-9]+  read +[0-9]+  write +[1-9]' "$out/cov.txt" \
    || fail "the coverage has no write mark at FF01"
read_trace --coverage --summary "$out/all-reset.cov" > "$out/summary.txt"
grep -q '^SC61860 PC1403-BANK0A ' "$out/summary.txt" || fail "the summary has no run in PC1403-BANK0A"
grep -q '^SC61860 PC1403-INTROM 0000-' "$out/summary.txt" || fail "the summary has no run from 0000 in PC1403-INTROM"

read_trace --watch-log "$out/all-reset.watch" > "$out/watch.txt"
for pc in 41CA 41FD 45AA; do
    grep -Eq "^ *[0-9]+ 0A:$pc  SC61860 memory FF0[1-4] w " "$out/watch.txt" || fail "the watch log has no write by 0A:$pc"
done
grep -q ' 0A:41FD  SC61860 memory FF02 w 80$' "$out/watch.txt" || fail "41FD did not write 80 to FF02 (BAS_START 8030)"

# --check refuses a wrong header and a malformed line.
refuses() { if read_trace "$@" 2>/dev/null; then fail "read_trace.py $* took a bad file"; fi; }
sed '1s/ 1 / 2 /' "$out/all-reset.cov" > "$out/bad.cov"; refuses --coverage --check "$out/bad.cov"
sed '2s/ 0x/ x/' "$out/all-reset.cov" > "$out/bad.cov"; refuses --coverage --check "$out/bad.cov"
sed '1s/.*/calcu-watch-log 2/' "$out/all-reset.watch" > "$out/bad.watch"; refuses --watch-log --check "$out/bad.watch"
sed '2s/ w / x /' "$out/all-reset.watch" > "$out/bad.watch"; refuses --watch-log --check "$out/bad.watch"
refuses --coverage --check "$out/all-reset.watch"
echo "the ROM-Dev pass wrote $(grep -c . "$out/trace.txt") trace lines, $(grep -c . "$out/cov.txt") coverage lines, $(grep -c . "$out/watch.txt") watch-log lines"
