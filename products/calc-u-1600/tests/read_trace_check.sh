#!/bin/sh
# The CTest CalcU1600TraceReader: the harness writes a short PC-1600 trace through the library's trace session,
# and tools/read_trace.py -- a script, unchanged -- reads it: both CPUs'
# records, the session's start and end. A program in RAM then switches
# page B to its banks 3a, 3b and 0 and page C to Slot 2's bank 2 with
# vertical bank 5, jumping into the page after each switch: the reader
# names each PC there with its bank. A version 3 copy of that trace (the
# frames without their bank selects) is still read, its PCs without a bank.
# Run from products/calc-u-1600 with CALCU set to the harness program.
set -eu
: "${CALCU:?CALCU must name the calcu program}"
out=$(mktemp -d "${TMPDIR:-/tmp}/calcu1600-read-trace.XXXXXX")
trap 'rm -rf "$out"' EXIT
"$CALCU" --product c1600 --output-folder "$out" model PC-1600 then trace t.bin then wait 300ms then trace off >/dev/null
python3 -I -B tools/read_trace.py "$out/t.bin" > "$out/t.txt"
grep -q "SESSION START" "$out/t.txt" || { echo "no SESSION START in the trace" >&2; exit 1; }
grep -q "SESSION END" "$out/t.txt" || { echo "no SESSION END in the trace" >&2; exit 1; }
echo "read_trace.py read $(grep -c . "$out/t.txt") lines of a PC-1600 trace"

# The idle ROM waits halted: the program starts from its interrupt's
# return, at the breakpoint after its DI.
[ -f roms/PC1600-P1-B3B-new.bin ] || { echo "the PC-1600 ROMs are not in roms/ (roms/fetch_roms.sh)"; exit 77; }
"$CALCU" --product c1600 --output-folder "$out" model PC-1600 then wait 2s then pause \
    then poke SC7852 memory 0xD000 \
        0xF3 0x3E 0x06 0xD3 0x31 0x3E 0x05 0xD3 0x3D 0xC3 0x00 0x40 \
        0x3E 0x06 0xD3 0x31 0x3E 0x01 0xD3 0x3D 0xC3 0x00 0x40 \
        0x3E 0x00 0xD3 0x31 0xC3 0x00 0x40 \
        0x3E 0x20 0xD3 0x31 0x3E 0x05 0xD3 0x28 0xC3 0x00 0x80 \
    then set-register SC7852 PC 0xD000 then break SC7852 0xD001 then resume then wait 1s then break off \
    then trace banks.bin then step 6 \
    then set-register SC7852 PC 0xD00C then step 6 \
    then set-register SC7852 PC 0xD017 then step 4 \
    then set-register SC7852 PC 0xD01E then step 6 \
    then trace off >/dev/null
python3 -I -B tools/read_trace.py "$out/banks.bin" > "$out/banks.txt"
for pc in "PC=  3a:4000 " "PC=  3b:4000 " "PC=   0:4000 " "PC=2/05:8000 " "PC=   0:D001 "; do
    grep -q "$pc" "$out/banks.txt" || { echo "no '$pc' in the trace of the bank switches" >&2; exit 1; }
done
# Version 3: the header's version 3, each Z-80 frame without its last 3 bytes.
python3 -I -B - "$out/banks.bin" "$out/v3.bin" <<'EOF'
import struct, sys
data = open(sys.argv[1], 'rb').read()
out = bytearray(data[:16])
struct.pack_into('<H', out, 4, 3)
i = 16
while i < len(data):
    kind, length = struct.unpack_from('<BH', data, i)
    payload = data[i + 3:i + 3 + length]
    if kind == 0x04:
        payload = payload[:29]
    out += struct.pack('<BH', kind, len(payload)) + payload
    i += 3 + length
open(sys.argv[2], 'wb').write(out)
EOF
python3 -I -B tools/read_trace.py "$out/v3.bin" > "$out/v3.txt"
grep -q "PC=     4000 " "$out/v3.txt" || { echo "no bank-less PC in the version 3 trace" >&2; exit 1; }
if grep -q "3a:4000" "$out/v3.txt"; then echo "a bank in the version 3 trace" >&2; exit 1; fi
echo "read_trace.py named the banks of $(grep -c '\[SC7852\]' "$out/banks.txt") SC7852 frames, and read them as version 3"
