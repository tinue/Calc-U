#!/bin/sh
# Downloads the Sharp firmware ROM dumps Calc-U-1600 needs into this
# directory (products/calc-u-1600/roms/), from the ROM repositories (see
# README.md here for provenance detail on each file). ROMs are not in this
# repository (Sharp Corporation's copyrighted firmware) -- so this
# script is how a fresh clone (or CI) gets a working roms/ directory before
# building. It is also the fetch list: names and md5 of the full set.
#
# Idempotent (tools/fetch_roms_common.sh, the repository's download and
# md5 check both products share): a file that is there with its md5 is
# skipped.
#
# Usage: products/calc-u-1600/roms/fetch_roms.sh
#
# Writes (50 files, into this directory):
#   PC-1500_A01.ROM, PC-1500_A03.ROM, PC-1500_A04.ROM
#     -- from tinue/PC-1500-ROM (dumps/a01/PC-1500-A01.BIN, ...; originally
#        Jeff-Birt/Sharp_PC-1500_ROM_Disassembly, Original_ROMs/)
#   PC1600-*-new.bin, PC1600-*-old.bin (6 + 6 files), plus the two
#   CE-1600P pages per version PC1600-P1-B4-CE1600P-{new,old}.bin and
#   PC1600-P1-B5-CE1600P-OR-F-{new,old}.bin
#     -- from tinue/PC-1600-ROM (dumps/new, dumps/old, dumps/ce1600p/new,
#        dumps/ce1600p/old; uppercase .BIN upstream, renamed lowercase .bin
#        with a -new/-old suffix here)
#   PC1600_ROM_BASE=<url> overrides that repo's base URL (its root, e.g. a
#   file:// URL to a local checkout).
#   CE-158.ROM
#     -- from tinue/PC-1500-ROM (dumps/ce158/CE-158-LOW.BIN + CE-158-HIGH.BIN,
#        joined; originally Jeff-Birt/Sharp_CE-158)
#   CE-150.ROM
#     -- from tinue/PC-1500-ROM (dumps/ce150/CE-150.BIN)
#   CE-502B.module.yaml
#     -- from tinue/PC-1500-ROM (modules/CE-502B.card.yaml): the CE-502B
#        module definition with its ROM bytes
#   PC1500_ROM_BASE=<url> overrides that repo's base URL (its root, e.g. a
#   file:// URL to a local checkout).
#   The PC-1403H's and its kin's, all from tinue/PC-1403-ROM:
#   PC1403-INTROM.bin, PC1403-BANK08.bin ... PC1403-BANK0B.bin
#     -- dumps/pc1403h/introm.bin, extrom08.bin ... extrom0b.bin: the
#        PC-1403H dumped from our own machine, the CPU's mask ROM and the
#        four banks, byte-identical to the PC-1403's.
#   PC1401-CPU.bin, PC1401-BASIC.bin
#     -- dumps/pc1401/sc61860.a08, sc613256.d30: the PC-1401's CPU and
#        BASIC ROMs, the PC-1402's too.
#   PC1421-CPU.bin, PC1421-BASIC.bin
#     -- dumps/pc1421/sc61860.a12, bas-1421.rom: the PC-1421's.
#   PC1261-CPU.bin, PC1261-BASIC.bin
#     -- dumps/pc1261/cpu-1261.rom, bas-1261.rom: the PC-1261's, validated on
#        a real one.
#   PC1460-INTROM.bin, PC1460-BANK00.bin ... PC1460-BANK03.bin
#     -- dumps/pc1460/introm.bin, extrom00.bin ... extrom03.bin: the PC-1460's
#        mask ROM and its four banks.
#   PC1360-CPU.bin, PC1360-BANK0.bin ... PC1360-BANK7.bin
#     -- dumps/pc1360/cpu-1360.rom, b0-1360.rom ... b7-1360.rom: the PC-1360's
#        mask ROM and the eight banks of its system ROM, ROM version 5.
#   PC1360V2-BANK0.bin ... PC1360V2-BANK5.bin, PC1360V2-BANK7.bin
#     -- dumps/pc1360v2/b0-1360.rom ...: the banks of ROM version 2 that differ
#        from version 5 (its mask ROM and bank 6 are version 5's images, so
#        they are fetched once).
#   PC1475-CPU.bin, PC1475-BANK0.bin ... PC1475-BANK7.bin
#     -- dumps/pc1475/cpu-1475.rom, b0-1475.rom ... b7-1475.rom: the PC-1475's
#        mask ROM and the eight banks of its system ROM.
#   PC1350-CPU.bin, PC1350-BASIC.bin
#     -- dumps/pc1350/cpu-1350.rom, bas-1350.rom: the PC-1350's, ROM version 1.
#   PC1350V0-BASIC.bin
#     -- dumps/pc1350v0/bas-1350.rom: the BASIC ROM of version 0 (its mask ROM
#        is version 1's).
#   PC1403_ROM_BASE=<url> overrides that repository's base URL (its root,
#   e.g. a file:// URL to a local checkout).
set -eu

cd "$(dirname "$0")"
. ../../../tools/fetch_roms_common.sh

mkdir -p "$ROMS_DIR"

# ---- PC-1500 and its peripherals (tinue/PC-1500-ROM) -- one directory per
# unit under dumps/: a01/, a03/, a04/ (system ROM revisions), ce150/, ce158/
# (the CE-158's two 8 KB banks as separate files, joined here); module
# definitions under modules/. ----
PC1500_REPO="${PC1500_ROM_BASE:-https://raw.githubusercontent.com/tinue/PC-1500-ROM/main}"
PC1500_BASE="$PC1500_REPO/dumps"
fetch_if_needed "$ROMS_DIR/PC-1500_A01.ROM" fbc55a9a8743e619b7709721ff5bcbff "$PC1500_BASE/a01/PC-1500-A01.BIN"
fetch_if_needed "$ROMS_DIR/PC-1500_A03.ROM" 4bcf78a6d3d32e2a0349eb2d28987b8d "$PC1500_BASE/a03/PC-1500-A03.BIN"
fetch_if_needed "$ROMS_DIR/PC-1500_A04.ROM" 8ebec8b0ef358645df14807c31df7d06 "$PC1500_BASE/a04/PC-1500-A04.BIN"
fetch_if_needed "$ROMS_DIR/CE-150.ROM" eb9aa5156c6849890b137799efc50a4b "$PC1500_BASE/ce150/CE-150.BIN"
fetch_if_needed "$ROMS_DIR/CE-158.ROM" aa952878fb29da4844791d95185649ca \
  "$PC1500_BASE/ce158/CE-158-LOW.BIN" "$PC1500_BASE/ce158/CE-158-HIGH.BIN"
fetch_if_needed "$ROMS_DIR/CE-502B.module.yaml" 7c7af4b7adab69b5e75297bc1c3d7279 "$PC1500_REPO/modules/CE-502B.card.yaml"

# ---- PC-1600 (tinue/PC-1600-ROM) -- upstream files are uppercase .BIN in
# dumps/new/ (current ROM), dumps/old/ (older ROM) and dumps/ce1600p/{new,old}/
# (CE-1600P). Renamed lowercase .bin here (the names the catalogue looks for)
# and every ROM gets a -new/-old suffix so both versions live
# side by side in the flat roms/ directory. ----
PC1600_BASE="${PC1600_ROM_BASE:-https://raw.githubusercontent.com/tinue/PC-1600-ROM/main}/dumps"

# fetch_pc1600_calc VERSION BASENAME MD5
fetch_pc1600_calc() {
  fetch_if_needed "$ROMS_DIR/$2-$1.bin" "$3" "$PC1600_BASE/$1/$2.BIN"
}

# New ROM (PEEK #(0,&7FFF) = 4 or 5)
fetch_pc1600_calc new PC1600-LH5803-C000-FFFF 56168830b46d637b08529a74609bee3f
fetch_pc1600_calc new PC1600-P0-B0             404bf6f2df489e09649167078acd9a25
fetch_pc1600_calc new PC1600-P1-B0             bddbb8bbf0b2bd2d95038f67b8d002ac
fetch_pc1600_calc new PC1600-P1-B3             6f6e1a9d46db7dc91d4322c93583ac81
fetch_pc1600_calc new PC1600-P1-B3B            2483319acf35da4e848e59ab954abf46
fetch_pc1600_calc new PC1600-P2-B6             86cb9036da284de2b04c7946d140a9fd

# Old ROM (PEEK #(0,&7FFF) = 130)
fetch_pc1600_calc old PC1600-LH5803-C000-FFFF 6005b6420bd5e191e81a1562f3242ec9
fetch_pc1600_calc old PC1600-P0-B0             5afcc22134e106bfd63b899febe9df7c
fetch_pc1600_calc old PC1600-P1-B0             3bcb6b178f5967c7c8e32afe560a3e75
fetch_pc1600_calc old PC1600-P1-B3             ded92d8280f8f83ce3498fb9cbfb9b3d
fetch_pc1600_calc old PC1600-P1-B3B            2e8e075cac8f9696c5e833ceef130a4f
fetch_pc1600_calc old PC1600-P2-B6             2c977fdd8c924c1492a2c23f67a20f23

# CE-1600P ROMs (the two pages B4/B5 travel together; version independent of
# the calculator ROM's). New = PEEK #(5,&7FFE) 5 / 18, old = 4 / 16.
# fetch_ce1600p VERSION BASENAME MD5
fetch_ce1600p() {
  fetch_if_needed "$ROMS_DIR/$2-$1.bin" "$3" "$PC1600_BASE/ce1600p/$1/$2.BIN"
}
fetch_ce1600p new PC1600-P1-B4-CE1600P       05548a8dda3e572d50d4bd281a650ea8
fetch_ce1600p new PC1600-P1-B5-CE1600P-OR-F  a675c6dbdf7dc4c10e8d96891e196f8f
fetch_ce1600p old PC1600-P1-B4-CE1600P       df41b050acbc29c83214cbaaf29bee91
fetch_ce1600p old PC1600-P1-B5-CE1600P-OR-F  33f3ef7207eac06587cc4c6d70c6cbd0

# ---- the SC61860 models (tinue/PC-1403-ROM)
# -- one directory per machine under dumps/. ----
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
PC1261_BASE="$PC1403_REPO/dumps/pc1261"
fetch_if_needed "$ROMS_DIR/PC1261-CPU.bin" 52d34db633c222fc5cd692c816f0b1c8 "$PC1261_BASE/cpu-1261.rom"
fetch_if_needed "$ROMS_DIR/PC1261-BASIC.bin" b540f44a543f2f37b1cec909b6ba8f4d "$PC1261_BASE/bas-1261.rom"

PC1460_BASE="$PC1403_REPO/dumps/pc1460"
fetch_if_needed "$ROMS_DIR/PC1460-INTROM.bin" 820e33cbbd84d2b0d97cdf1b1300ff79 "$PC1460_BASE/introm.bin"
fetch_if_needed "$ROMS_DIR/PC1460-BANK00.bin" 6da8f3efc6c5d30a97aac54839e92c3b "$PC1460_BASE/extrom00.bin"
fetch_if_needed "$ROMS_DIR/PC1460-BANK01.bin" 56fe3ee2c96ec0b19038e15e4787cf91 "$PC1460_BASE/extrom01.bin"
fetch_if_needed "$ROMS_DIR/PC1460-BANK02.bin" da8602a1f93aaf6b58d4ba0473a2c242 "$PC1460_BASE/extrom02.bin"
fetch_if_needed "$ROMS_DIR/PC1460-BANK03.bin" 2093aa1074b8469526be1f4f61fccdb3 "$PC1460_BASE/extrom03.bin"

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

PC1475_BASE="$PC1403_REPO/dumps/pc1475"
fetch_if_needed "$ROMS_DIR/PC1475-CPU.bin"   a414496aac5ffb97100a790fd55cecff "$PC1475_BASE/cpu-1475.rom"
fetch_if_needed "$ROMS_DIR/PC1475-BANK0.bin" 218c87934a8af4d102866179c53b3d9b "$PC1475_BASE/b0-1475.rom"
fetch_if_needed "$ROMS_DIR/PC1475-BANK1.bin" ad6f07f3b06bae56f4d169ef4eb9d3e9 "$PC1475_BASE/b1-1475.rom"
fetch_if_needed "$ROMS_DIR/PC1475-BANK2.bin" 55ab5f14df40121bf2defa386099e081 "$PC1475_BASE/b2-1475.rom"
fetch_if_needed "$ROMS_DIR/PC1475-BANK3.bin" 03ef4275df220a7af3e3780e204b2dee "$PC1475_BASE/b3-1475.rom"
fetch_if_needed "$ROMS_DIR/PC1475-BANK4.bin" 81570f174e218851947935abb2cbfbfd "$PC1475_BASE/b4-1475.rom"
fetch_if_needed "$ROMS_DIR/PC1475-BANK5.bin" 92bfba56fc29f506ceaf6b867d4674c1 "$PC1475_BASE/b5-1475.rom"
fetch_if_needed "$ROMS_DIR/PC1475-BANK6.bin" 9d7a60bed0e5a90a17b7510862ef6d73 "$PC1475_BASE/b6-1475.rom"
fetch_if_needed "$ROMS_DIR/PC1475-BANK7.bin" 4302504c030ed669879027018d2fb804 "$PC1475_BASE/b7-1475.rom"

PC1350_BASE="$PC1403_REPO/dumps/pc1350"
fetch_if_needed "$ROMS_DIR/PC1350-CPU.bin"   720d02aaf0c39aa36688b8b776a3f009 "$PC1350_BASE/cpu-1350.rom"
fetch_if_needed "$ROMS_DIR/PC1350-BASIC.bin" e437932e0c21245acc7d388dd2cbcf1e "$PC1350_BASE/bas-1350.rom"
fetch_if_needed "$ROMS_DIR/PC1350V0-BASIC.bin" f2a908225a327ca7619eb91c04d1fe7a "$PC1403_REPO/dumps/pc1350v0/bas-1350.rom"

fetch_summary
