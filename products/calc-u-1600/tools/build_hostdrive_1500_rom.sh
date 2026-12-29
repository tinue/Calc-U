#!/bin/sh
# Assemble the ROM of the PC-1500 host drive module (devices/hostdrive-1500/)
# into hostdrive.bin, its debug info hostdrive.dbg.json and hostdrive_rom.inc,
# the bytes for hostdrive.cpp. All are committed; rerun this after editing
# hostdrive.asm.
#
# cuasm (Calc-U-Asm): $CALCU_CUASM, default `cuasm` on the PATH.
set -eu

CUASM="${CALCU_CUASM:-cuasm}"
DIR="$(cd "$(dirname "$0")/../devices/hostdrive-1500" && pwd)"

"$CUASM" --raw --debug -o "$DIR/hostdrive.bin" "$DIR/hostdrive.asm"

size=$(wc -c < "$DIR/hostdrive.bin" | tr -d ' ')
if [ "$size" -ne 6144 ]; then
    echo "error: hostdrive.bin is $size bytes, expected 6144" >&2
    exit 1
fi
od -An -v -tx1 "$DIR/hostdrive.bin" | sed -e 's/ *\([0-9a-f][0-9a-f]\)/0x\1,/g' > "$DIR/hostdrive_rom.inc"
echo "hostdrive.bin: $size bytes"
