# ROM assets — provenance

ROMs are not in this repository (see `.gitignore`) — they're
Sharp Corporation's copyrighted firmware. Run
[`fetch_roms.sh`](fetch_roms.sh) to (re)download every file (the full set the app looks up at its start) with a known
public source into this directory before building; it verifies each against
the md5 listed in the script.

| File | Source | Model / role | Confidence |
|---|---|---|---|
| `PC-1500_A04.ROM` | [tinue/PC-1500-ROM](https://github.com/tinue/PC-1500-ROM) (`dumps/a04/PC-1500-A04.BIN`), originally [Jeff-Birt/Sharp_PC-1500_ROM_Disassembly](https://github.com/Jeff-Birt/Sharp_PC-1500_ROM_Disassembly) (`Original_ROMs/`) | Runs on **both** PC-1500 and PC-1500A — originally developed for the PC-1500A's release, later also used in later-production PC-1500 (non-A) units. Sole ROM of the PC-1500A; also one of three options in the PC-1500 ROM selector (Machine ▸ ROM Revision). | Confirmed |
| `PC-1500_A01.ROM` | [tinue/PC-1500-ROM](https://github.com/tinue/PC-1500-ROM) (`dumps/a01/PC-1500-A01.BIN`), originally [Jeff-Birt/Sharp_PC-1500_ROM_Disassembly](https://github.com/Jeff-Birt/Sharp_PC-1500_ROM_Disassembly) (`Original_ROMs/`) | PC-1500 (non-A) **only** — must not be offered for PC-1500A. | Confirmed |
| `PC-1500_A03.ROM` | [tinue/PC-1500-ROM](https://github.com/tinue/PC-1500-ROM) (`dumps/a03/PC-1500-A03.BIN`), originally [Jeff-Birt/Sharp_PC-1500_ROM_Disassembly](https://github.com/Jeff-Birt/Sharp_PC-1500_ROM_Disassembly) (`Original_ROMs/`) | PC-1500 (non-A) **only**, same as A01. | Confirmed |
| `CE-150.ROM` | [tinue/PC-1500-ROM](https://github.com/tinue/PC-1500-ROM) (`dumps/ce150/CE-150.BIN`) | CE-150 printer/plotter/cassette-interface firmware, 8192 bytes, md5 `eb9aa5156c6849890b137799efc50a4b`. Runs on the host LH5801 from guest 0xA000–0xBFFF (its pc1500 and pc1500A copies are byte-identical). | Confirmed, dumped from real hardware |
| `PC1600-LH5803-C000-FFFF-new.bin`, `PC1600-LH5803-C000-FFFF-old.bin` | [tinue/PC-1600-ROM](https://github.com/tinue/PC-1600-ROM) (`dumps/new/`, `dumps/old/`) | PC-1600's LH5803 co-processor ROM (its own C000–FFFF) — **new** and **old** ROM version | Confirmed, dumped from real hardware |
| `PC1600-P0-B0-new.bin`, `PC1600-P0-B0-old.bin` | [tinue/PC-1600-ROM](https://github.com/tinue/PC-1600-ROM) (`dumps/new/`, `dumps/old/`) | Bank 0 lower half, 0x0000, system ROM (CS001, never switched out) — **new** and **old** ROM version | Confirmed, dumped from real hardware |
| `PC1600-P1-B0-new.bin`, `PC1600-P1-B0-old.bin` | [tinue/PC-1600-ROM](https://github.com/tinue/PC-1600-ROM) (`dumps/new/`, `dumps/old/`) | Bank 0 upper half, 0x4000 — **new** and **old** ROM version | Confirmed, dumped from real hardware |
| `PC1600-P1-B3-new.bin`, `PC1600-P1-B3-old.bin` | [tinue/PC-1600-ROM](https://github.com/tinue/PC-1600-ROM) (`dumps/new/`, `dumps/old/`) | Bank 3, 0x4000 (CS24 normal half) — **new** and **old** ROM version | Confirmed, dumped from real hardware |
| `PC1600-P1-B3B-new.bin`, `PC1600-P1-B3B-old.bin` | [tinue/PC-1600-ROM](https://github.com/tinue/PC-1600-ROM) (`dumps/new/`, `dumps/old/`) | Bank 3b, 0x4000, hidden BASIC ROM (Port 3DH bit b2) — **new** and **old** ROM version | Confirmed, dumped from real hardware |
| `PC1600-P2-B6-new.bin`, `PC1600-P2-B6-old.bin` | [tinue/PC-1600-ROM](https://github.com/tinue/PC-1600-ROM) (`dumps/new/`, `dumps/old/`) | Bank 6, 0x8000 (display/timer/serial/char tables, CS123) — **new** and **old** ROM version | Confirmed, dumped from real hardware |
| `PC1600-P1-B4-CE1600P-new.bin`, `PC1600-P1-B4-CE1600P-old.bin` | [tinue/PC-1600-ROM](https://github.com/tinue/PC-1600-ROM) (`dumps/ce1600p/new/`, `dumps/ce1600p/old/`) | CE-1600P plotter ROM, lower 16KB half (card-local 0x0000-0x3FFF), banked onto the PC-1600's Page B bank 4 via the PV pin — **new** (`PEEK #(5,&7FFE)` = 5) and **old** (= 4) CE-1600P ROM version | Confirmed, dumped from real hardware |
| `PC1600-P1-B5-CE1600P-OR-F-new.bin`, `PC1600-P1-B5-CE1600P-OR-F-old.bin` | [tinue/PC-1600-ROM](https://github.com/tinue/PC-1600-ROM) (`dumps/ce1600p/new/`, `dumps/ce1600p/old/`) | CE-1600P plotter ROM, upper 16KB half (card-local 0x4000-0x7FFF), banked onto Page B bank 5 via the PV pin; also the CE-1600F's ROM — **new** (`PEEK #(5,&7FFF)` = 18) and **old** (= 16) | Confirmed, dumped from real hardware |
| `CE-158.ROM` | [tinue/PC-1500-ROM](https://github.com/tinue/PC-1500-ROM) (`dumps/ce158/CE-158-LOW.BIN` + `CE-158-HIGH.BIN`, joined), originally [Jeff-Birt/Sharp_CE-158](https://github.com/Jeff-Birt/Sharp_CE-158) (`CE-158_ROM_ORIG.bin`) | CE-158 RS-232C / Centronics interface firmware, 16384 bytes, md5 `aa952878fb29da4844791d95185649ca`: two 8 KB banks for guest 0x8000-0x9FFF at PV = 1 (first half PU = 0, second half PU = 1). Used by `core/Connector/Ce158Card.hpp`. | Confirmed |
| `CE-502B.module.yaml` | [tinue/PC-1500-ROM](https://github.com/tinue/PC-1500-ROM) (`modules/CE-502B.card.yaml`); bytes from [Jeff-Birt/PC-1500_ROM_Modules](https://github.com/Jeff-Birt/PC-1500_ROM_Modules) (`CE-502B_Statistics/CE-502B.bin`) | CE-502B Statistics program module: the module definition (`docs/formats/modules.md` §1) with its 16 KB ROM, md5 `7c7af4b7adab69b5e75297bc1c3d7279`. Fetched into `roms/` and bundled with the ROMs; the app takes it from the ROM set, as a ROM module | Dump of a real module |
| `CE-157.module.yaml` | [tinue/PC-1500-ROM](https://github.com/tinue/PC-1500-ROM) (`modules/CE-157.card.yaml`) | CE-157 kana module: the module definition (`docs/formats/modules.md` §1) of its 4 KB RAM and its 4 KB ROM with the ROM's bytes, md5 `fa41cd4ed65f9cfae66e816abdf6cd55` (the ROM alone: `785c42ec004646149195b64f753de429`) | Dumped by [PockEmul](https://pockemul.com), used with permission; not verified by this project against a real module; the RAM's addresses are inferred from the CE-151 |

The PC-1600 has two calculator ROM versions, selectable in the app
(Machine > ROM Version, or `model: PC-1600:new|old` in a PC-1600 preset).
`PEEK #(0,&7FFF)` reads 4 or 5 on the **new** ROM and 130 on the **old**
one. The CE-1600P ROM has its own new/old choice (Machine > CE-1600P ROM,
or `plotter: CE-1600P:new|old` in a preset) that is independent of the
calculator ROM: any combination works. The CE-1600F lives in the same box, so
it follows the CE-1600P choice.

All PC-1600 images are our own dumps, pulled straight off real Sharp
PC-1600 hardware with a purpose-built ROM-dumper cartridge tool (see
[tinue/PC-1600-ROM](https://github.com/tinue/PC-1600-ROM) for the dumper
source and full provenance writeup).

## The SC61860 models

From the public ROM repository
[tinue/PC-1403-ROM](https://github.com/tinue/PC-1403-ROM).

<!-- generated: models (tools/gen_models.py from models.json and fetch_roms.sh) -->

| File | Models | Dump |
|---|---|---|
| `PC1403-INTROM.bin` | PC-1403H, PC-1403 | `dumps/pc1403h/introm.bin` |
| `PC1403-BANK08.bin` | PC-1403H, PC-1403 | `dumps/pc1403h/extrom08.bin` |
| `PC1403-BANK09.bin` | PC-1403H, PC-1403 | `dumps/pc1403h/extrom09.bin` |
| `PC1403-BANK0A.bin` | PC-1403H, PC-1403 | `dumps/pc1403h/extrom0a.bin` |
| `PC1403-BANK0B.bin` | PC-1403H, PC-1403 | `dumps/pc1403h/extrom0b.bin` |
| `PC1401-CPU.bin` | PC-1401, PC-1402 | `dumps/pc1401/sc61860.a08` |
| `PC1401-BASIC.bin` | PC-1401, PC-1402 | `dumps/pc1401/sc613256.d30` |
| `PC1421-CPU.bin` | PC-1421 | `dumps/pc1421/sc61860.a12` |
| `PC1421-BASIC.bin` | PC-1421 | `dumps/pc1421/bas-1421.rom` |
| `PC1360-CPU.bin` | PC-1360 | `dumps/pc1360/cpu-1360.rom` |
| `PC1360-BANK0.bin` | PC-1360 | `dumps/pc1360/b0-1360.rom` |
| `PC1360-BANK1.bin` | PC-1360 | `dumps/pc1360/b1-1360.rom` |
| `PC1360-BANK2.bin` | PC-1360 | `dumps/pc1360/b2-1360.rom` |
| `PC1360-BANK3.bin` | PC-1360 | `dumps/pc1360/b3-1360.rom` |
| `PC1360-BANK4.bin` | PC-1360 | `dumps/pc1360/b4-1360.rom` |
| `PC1360-BANK5.bin` | PC-1360 | `dumps/pc1360/b5-1360.rom` |
| `PC1360-BANK6.bin` | PC-1360 | `dumps/pc1360/b6-1360.rom` |
| `PC1360-BANK7.bin` | PC-1360 | `dumps/pc1360/b7-1360.rom` |
| `PC1360V2-BANK0.bin` | PC-1360 | `dumps/pc1360v2/b0-1360.rom` |
| `PC1360V2-BANK1.bin` | PC-1360 | `dumps/pc1360v2/b1-1360.rom` |
| `PC1360V2-BANK2.bin` | PC-1360 | `dumps/pc1360v2/b2-1360.rom` |
| `PC1360V2-BANK3.bin` | PC-1360 | `dumps/pc1360v2/b3-1360.rom` |
| `PC1360V2-BANK4.bin` | PC-1360 | `dumps/pc1360v2/b4-1360.rom` |
| `PC1360V2-BANK5.bin` | PC-1360 | `dumps/pc1360v2/b5-1360.rom` |
| `PC1360V2-BANK7.bin` | PC-1360 | `dumps/pc1360v2/b7-1360.rom` |
| `PC1261-CPU.bin` | PC-1261 | `dumps/pc1261/cpu-1261.rom` |
| `PC1261-BASIC.bin` | PC-1261 | `dumps/pc1261/bas-1261.rom` |
| `PC1460-INTROM.bin` | PC-1460 | `dumps/pc1460/introm.bin` |
| `PC1460-BANK00.bin` | PC-1460 | `dumps/pc1460/extrom00.bin` |
| `PC1460-BANK01.bin` | PC-1460 | `dumps/pc1460/extrom01.bin` |
| `PC1460-BANK02.bin` | PC-1460 | `dumps/pc1460/extrom02.bin` |
| `PC1460-BANK03.bin` | PC-1460 | `dumps/pc1460/extrom03.bin` |
| `PC1350-CPU.bin` | PC-1350, PC-1350J | `dumps/pc1350/cpu-1350.rom` |
| `PC1350-BASIC.bin` | PC-1350, PC-1350J | `dumps/pc1350/bas-1350.rom` |
| `PC1350V0-BASIC.bin` | PC-1350, PC-1350J | `dumps/pc1350v0/bas-1350.rom` |
| `PC1475-CPU.bin` | PC-1475 | `dumps/pc1475/cpu-1475.rom` |
| `PC1475-BANK0.bin` | PC-1475 | `dumps/pc1475/b0-1475.rom` |
| `PC1475-BANK1.bin` | PC-1475 | `dumps/pc1475/b1-1475.rom` |
| `PC1475-BANK2.bin` | PC-1475 | `dumps/pc1475/b2-1475.rom` |
| `PC1475-BANK3.bin` | PC-1475 | `dumps/pc1475/b3-1475.rom` |
| `PC1475-BANK4.bin` | PC-1475 | `dumps/pc1475/b4-1475.rom` |
| `PC1475-BANK5.bin` | PC-1475 | `dumps/pc1475/b5-1475.rom` |
| `PC1475-BANK6.bin` | PC-1475 | `dumps/pc1475/b6-1475.rom` |
| `PC1475-BANK7.bin` | PC-1475 | `dumps/pc1475/b7-1475.rom` |

<!-- end generated -->

The PC-1403H was dumped from our own machine; its images are byte-identical to
the PC-1403's, so both models use the same files. The PC-1401's images run the
PC-1402 as well (the same ROMs; the repository's README names the machines
they were checked on).

## What a missing file does

The lookup goes by model (`core/Machine/SharpRoms.cpp`,
`sc61860/app/Product1403.cpp`): a model whose files are all here starts,
whatever another model lacks. When a file is missing or bad, the start takes a
model that can run and names in a notice and in the app log the models that
cannot and the files they lack; without any model that can run nothing starts,
and the text names every file and the model it is for.
