#!/bin/sh
# Downloads the Sharp firmware ROM dumps Calc-U-1403 needs into this
# directory (products/calc-u-1403/roms/). ROMs are not in this repository
# (Sharp Corporation's copyrighted firmware); this script is how a fresh
# clone (or CI) gets a working roms/ directory, and it is the fetch list:
# names and md5 of the full set. Only the public ROM repository is fetched.
#
# Idempotent (tools/fetch_roms_common.sh): a file that is there with its md5
# is skipped.
#
# Usage: products/calc-u-1403/roms/fetch_roms.sh
#
# Writes (25 files), all from tinue/PC-1403-ROM:
#   PC1403-INTROM.bin, PC1403-BANK08.bin ... PC1403-BANK0B.bin
#     -- dumps/pc1403h/introm.bin, extrom08.bin ... extrom0b.bin: the
#        PC-1403H dumped from our own machine, the CPU's mask ROM and the
#        four banks, byte-identical to the PC-1403's.
#   PC1401-CPU.bin, PC1401-BASIC.bin
#     -- dumps/pc1401/sc61860.a08, sc613256.d30: the PC-1401's CPU and
#        BASIC ROMs, the PC-1402's too.
#   PC1421-CPU.bin, PC1421-BASIC.bin
#     -- dumps/pc1421/sc61860.a12, bas-1421.rom: the PC-1421's.
#   PC1360-CPU.bin, PC1360-BANK0.bin ... PC1360-BANK7.bin
#     -- dumps/pc1360/cpu-1360.rom, b0-1360.rom ... b7-1360.rom: the PC-1360's
#        mask ROM and the eight banks of its system ROM, ROM version 5.
#   PC1360V2-BANK0.bin ... PC1360V2-BANK5.bin, PC1360V2-BANK7.bin
#     -- dumps/pc1360v2/b0-1360.rom ...: the banks of ROM version 2 that differ
#        from version 5 (its mask ROM and bank 6 are version 5's images, so
#        they are fetched once).
#   PC1403_ROM_BASE=<url> overrides that repository's base URL (its root,
#   e.g. a file:// URL to a local checkout).
set -eu

cd "$(dirname "$0")"
. ../../../tools/fetch_roms_common.sh

mkdir -p "$ROMS_DIR"

PC1403_REPO="${PC1403_ROM_BASE:-https://raw.githubusercontent.com/tinue/PC-1403-ROM/main}"
PC1403_BASE="$PC1403_REPO/dumps/pc1403h"
fetch_if_needed "$ROMS_DIR/PC1403-INTROM.bin" ebc6b1f075881394720d70aa72043c9b "$PC1403_BASE/introm.bin"
fetch_if_needed "$ROMS_DIR/PC1403-BANK08.bin" 6d5a89e8c84af6db69266bee8ce7d66f "$PC1403_BASE/extrom08.bin"
fetch_if_needed "$ROMS_DIR/PC1403-BANK09.bin" a0f6db4f046ee08f1d2d98b60b6d0d79 "$PC1403_BASE/extrom09.bin"
fetch_if_needed "$ROMS_DIR/PC1403-BANK0A.bin" c159568f047dfb8db9c7c3ce34dc6c79 "$PC1403_BASE/extrom0a.bin"
fetch_if_needed "$ROMS_DIR/PC1403-BANK0B.bin" 2cdb5ac63c5acb01b57b750ad4a9bd25 "$PC1403_BASE/extrom0b.bin"

PC1401_BASE="$PC1403_REPO/dumps/pc1401"
fetch_if_needed "$ROMS_DIR/PC1401-CPU.bin" 7c90426e332cdd788b90eb9e34f51769 "$PC1401_BASE/sc61860.a08"
fetch_if_needed "$ROMS_DIR/PC1401-BASIC.bin" 2ab81b0c528eac2edcb74ae1265b06e2 "$PC1401_BASE/sc613256.d30"
PC1421_BASE="$PC1403_REPO/dumps/pc1421"
fetch_if_needed "$ROMS_DIR/PC1421-CPU.bin" 7e64deec6ce068a516cb88b6d883b19a "$PC1421_BASE/sc61860.a12"
fetch_if_needed "$ROMS_DIR/PC1421-BASIC.bin" bc32962825e4fce882eeeefdf3d5bced "$PC1421_BASE/bas-1421.rom"

PC1360_BASE="$PC1403_REPO/dumps/pc1360"
fetch_if_needed "$ROMS_DIR/PC1360-CPU.bin"   8caabbf24b0a8c0e12eb3349c8193665 "$PC1360_BASE/cpu-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360-BANK0.bin" 4c7099e6aec584d3be6b147fd287e0e7 "$PC1360_BASE/b0-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360-BANK1.bin" 8b6a1ec56520dda67fede66e00356540 "$PC1360_BASE/b1-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360-BANK2.bin" 9c293dbdf541b968bc75526e3496ee57 "$PC1360_BASE/b2-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360-BANK3.bin" ef24af2d80fb762e125b3509d98e0ef8 "$PC1360_BASE/b3-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360-BANK4.bin" 3dd575fe7348b52f8f917df7ad0e7075 "$PC1360_BASE/b4-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360-BANK5.bin" 2747e76f396a5112bc7443bb3881d877 "$PC1360_BASE/b5-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360-BANK6.bin" c6e7a88e8f9851e43ddbff86fcd37f4c "$PC1360_BASE/b6-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360-BANK7.bin" f77fc00bad6f519a7337ffadf4e193e7 "$PC1360_BASE/b7-1360.rom"
PC1360V2_BASE="$PC1403_REPO/dumps/pc1360v2"
fetch_if_needed "$ROMS_DIR/PC1360V2-BANK0.bin" 653d40e6e698a15b5e73c3f5f1b231fa "$PC1360V2_BASE/b0-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360V2-BANK1.bin" ae1716c6da2316383afdcbe9936f5b91 "$PC1360V2_BASE/b1-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360V2-BANK2.bin" 9d33e51c69975f92a6d9863cbc69712c "$PC1360V2_BASE/b2-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360V2-BANK3.bin" 4d0db274e775cd51119184f911c0f1bc "$PC1360V2_BASE/b3-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360V2-BANK4.bin" 2d8367f3af511abf57f8185fbf566f9b "$PC1360V2_BASE/b4-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360V2-BANK5.bin" 08391c2ebaa8b397b5920e11d9622e2e "$PC1360V2_BASE/b5-1360.rom"
fetch_if_needed "$ROMS_DIR/PC1360V2-BANK7.bin" 31c9dd3b5f2bebd75aab95659f2f329f "$PC1360V2_BASE/b7-1360.rom"

fetch_summary
