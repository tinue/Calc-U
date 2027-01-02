#!/bin/sh
# Downloads the TI-58/59/58C ROM dumps and the Solid State ROM module files
# Calc-U-59 needs into this directory (products/calc-u-59/roms/), from the TI
# ROM repository tinue/TI-59-ROM (see README.md here). ROMs are not in this
# repository (Texas Instruments' copyrighted firmware) -- so this
# script is how a fresh clone (or CI) gets a working roms/ directory before
# building. It is also the fetch list: names and md5 of the full set.
#
# Idempotent (tools/fetch_roms_common.sh, the repository's download and
# md5 check both products share): a file that is there with its md5 is
# skipped.
#
# Usage: products/calc-u-59/roms/fetch_roms.sh
#
# Writes the 24 files of the full set, all directly into this directory
# (no subfolders):
#   TMC0582.txt, TMC0583.txt, TMC0571B.txt, TMC0582-CONST-K.txt,
#   TMC0583-CONST-K.txt
#     -- TI-58 / TI-59, from dumps/ti59/ (Datamath "ROM Recorder" text)
#   CD2400.txt, CD2401.txt, TMC0573.txt, CD2400-CONST-K.txt,
#   CD2401-CONST-K.txt
#     -- TI-58C, from dumps/ti58c/
#   ML.rom.yaml ... RP.rom.yaml (14 files)
#     -- the Solid State ROM modules, from modules/ (docs/formats/modules.md
#        §2: ROM bytes and cue cards in one file)
#
#   TI59_ROM_BASE=<url> overrides the repository's base URL (its root, e.g.
#   a file:// URL to a local checkout).
set -eu

cd "$(dirname "$0")"
. ../../../tools/fetch_roms_common.sh

TI59_BASE="${TI59_ROM_BASE:-https://raw.githubusercontent.com/tinue/TI-59-ROM/main}"

# ---- TI-58 / TI-59 calculator ROM (dumps/ti59/) ----
fetch_if_needed "$ROMS_DIR/TMC0582.txt"         c1cb6d40e063aae1ba7b851b11b1c18a "$TI59_BASE/dumps/ti59/TMC0582.txt"
fetch_if_needed "$ROMS_DIR/TMC0583.txt"         2341a8e484c31ff24a16e70c14c1b3a3 "$TI59_BASE/dumps/ti59/TMC0583.txt"
fetch_if_needed "$ROMS_DIR/TMC0571B.txt"        599050d2b1c1900e64b56c089338d32e "$TI59_BASE/dumps/ti59/TMC0571B.txt"
fetch_if_needed "$ROMS_DIR/TMC0582-CONST-K.txt" bf4fb6005177ffdec8f8ceee7e7e16d6 "$TI59_BASE/dumps/ti59/TMC0582-CONST-K.txt"
fetch_if_needed "$ROMS_DIR/TMC0583-CONST-K.txt" 81724f14b2827410650f032ef352b1aa "$TI59_BASE/dumps/ti59/TMC0583-CONST-K.txt"

# ---- TI-58C calculator ROM (dumps/ti58c/) ----
fetch_if_needed "$ROMS_DIR/CD2400.txt"          638c4d0c8359e00cf1f600884f43b789 "$TI59_BASE/dumps/ti58c/CD2400.txt"
fetch_if_needed "$ROMS_DIR/CD2401.txt"          3b0ec122cd34b214477780fd405ffdd8 "$TI59_BASE/dumps/ti58c/CD2401.txt"
fetch_if_needed "$ROMS_DIR/TMC0573.txt"         6c0cb7db542f3b74a28613ff4ed14bce "$TI59_BASE/dumps/ti58c/TMC0573.txt"
fetch_if_needed "$ROMS_DIR/CD2400-CONST-K.txt"  dbaee54fe0f478c7659d17bff4b790d4 "$TI59_BASE/dumps/ti58c/CD2400-CONST-K.txt"
fetch_if_needed "$ROMS_DIR/CD2401-CONST-K.txt"  ac81d5b45c736a0f45c3835f0d977b87 "$TI59_BASE/dumps/ti58c/CD2401-CONST-K.txt"

# ---- Solid State ROM modules (modules/) ----
# fetch_module ID MD5
fetch_module() {
  fetch_if_needed "$ROMS_DIR/$1.rom.yaml" "$2" "$TI59_BASE/modules/$1.rom.yaml"
}
fetch_module ML 95f86c0a575f8c3b55b653fb0103caae
fetch_module ST 40af2b3a19920d5860bd69ff2fecbfb4
fetch_module RE bb5231366b44f311d836481719a638ff
fetch_module SY 0d7dc45ab7b9e4f6cba2d55450754b7c
fetch_module NG 44d7732bac0e070052e2faa83b1d8382
fetch_module AV 4505c252b6b8fce5f2a13335177871c4
fetch_module LE 1073a215908b991af2889a6ee2e04f8e
fetch_module SA 65bb99dbae85a6e2c926b7d811dfe0ab
fetch_module BD c4ab49b635ace328788b9626b1b512f5
fetch_module MU 6c36a8686adb2e711566a1cdcc79e432
fetch_module EE 3a0720da6ebe2a516629bbaf1e1e1f0a
fetch_module SE 172ea615500553dc6fa03bec3e73b042
fetch_module AG 4903315a721f4ff41e60b40abbaeb284
fetch_module RP 990cbcfbc7e7ca85e1cbdf9a754dc849

fetch_summary
