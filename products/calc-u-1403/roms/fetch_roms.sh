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
# Writes (9 files), all from tinue/PC-1403-ROM:
#   PC1403-INTROM.bin, PC1403-BANK08.bin ... PC1403-BANK0B.bin
#     -- dumps/pc1403h/introm.bin, extrom08.bin ... extrom0b.bin: the
#        PC-1403H dumped from our own machine, the CPU's mask ROM and the
#        four banks, byte-identical to the PC-1403's.
#   PC1401-CPU.bin, PC1401-BASIC.bin
#     -- dumps/pc1401/sc61860.a08, sc613256.d30: the PC-1401's CPU and
#        BASIC ROMs, the PC-1402's too.
#   PC1421-CPU.bin, PC1421-BASIC.bin
#     -- dumps/pc1421/sc61860.a12, bas-1421.rom: the PC-1421's.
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

fetch_summary
