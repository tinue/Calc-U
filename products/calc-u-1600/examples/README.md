# Examples

Sample presets, BASIC programs and machine-code programs to try in
Calc-U-1600, in one folder per family of models with the same ROM:

| Folder | Models |
|---|---|
| [pc1500/](#pc1500--pc-1500-and-pc-1500a) | PC-1500, PC-1500A |
| [pc1600/](#pc1600--pc-1600) | PC-1600 |
| [pc1401/](#pc1401--pc-1401-and-pc-1402) | PC-1401, PC-1402 |
| [pc1403/](#pc1403--pc-1403-and-pc-1403h) | PC-1403, PC-1403H |
| [pc1360/](#pc1360--pc-1360) | PC-1360 |
| [pc1350/](#pc1350--pc-1350-and-pc-1350j) | PC-1350, PC-1350J |
| [pc1460/](#pc1460--pc-1460) | PC-1460 |
| [pc1475/](#pc1475--pc-1475) | PC-1475 |
| [pc1421/](#pc1421--pc-1421) | PC-1421 |
| [pc1261/](#pc1261--pc-1261) | PC-1261 |

A preset (`.pc1600`, `.pc1403` and the like, by its model) builds a machine from a cold boot — modules, peripherals — and
then types or loads a program; open one with **File ▸ Load Preset…** while a
model of its folder runs. One with `family:` runs on every model of the
folder and keeps the one that runs; one with `model:` needs that model and
switches to it. A `.bas` file can also be loaded on its own with **File ▸
Load Program…**. See `help/06-presets.md` and `help/10-preset-sections.md`
for the full preset format.

Each preset names itself with `preset-name:` (short) and `description:`
(one line). The presets are in preset format 2 (`format-version: 2`,
`docs/formats/preset.md` at the repository root); a file of version 1 is
refused with a hint. [bundle.yaml](bundle.yaml) lists the presets the app
and the web client come with, each with the files it needs: `startup` for
**Settings ▸ Models**, `groups` for **File ▸ Examples**, each group for one
family. Only those files are bundled. A preset in either list must have both
keys (the test suite checks it).

`startup/` in a family's folder holds its startup preset, applied whenever one
of its models is selected.

## pc1500/ — PC-1500 and PC-1500A

### plotter/

| File | Machine | What it does |
|---|---|---|
| `lissajou-1500.pc1500` | both + CE-150 | Lissajous figure |
| `ce150_demo.pc1500` | both + CE-150 | Four-colour box spiral plus a text caption |

### interfaces/

| File | Machine | What it does |
|---|---|---|
| `ce158_demo.pc1500` | both + CE-158 | Prints on the parallel port, sends a line out of the serial port and echoes one back |

### machine-code/

| File | Machine | What it does |
|---|---|---|
| `memtest_stock.pc1500` | PC-1500 | Memory test of the built-in RAM |
| `memtest_1500a.pc1500a` | PC-1500A | Memory test, loaded into the machine-language area |
| `memtest_ce155.pc1500` | PC-1500 + CE-155 | Memory test with the CE-155 module |
| `memtest_CE1638.pc1500` | PC-1500 + CE-1638 | Memory test with the CE-1638 module |
| `memtest_bank_CE1638.pc1500a` | PC-1500A + CE-1638 | Memory test across all banks of a banked module |
| `memtest.asm`, `memtest_bank.asm` | PC-1500, PC-1500A (`memtest.asm`), PC-1500A (`memtest_bank.asm`) | Sources of the memory tests (LH5801, cuasm syntax; their `.machine` and `.mem` say where they run): **File ▸ Load Program…** (or a drop) loads a source as it stands (`memtest.asm` at &40C5, on a PC-1500); then start it with `CALL` as its header says. The presets load the sources too, `memtest.asm` with their machine and module (`machine:`, `mem:` in place of its `.machine` and `.mem`), from which it takes its address; `cuasm --machine pc1500a memtest.asm` or `cuasm --mem ce155 memtest.asm` builds the same. `cuasm X.asm` writes the CE-158 file `X.ce158.bin` (also for `sde put`), `cuasm --raw X.asm` the plain `.bin` |

### memory/

| File | Machine | What it does |
|---|---|---|
| `flashtest_ce163f.pc1500a` | PC-1500A + CE-163F | How flash writes work, from BASIC POKE/PEEK |
| `memory-cards/` | both | A self-made module definition and a preset that uses it |

### setup/

Presets that bring a memory card or CE-163F firmware into a known state
for other presets to use. See [setup/README.md](pc1500/setup/README.md).

## pc1600/ — PC-1600

### basic/

| File | Machine | What it does |
|---|---|---|
| `hanoi.pc1600` | PC-1600 | Towers of Hanoi game, up to seven bricks |
| `dampflok.bas` | PC-1600 | Steam train animation on the LCD, with sound (from Baum's *PC-1600 Systemhandbuch*) |
| `old-vs-new-rom.bas` | PC-1600 + CE-1600P | Plots the characters that differ between the old and the new ROM |

### plotter/

| File | Machine | What it does |
|---|---|---|
| `lissajou-1600.pc1600` | PC-1600 + CE-1600P | Lissajous figure |
| `lissajou-ce150.pc1600` | PC-1600 + CE-150 | Lissajous figure, PC-1600 driving the CE-150 in MODE 1 |
| `rectangles-1600.pc1600` | PC-1600 + CE-1600P | Four nested rectangles, one in each colour |
| `biorhythmus_1600.pc1600` | PC-1600 + CE-1600P | Biorhythm chart for a name and birth date |
| `globus.pc1600` | PC-1600 + CE-1600P | Globe of the earth |
| `ascii.pc1600` | PC-1600 + CE-1600P | ASCII/hex character chart |
| `ce150-text-and-frame.pc1600` | PC-1600 + CE-150 | Character sizes and the largest rectangle the plotter can draw |
| `ce1600p-text-and-frame.pc1600` | PC-1600 + CE-1600P | The same for the CE-1600P |

### interfaces/

| File | Machine | What it does |
|---|---|---|
| `ce158_demo.pc1600` | PC-1600 + CE-158 | Prints on the parallel port, sends a line out of the serial port and reads a character back |
| `setcom1600.pc1600` | PC-1600 | Serial setup for exchanging files with Sharp-Data-Exchange over `COM1:` |

### machine-code/

| File | Machine | What it does |
|---|---|---|
| `Calculat.pc1600` | PC-1600 | CalCula, an HP-style RPN calculator (KiKiSoft); user guide in the preset header |

### dwx/ — DiskWorks, self-contained

| File | Machine | What it does |
|---|---|---|
| `DiskWorks.pc1600` | PC-1600 + CE-1600P/F + CE-1600M + CE-1601M + host drive | DiskWorks v3 (KiKiSoft), loaded from the folder `S3/` mounted as `S3:`; S2: and X: hold the sample programs |
| `make_diskworks_media.pc1600` | same | Makes the card `CE-1601M - Progs.module.yaml` and the disk `Progs.floppy.yaml` next to it, as templates |

### memory/

| File | Machine | What it does |
|---|---|---|
| `maxed-out-mem.pc1600` | PC-1600 + CE-1600M + CE-1601M | Formats the CE-1601M and splits it into RAM disk and expansion memory |

## pc1401/ — PC-1401 and PC-1402

### printer/

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1401` | both + CE-126P | A year's calendar |
| `ce126p-charset.pc1401` | both + CE-126P | The printer's character set |

## pc1403/ — PC-1403 and PC-1403H

### printer/

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1403` | both + CE-126P | A year's calendar |
| `ce126p-charset.pc1403` | both + CE-126P | The printer's character set |

### rom-dev/

`all-reset.sh` traces the ROM's ALL RESET on the PC-1403H with the harness
(`sc61860/docs/developer/ROM-Dev-Runs.md`).

## pc1360/ — PC-1360

### printer/

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1360` | PC-1360 + CE-126P | A year's calendar, the days of a week across |

## pc1350/ — PC-1350 and PC-1350J

### printer/

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1350` | both + CE-126P | A year's calendar, the days of a week across |

## pc1460/ — PC-1460

### printer/

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1460` | PC-1460 + CE-126P | A year's calendar, a row per day of the week |

## pc1475/ — PC-1475

### printer/

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1475` | PC-1475 + CE-126P | A year's calendar, the days of a week across |

### ram-disk/

| File | Machine | What it does |
|---|---|---|
| `ram-disk.pc1475` | PC-1475 | A 64 KB RAM card in slot 2 as the RAM disk `F:`, 58624 bytes |

## pc1421/ — PC-1421

### printer/

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1421` | PC-1421 + CE-126P | A year's calendar, a row per day of the week |

## pc1261/ — PC-1261

### printer/

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1261` | PC-1261 + CE-126P | A year's calendar, the days of a week across |
