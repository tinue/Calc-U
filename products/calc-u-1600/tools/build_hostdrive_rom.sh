#!/bin/sh
# Assemble the PC-1600 host-directory drive ROM (firmware/pc1600-hostdrive/)
# into PC1600-P1-B7-HOSTDRIVE.bin and its debug info PC1600-P1-B7-HOSTDRIVE.dbg.json
# next to the source. Both outputs are committed; rerun this after editing
# hostdrive.asm.
#
# cuasm (Calc-U-Asm): $CALCU_CUASM, default `cuasm` on the PATH.
set -eu

CUASM="${CALCU_CUASM:-cuasm}"
DIR="$(cd "$(dirname "$0")/../firmware/pc1600-hostdrive" && pwd)"

"$CUASM" --raw --debug -o "$DIR/PC1600-P1-B7-HOSTDRIVE.bin" "$DIR/hostdrive.asm"

size=$(wc -c < "$DIR/PC1600-P1-B7-HOSTDRIVE.bin" | tr -d ' ')
if [ "$size" -ne 16384 ]; then
    echo "error: PC1600-P1-B7-HOSTDRIVE.bin is $size bytes, expected 16384" >&2
    exit 1
fi
echo "PC1600-P1-B7-HOSTDRIVE.bin: $size bytes"
