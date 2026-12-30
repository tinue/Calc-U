# Examples

Sample presets, BASIC programs and machine-code programs to try in
Calc-U-1600, in one folder per family of models with the same ROM:

<!-- generated: examples (tools/gen_models.py) -->

| Folder | Models | Startup preset |
|---|---|---|
| [pc1500/](#pc1500--pc-1500-pc-1500a-pc-1500d-and-pc-1501) | PC-1500, PC-1500A, PC-1500D, PC-1501 | PC-1500 family with the CE-150 plotter and the CE-157 kana module; PC-1500 family with the CE-150 plotter and a CE-163F |
| [pc1600/](#pc1600--pc-1600) | PC-1600 | PC-1600 with the CE-1600P, a floppy and two modules |
| [pc1403/](#pc1403--pc-1403-and-pc-1403h) | PC-1403, PC-1403H | PC-1403 or PC-1403H with its memory cleared, ready for input |
| [pc1401/](#pc1401--pc-1401-and-pc-1402) | PC-1401, PC-1402 | — |
| [pc1421/](#pc1421--pc-1421) | PC-1421 | — |
| [pc1360/](#pc1360--pc-1360) | PC-1360 | PC-1360 with a 32 KB RAM card in slot 1 |
| [pc1261/](#pc1261--pc-1261) | PC-1261 | — |
| [pc1460/](#pc1460--pc-1460) | PC-1460 | PC-1460 with a 32 KB RAM card in slot 1 |
| [pc1350/](#pc1350--pc-1350-and-pc-1350j) | PC-1350, PC-1350J | — |
| [pc1475/](#pc1475--pc-1475) | PC-1475 | PC-1475 with a 32 KB RAM card in slot 1 |

<!-- end generated -->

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

## pc1500/ — PC-1500, PC-1500A, PC-1500D and PC-1501

### plotter/

<!-- generated: examples pc1500/plotter (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `ce150_demo.pc1500` | all + CE-150 | Four nested boxes, one in each colour, with a caption |
| `lissajou-1500.pc1500` | all + CE-150 | Lissajous figure on the CE-150 |

<!-- end generated -->

### interfaces/

<!-- generated: examples pc1500/interfaces (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `ce158_demo.pc1500` | all + CE-158 | CE-158 parallel and serial port demo |

<!-- end generated -->

`ce158_demo.pc1500` sends a line out of the serial port and echoes one back.

### machine-code/

<!-- generated: examples pc1500/machine-code (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `memtest_1500a.pc1500a` | PC-1500A | Memory test in the machine-language area |
| `memtest_bank_CE1638.pc1500a` | PC-1500A + CE-1638 | Memory test across all banks of a banked module |
| `memtest_ce155.pc1500` | PC-1500 + CE-155 | Memory test with the CE-155 module |
| `memtest_CE1638.pc1500` | PC-1500 + CE-1638 | Memory test with the CE-1638 module |
| `memtest_stock.pc1500` | PC-1500 | Memory test of the built-in RAM |

<!-- end generated -->

`memtest.asm` (PC-1500 and PC-1500A) and `memtest_bank.asm` (PC-1500A) are the
sources of the memory tests: LH5801, cuasm syntax; their `.machine` and `.mem`
say where they run. **File ▸ Load Program…** (or a drop) loads a source as it
stands (`memtest.asm` at &40C5, on a PC-1500); then start it with `CALL` as its
header says. The presets load the sources too, `memtest.asm` with their machine
and module (`machine:`, `mem:` in place of its `.machine` and `.mem`), from
which it takes its address; `cuasm --machine pc1500a memtest.asm` or
`cuasm --mem ce155 memtest.asm` builds the same. `cuasm X.asm` writes the CE-158
file `X.ce158.bin` (also for `sde put`), `cuasm --raw X.asm` the plain `.bin`.

### memory/

<!-- generated: examples pc1500/memory (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `flashtest_ce163f.pc1500a` | PC-1500A + CE-163F | Writes to the CE-163F flash at run time |
| `memory-cards/pc1500-maxed-out.pc1500` | all + PC-1500 Maxed-Out (fictional) | A fictional 22 KB card, and how much BASIC sees |

<!-- end generated -->

`flashtest_ce163f.pc1500a` shows how flash writes work, from BASIC with `POKE`
and `PEEK`. `memory-cards/` holds a module definition of our own and the preset
that uses it.

### setup/

Presets that bring a memory card or CE-163F firmware into a known state
for other presets to use. See [setup/README.md](pc1500/setup/README.md).

## pc1600/ — PC-1600

### basic/

<!-- generated: examples pc1600/basic (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `hanoi.pc1600` | PC-1600 | Towers of Hanoi, up to seven bricks |

<!-- end generated -->

Two programs without a preset, for **File ▸ Load Program…**:

- `dampflok.bas`: a steam train animation on the LCD, with sound (from Baum's
  *PC-1600 Systemhandbuch*).
- `old-vs-new-rom.bas`: plots the characters that differ between the old and the
  new ROM; it needs the CE-1600P.

### plotter/

<!-- generated: examples pc1600/plotter (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `ascii.pc1600` | PC-1600 + CE-1600P | ASCII/hex character chart on the CE-1600P |
| `biorhythmus_1600.pc1600` | PC-1600 + CE-1600P | Biorhythm chart on the CE-1600P |
| `ce150-text-and-frame.pc1600` | PC-1600 + CE-150 | Text sizes and the largest frame on the CE-150 |
| `ce1600p-text-and-frame.pc1600` | PC-1600 + CE-1600P | Text sizes and the largest frame on the CE-1600P |
| `globus.pc1600` | PC-1600 + CE-1600P | Globe of the earth on the CE-1600P |
| `lissajou-1600.pc1600` | PC-1600 + CE-1600P | Lissajous figure on the CE-1600P |
| `lissajou-ce150.pc1600` | PC-1600 + CE-150 | Lissajous figure on the CE-150, driven in MODE 1 |
| `rectangles-1600.pc1600` | PC-1600 + CE-1600P | Four nested rectangles on the CE-1600P, one in each colour |

<!-- end generated -->

`biorhythmus_1600.pc1600` draws the chart for a name and a birth date.

### interfaces/

<!-- generated: examples pc1600/interfaces (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `ce158_demo.pc1600` | PC-1600 + CE-158 | CE-158 parallel and serial port demo (MODE 1) |
| `setcom1600.pc1600` | PC-1600 + CE-1601M | COM1: setup for SharpDataExchange |

<!-- end generated -->

`ce158_demo.pc1600` sends a line out of the serial port and reads a character
back. `setcom1600.pc1600` sets up `COM1:` for exchanging files with
Sharp-Data-Exchange.

### machine-code/

<!-- generated: examples pc1600/machine-code (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `Calculat.pc1600` | PC-1600 + CE-1600M + CE-1601M | CalCula, an HP-style RPN calculator (KiKiSoft) |

<!-- end generated -->

The user guide of CalCula is in the header of `Calculat.pc1600`.

### dwx/ — DiskWorks, self-contained

<!-- generated: examples pc1600/dwx (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `DiskWorks.pc1600` | PC-1600 + CE-1600P/F + CE-1600M + CE-1601M - Progs | DiskWorks 27.5 (Christian Becker), from a RAM card |
| `make_diskworks_media.pc1600` | PC-1600 + CE-1600P/F + CE-1600M + CE-1601M + host drive | Makes the RAM card and floppy DiskWorks starts from |

<!-- end generated -->

`DiskWorks.pc1600` loads DiskWorks from the RAM card in S2:; S2: and X: hold
different sample programs. `make_diskworks_media.pc1600` makes the card
`CE-1601M - Progs.module.yaml` and the disk `Progs.floppy.yaml` next to it, as
templates, with DiskWorks from the folder `files/`.

`files/DWX.CFG` holds the macros, one key each in DiskWorks' file list. DiskWorks
reads them from S2:, where `make_diskworks_media.pc1600` copies the file.

| Key | Macro |
|---|---|
| `V` | Views the current file |
| `E` | Loads the current BASIC program for editing and lists it, in PRO mode |
| `P` | Prints the current BASIC program on the plotter and returns to DiskWorks |
| `S` | Saves all files of S2: to the floppy X: |
| `R` | Restores: copies all files of the floppy X: to S2: |

`S` and `R` ask before they overwrite a file: `Y`, `N`, or `A` for all. The
floppy is a template, so **Name & Save** keeps what `S` saved.

### memory/

<!-- generated: examples pc1600/memory (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `maxed-out-mem.pc1600` | PC-1600 + CE-1600M + CE-1601M | CE-1600M and banked CE-1601M: as much memory as it gets |

<!-- end generated -->

`maxed-out-mem.pc1600` formats the CE-1601M and splits it into RAM disk and
expansion memory.

## pc1401/ — PC-1401 and PC-1402

### printer/

<!-- generated: examples pc1401/printer (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1401` | both + CE-126P | A year's calendar on the CE-126P |
| `ce126p-charset.pc1401` | both + CE-126P | The CE-126P's 256 characters as a table |

<!-- end generated -->

## pc1403/ — PC-1403 and PC-1403H

### printer/

<!-- generated: examples pc1403/printer (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1403` | both + CE-126P | A year's calendar on the CE-126P |
| `ce126p-charset.pc1403` | both + CE-126P | The CE-126P's 256 characters as a table |

<!-- end generated -->

### rom-dev/

`all-reset.sh` traces the ROM's ALL RESET on the PC-1403H with the harness
(`sc61860/docs/developer/ROM-Dev-Runs.md`).

## pc1360/ — PC-1360

### printer/

<!-- generated: examples pc1360/printer (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1360` | PC-1360 + CE-126P + RAM card 32 KB | A year's calendar on the CE-126P |

<!-- end generated -->

The calendar has the days of a week across.

## pc1350/ — PC-1350 and PC-1350J

### printer/

<!-- generated: examples pc1350/printer (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1350` | both + CE-126P | A year's calendar on the CE-126P |

<!-- end generated -->

The calendar has the days of a week across.

## pc1460/ — PC-1460

### printer/

<!-- generated: examples pc1460/printer (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1460` | PC-1460 + CE-126P + RAM card 32 KB | A year's calendar on the CE-126P |

<!-- end generated -->

The calendar has a row per day of the week.

## pc1475/ — PC-1475

### printer/

<!-- generated: examples pc1475/printer (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1475` | PC-1475 + CE-126P + RAM card 32 KB | A year's calendar on the CE-126P |

<!-- end generated -->

The calendar has the days of a week across.

### ram-disk/

<!-- generated: examples pc1475/ram-disk (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `ram-disk.pc1475` | PC-1475 + RAM card 32 KB + RAM card 64 KB | 32 KB of memory and a 64 KB RAM card as the RAM disk F: |

<!-- end generated -->

The card in slot 2 becomes the RAM disk `F:` of 58624 bytes.

## pc1421/ — PC-1421

### printer/

<!-- generated: examples pc1421/printer (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1421` | PC-1421 + CE-126P | A year's calendar on the CE-126P |

<!-- end generated -->

The calendar has a row per day of the week.

## pc1261/ — PC-1261

### printer/

<!-- generated: examples pc1261/printer (tools/gen_models.py) -->

| File | Machine | What it does |
|---|---|---|
| `calendar.pc1261` | PC-1261 + CE-126P | A year's calendar on the CE-126P |

<!-- end generated -->

The calendar has the days of a week across.
