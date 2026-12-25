# The harness with the SC61860 models

`calcu --product c1600` runs the SC61860 models as it runs the PC-1600 (`model PC-1403H`, a preset);
`--product c1403` is its alias that starts the PC-1403H instead of the
startup model. The PC-1421 (presets `.pc1421`) is the
PC-1401's board with the SC61860A12, its own ROMs (`PC1421-CPU.bin`,
`PC1421-BASIC.bin`), keys and display symbols, 4 KB at 3800, the CE-126P;
its financial marks are the indicators `BGN`, `FIN`, `STAT`, `PRN`, `INT`, `BAL` and `SUM` (the sum
sign before PRN or INT). The PC-1261 (`.pc1261`) is below with the PC-1460 (`.pc1460`). The PC-1350 (`.pc1350`) and the PC-1350J (`.pc1350j`) have
their own section, too. The PC-1360 (`.pc1360`)
runs on its own board (`kPc1360Board`, `core/Board/BoardSpecs`): the
SC61860A23, its CPU ROM and eight banks (`PC1360-CPU.bin`,
`PC1360-BANK0.bin` … `BANK7.bin`, ROM version 5; `variant 2` runs version 2, `PC1360V2-BANK*.bin` with version 5's CPU ROM and bank 6), its RAM cards in the module slots `slot-1` and
`slot-2` (empty unless a preset or `attach` fills them, and without a card it shows only `*`; `attach slot-1 RAM-32K`, the
`RAM-2K` … `RAM-32K` fresh cards; `saveas { place: slot-1, … }`; docs/formats/media.md §5), the 150 x 32 dot display,
read as 24 x 4 characters of the ROM's font; its keys by their caps
(`mode`, `cls`, `shift`, `def`, `sml`, `colon`, `semicolon`, …); the
CE-126P with its cassette, the CE-140F and the host drive (its disk
commands as the PC-1403's; its MODE key goes between RUN and PRO); its POWER switch (`switch power off`), no
INSPECTOR views; programs go onto its card, from the start pointer FFD7, and code is refused outside the cards as the CPU
reaches them now. This file holds what is
these models': program files through `open` and the common program
commands, the host drive, the CE-140F and `c1600 save-basic`. The product's
other values and commands are in its
[Harness.md](../../../docs/developer/Harness.md), the common harness in
`docs/formats/harness.md` at the repository root.

## PC-1261 and PC-1460

The PC-1261 has INSPECTOR views of its own, the PC-1460 the PC-1403's
([Inspector.md](Inspector.md)). Their BASIC is libsharpdx's: listings (`open`,
`list-basic`, `c1600 save-basic`) and tape images work as on the PC-1403.

| | PC-1261 | PC-1460 |
|---|---|---|
| Board | `kPc1261Board`: SC61860A11, 10 KB at 4000–67FF, no banks | `kPc1460Board`: the PC-1403's with the SC61860A29, banks 00–03 at 4000 |
| ROMs | `PC1261-CPU.bin`, `PC1261-BASIC.bin` | `PC1460-INTROM.bin`, `PC1460-BANK00.bin` … `BANK03.bin` |
| Card | none | `slot-1`, the PC-1360's cards; without one it shows only `*` |
| Cold boot | asks nothing | MEMORY ALL CLEAR O.K.? on a fresh card; ENTER |
| Display | 2 x 24 characters | as the PC-1403's |
| Modes | the slide switch: `key mode` (RUN and PRO in turn), `key shift mode` (RSV), or a position by name: `key run`, `key pro`, `key rsv`; `switch slide off\|run\|pro\|rsv`; `switch power off` its OFF | `key basic`, as on the PC-1403 |
| Program area | pointers 66E1 (start), 66E3 (end); from 4080 | pointers FF01, FF03; from the card's start + 30 |
| Peripherals | CE-126P with its cassette | CE-126P with its cassette, CE-140F, host drive |

The PC-1261 selects the CE-126P with two lines, SEL1 (the cassette) and SEL2
(the printer), not with a code on XOUT (`port11/Port11/SelWire`), and sends
30 for the digit 0 and 4F for the letter O. The PC-1460's 15-pin serial port
has no peer.

## PC-1475

The export PC-1475 (`.pc1475`) runs on `kPc1475Board`, the PC-1360's registers with one more: its ROMs
`PC1475-CPU.bin`, `PC1475-BANK0.bin` … `BANK7.bin`; `slot-1` and `slot-2` as the PC-1360's, with `RAM-64K`
beside the smaller cards; two rows of 24 characters and the lower line of digits; the PC-1403's keys with
`del`, `bs` and `ins` for `xm`, `rm` and `mplus`, `key basic` between RUN and PRO, `key cal`; the CE-126P with
its cassette, the CE-140F and the host drive; `switch power off`; no INSPECTOR views. A cold boot with a fresh
card shows `MEM$ = "1"` and RAM CARD S1 CLEAR O.K. ?; `key y`.

As memory a card counts for at most 32 KB. A 64 KB card in `slot-2` is the RAM disk of 58624 bytes after
`SET MEM "1"` and `INIT "F:"`.

## PC-1350 and PC-1350J

`kPc1350Board`: the SC61860A13, `PC1350-CPU.bin` and
`PC1350-BASIC.bin` (ROM version 1; `variant 0` runs `PC1350V0-BASIC.bin`), no banks, 4 KB of its own at 6000–6FFF, the
PC-1360's display (read as 24 x 4 characters) and key names. Its BASIC is
libsharpdx's: listings, tape images and `c1600 save-basic` work.

- **Card:** `slot-1`, 8 KB (from 4000) or 16 KB (from 2000); it runs without one.
  The program area starts at the RAM's start + 30: pointers 6F01 (start), 6F03 (end).
- **Cold boot:** asks nothing, RUN mode; `key mode` goes between RUN and PRO.
- **PC-1350J:** the Japanese model, the same machine without the jumper of the export model
  (KO7 to IA8), which the ROM reads at each start. `key sml` lights KANA, SHIFT and `sml` SML; the display text
  shows katakana in their halfwidth forms (`ﾀ`).
- **Peripherals:** the CE-126P with its cassette; no CE-140F and no host drive, which need the
  lines IO1 and IO2. The 15-pin serial port has no peer; a program module at 8000 is not
  modelled.

## Program files

`open <file>` loads a program file at once into the machine: the
library's program file kinds over the product's loader (`app/Loader1403`,
on the core's `core/Program/`). The file kinds, asked in this order:

| Kind | Takes | Loads |
|---|---|---|
| `basic-program` | Tokenized BASIC with a header under any name; else `.bas`, `.tap`, `.img` (other names are no program) | A listing tokenized by the model's ROM's rules (the PC-1403's; on the PC-1401 and PC-1402 theirs: their keywords, no lower case; the PC-1421 the PC-1401's with its financial keywords), a `CSAVE` tape image's lines (ID 70; ID 71 with its password), or bare program lines (`.img`, with or without the FF markers), into the BASIC area |
| `machine-code-program` | By its header, under any name: a `CSAVE M` tape image (ID 76) or a disk file (`.ce140f.bin`, `SAVE M`); else `.bin` | The code at the header's load address, on every model where it is RAM (the header's model byte is not checked). Headerless code (`.bin`) is refused: it needs an address, which a preset's `program: address:` or `load-code <file> address=<a>` gives |
| `assembly-source` | `.asm` | The source assembled (cuasm, in libsharpdx), then loaded as machine code at its own address; refused when it does not assemble or its `.machine` names another model |

What a load writes (the core's `ProgramLoader.hpp`, after PC-1403-Ref
`PC-140x/PC-140x-System-RAM.md`; the PC-1401's, PC-1402's and PC-1421's
addresses in brackets, the PC-1360's after `PC-1350-1360/PC-1360-Memory-Map.md` in braces):

- **BASIC:** at the start pointer FF01 (46E1) {FFD7} the FF start marker, the
  lines, the FF end marker; FF03 (46E3) {FFD9} points at the end marker, FF05
  {FFDB} (MERGE; none on the PC-1401) at the start, as after typing. The
  variables (FF07, 46FC, {FFDD}) stay; a program that would reach them is refused
  ("The program needs n bytes; the BASIC area has room for m."). The
  PC-1403's ROM writes the pointers' copies at RAM base + 6 itself when it
  powers down.
- **Password:** an ID 71 {73} image's password as `PASS` stores it, FF09
  (46C0) {FFDF} = F5, then its characters with 00 after them, FF14 (46D9)
  {FFEA} bit 5 set; every other BASIC load clears both. A tape image holding the
  PC-1403's own keywords is refused on the PC-1401, PC-1402 and PC-1421, as
  is one holding the PC-1421's financial keywords; a tape of the PC-1360 or the PC-1475 (ID 72,
  73) is refused on every other model, and every other tape on these two.
- **Machine code:** all of it in the model's RAM (PC-1403H &8000–&FFFF,
  PC-1403 &E000–&FFFF, PC-1401 and PC-1421 &3800–&47FF, PC-1402
  &2000–&47FF; the PC-1360 and the PC-1475 their cards as the CPU reaches them now, up to &FFFF) or
  nothing; it is not started.
- A damaged file (a tape checksum, a length, lines that do not
  de-tokenize) is refused with libsharpdx's reason; nothing is written.

The common program commands (`docs/formats/harness.md` §5.4) load the same
files the same way. `program-kind` gives the kinds `empty`,
`basic-listing`, `tape-basic`, `code-sc61860`, `headerless` and `other`; a
header's `name:` and `length:`, and for `code-sc61860` its `load:` and
`start:` (a disk file's start address; `none` for a tape image, which has no
place for one, and for a disk file saved without). `load-code` takes
`address=` and `run`, no `length=` and no other option; `address=` moves the
code, the header's start address stays. `run` starts code whose header has a
start address with its `CALL`, which the machine takes in RUN mode. The
reply says how to start the code: an assembly source's `.usage` lines
(`start-usage:`), else the `CALL` of the header's start address, else the
guess `CALL` its first byte.

`list-basic` reads the program area from the start to the end pointer
(FF01 to FF03, 46E1 to 46E3, FFD7 to FFD9), every block of a merged program in memory
order; with pointers that frame no area it is refused.

## The host drive

`host-drive <folder>|off` (the library's, `docs/formats/harness.md` §5.4)
plugs a CE-140F into the 11-pin port, its disk the folder: X:, or Y:
beside the CE-140F (below). The ROM's own disk commands (`SAVE "X:…"`,
`LOAD`, `OPEN`, `PRINT #`, `INPUT #`, `FILES`, `KILL`, `NAME`, `SET`,
`COPY`, `DSKF`) work on it; `INIT` is refused. It comes and goes without a
power cycle, as on the real port; a second folder is a disk swap. The preset key is `host-drive: { folder: … }`. The drive's errors
(the PC shows ERROR 8) are in the session's log with their meaning
([CE-140F-Disk-Drive.md](CE-140F-Disk-Drive.md)).

## The CE-140F

`attach disk-drive CE-140F` plugs the CE-140F into the 11-pin port (no power cycle); its drives are the media places
`floppy` (X:) and `floppy-y` (Y:). With the host drive in too, Y: is the folder: `floppy-y` takes no disk ("Y: is
the host drive."), and the disk in it is Y: again when the host drive goes. The media steps put
disks in: `floppy { name: Formatted }` (X:), `floppy { name: Formatted, place: floppy-y }` (Y:); `saveas { place:
floppy, as: live, file: <path> }` keeps a disk; `media` shows the drives. The disk files and their filesystem:
[CE-140F-Disk-Drive.md](CE-140F-Disk-Drive.md), Annexes A and C.

## The command `c1600 save-basic`

| Command | Plain result | `result` |
|---|---|---|
| `c1600 save-basic <file>` | — | — |

- Only on these models: on a PC-1500, PC-1500A or PC-1600 it is refused.
- It reads the program as `list-basic` does and writes it as a `CSAVE` tape image (ID 70, the
  file's stem as its name, up to 7 characters) when the name ends in
  `.tap`, else as a listing (LF line ends). A password is not saved.
  Machine code cannot be saved as a `CSAVE M` image: libsharpdx's C ABI
  has no call for it.
