# Memory modules, RAM cards and floppy disks

Templates, instances, Name & Save, inserting and ejecting, the save folder
and files that cannot be read are the family's; the
[shared part of this chapter](../../../library/help/04-media.md)
describes them. This part covers the media of Calc-U-1600: the memory
modules, the RAM cards of the SC61860 models, the floppy disks of the CE-1600F and the
CE-140F, and which files the product opens.
Cassettes are in [Loading a BASIC program](09-basic-programs.md); a
folder of your computer as a drive is in [The host drive](09-host-drive.md).

## The slot pickers

Each memory slot has a picker in the control bar. The PC-1500
and PC-1500A have one slot, the PC-1600 has two. Some SC61860 models have one
or two slots ([which ones](09-models.md#the-sc61860-models)); theirs take
[RAM cards](#ram-cards), the others the modules below. A picker lists, from the top:

- **(empty)**
- The **battery-backed modules**: the bundled templates that fit this
  slot, your own templates, then your saved instances (here: "My
  programs").
- The **modules that are no media**: the CE-151, the CE-155, the CE-157 and the ROM
  modules, each where it fits the slot.

![The PC-1600 Slot 1 picker](images/05-slot-picker.png)

Choosing an entry plugs the module in at once, and the computer goes
through a power cycle, as when a module is plugged into the real one. The
memory is kept; the ROM then finds the changed memory and asks you to set
BASIC up again (`NEW0? :CHECK`), as on the real computer. A module change
leaves the other slot and the disk alone.

| Module | Models | What it is | Battery-backed |
|---|---|---|---|
| CE-151 | PC-1500/1500A, PC-1600 Slot 1 | 4 KB RAM | no |
| CE-155 | PC-1500/1500A, PC-1600 Slot 1 | 8 KB RAM | no |
| CE-157 | PC-1500/1500A, PC-1500D, PC-1501 | Kana module: 4 KB RAM and a ROM with katakana for the display and the CE-150 | no |
| CE-161 | PC-1500/1500A, PC-1600 Slot 1 or 2 | 16 KB RAM with a write-protect switch | yes |
| CE-1638 | PC-1500/1500A, PC-1600 | 128 KB banked RAM (hobbyist module) | yes |
| CE-163F | PC-1500/1500A, PC-1600 | 128 KB RAM and 128 KB flash (hobbyist module) | yes |
| CE-502B | PC-1500/1500A | "Statistics" program module (ROM) | – |
| CE-1600M | PC-1600 Slot 1 or 2 | 32 KB RAM | yes |
| CE-1601M | PC-1600 Slot 2 | 64 KB banked RAM | yes |
| 256K custom | PC-1600 Slot 2 | 256 KB banked RAM of no particular make, initialised: 32 KB expansion memory and the RAM disk S2: (220,160 bytes free) | yes |
| superRAM r4 | PC-1600 Slot 2 | 1 MB banked RAM by spellbound, blank: it is initialised with SRAMINIT.BIN, which comes with the module, not with Calc-U-1600 (its insert notice says so when you plug it in) | yes |

A module without a battery (the CE-151, the CE-155, the CE-157) loses its contents at
a Cold boot; a battery-backed one keeps them
([What differs by model](09-models.md)). Modules of your own design are
[module definitions](09-module-definitions.md).

With the **CE-157**, `CHR$` codes from &80 on are katakana: `PRINT CHR$ 177`
shows ア, and `LPRINT CHR$ 177` plots it on the CE-150. To type kana, use the
PC-1500D or the PC-1501: they have the key カナ
([Keys](02-getting-started.md#the-keyboard)). To start with the module, choose
**CE-150 + CE-157** under **Settings ▸ Models ▸ Startup preset**.
The module's ROM was dumped by [PockEmul](https://pockemul.com) and is used
with permission.

## RAM cards

The PC-1360 keeps programs and variables on RAM cards: it has no memory of
its own for them and shows only `*` without one. Slot 1 and slot 2 each
take one battery-backed card. The bundled cards, **RAM card 2 KB**, **4
KB**, **8 KB**, **16 KB** and **32 KB**, are empty templates; the startup
preset puts a 32 KB one into slot 1.

![The PC-1360 Slot 1 picker with the bundled RAM cards](images/04-ram-card-picker.png)

After you put in an empty card, the PC-1360 asks `RAM CARD S1 CLEAR O.K. ?`.
Press **Y**: the ROM sets the card up and shows `RUN MODE`. To keep what
you store on a card, use **Name & Save** ([below](#naming-and-saving)). A
Cold boot asks the same question, and Y then empties the card.

The **PC-1460** has no memory of its own either. Its one slot takes the same
cards, and with an empty one it asks `MEMORY ALL CLEAR O.K.?`: press **Y**.

The **PC-1475** has two slots like the PC-1360 and asks the same question. It
also takes a card of **64 KB**. As memory a card counts for at most 32 KB; as
a RAM disk the big one gives all it has:

1. Put **RAM card 32 KB** into slot 1 and **RAM card 64 KB** into slot 2, and
   answer the question with **Y**.
2. In RUN mode type `SET MEM "1"` and Enter: programs and variables stay on
   the card in slot 1.
3. Type `INIT "F:"` and Enter: the card in slot 2 is now the RAM disk `F:`,
   and what was on it is gone.

`DSKF 3` shows the free space, 58,624 bytes (28,160 on a 32 KB card).
`SAVE "F:NAME"`, `LOAD "F:NAME"` and `FILES "F:"` use the disk. **File ▸
Examples ▸ RAM disk** does the three steps for you.

The **PC-1350** and the **PC-1350J** run without a card, with 3070 bytes for
programs and variables. Their one slot takes the **8 KB** card (then 11,262
bytes) or the **16 KB** card (19,454 bytes); they ask nothing. BASIC then uses
the card and the built-in memory as one. `MEM "C"` keeps program and variables
on the card alone, so that you can take them along with it; `MEM "B"` joins the
two again.

## Program modules on the PC-1500

A **program module** holds a BASIC program and its reserve keys in memory
the computer can't write: Sharp's ROM modules such as the CE-502B, or a
CE-161 saved with **Write-protect** ([below](#write-protect-ce-161)). At
power-on the PC-1500's ROM looks for one in &0000–&6FFF: a page that
can't be written and starts with the byte &55 (a module header). How the
memory is used then depends on what it finds:

| PC-1500 with … | Reserve keys | BASIC after `NEW 0` | Variables | `MEM` (empty) |
|---|---|---|---|---|
| no module | &4008–&40C4 | &40C5 | down from &47FF | 1850 |
| a RAM module (CE-161 not protected) | &0008–&00C4 | &00C5 | down from &47FF | 18234 |
| a program module (CE-502B, protected CE-161) | in the module, &0008–&00C4 | &4000 | down from &47FF | 2047 |

On the PC-1500A the built-in RAM ends at &57FF, so every row has 4 KB
more and the variables start at &57FF (`MEM` 5946 without a module, 6143
next to a program module).

With a program module:

- **Your own program goes into the built-in RAM.** BASIC starts right at
  &4000, without the usual &C5 bytes in front, because the reserve area
  is in the module. Variables, also those of the module's program, live
  in the built-in RAM.
- **The reserve keys are the module's.** They come from the module and
  can't be changed while it is plugged in.
- **Start programs by label.** `RUN` starts the module's program, and DEF
  or `GOTO "label"` finds a label in either program. Line numbers don't
  cross over: `GOTO`, `LIST` or `GOSUB` with a number only find lines in
  the same program, otherwise ERROR 11. Give a program of your own a label
  and start it with DEF or `RUN "label"`.
- **Plugging in or pulling out costs the built-in RAM.** Either way the
  memory layout changes, the computer shows `NEW0? :CHECK`, and you type
  `NEW 0`. A program and variables in the built-in RAM are lost; the
  module's program and reserve keys are not. Choosing a module in the
  picker is plugging it in.

How the ROM recognizes a module, the header and the CE-161's `POKE` are
in the
[CE-161 program module notes](https://github.com/tinue/Calc-U/blob/main/products/calc-u-1600/docs/developer/CE-161-Program-Module.md).

## The floppy disk (PC-1600)

This drive is the PC-1600's; the SC61860 models with a disk drive port have the
[CE-140F](#the-floppy-disks-of-the-ce-140f). The CE-1600F floppy drive comes with the CE-1600P: plugging in the
plotter plugs in the drive, and unplugging it takes the disk out. Its row
in the control bar has:

![The disk picker](images/05-floppy-picker.png)

- **X:** (empty), **Blank** (not formatted), **Formatted** (ready to
  use), then your own templates and saved disks.
- **0/1** shows the side that is up and turns the disk over (eject, turn,
  insert).
- **Name & Save**, as for modules.
- **The lamp** lights while the drive is busy. Wait for it to go dark
  before you turn the disk over.

Switching the CE-1600P's ROM keeps the disk in the drive, the same side
up.

## The floppy disks of the CE-140F

The CE-140F of the SC61860 models has two rows of the same
controls in the control bar, **X:** and **Y:**, one per drive. A command
names the drive: `SAVE "X:HELLO"`, `FILES "X:"`, `COPY "X:*.*" TO "Y:*.*"`.
While Y: is empty, `Y:` means the disk in X:.

- Each side of a disk is a disk of its own, with room for 62,464 bytes in
  at most 48 files.
- `INIT "X:"` formats the side that is up. A **Blank** disk needs it, a
  **Formatted** one doesn't.
- While a folder is mounted as [host drive](09-host-drive.md), the folder
  is Y:, and the Y: controls are disabled.

The disk files are the CE-1600F's, so you can put a disk of one drive into
the other. Text and data files can be read on both. A program saved without
`,A` can't: the PC-1600 stores it differently.

## Naming and saving

The battery-backed modules, the RAM cards and the disks get **Name & Save**; the family's
rules for it, autosave and the save folder are in the
[shared part](../../../library/help/04-media.md). For Calc-U-1600:

![Name & Save](images/05-name-and-save.png)

- **Files.** A module is saved as `<name>.module.yaml`, a RAM card as
  `<name>.ramcard.yaml`, a disk as `<name>.floppy.yaml`, a cassette as `<name>.cassette.yaml` with `<name>.wav` in
  `Cassettes`. On the desktop each kind has its folder in the Calc-U folder
  (**Settings ▸ Folders**, default `~/Calc-U-1600`): `Memory modules`,
  `RAM cards`, `Floppies` and `Cassettes`. In the browser they are kept by the
  browser. The file formats are in
  [Media files](10-media-files.md) and the
  [module definition format](10-module-definition-format.md).
- **Disks of earlier versions.** Disk files are `sharp-floppy` version 3,
  the disks of every Calc-U product with a floppy drive; a disk of
  Calc-U-1600 0.9 is read as it is, and every write makes it version 3.
  A disk saved with 0.8 is not listed in the picker; convert it by hand
  as [From 0.8](10-media-files.md#from-08) says.
- **Editing a saved disk file.** To change a saved disk's file with
  another program, choose (empty) first, so that Calc-U-1600 doesn't
  write over your edit.

### Write-protect (CE-161)

For a module with a write-protect switch, the Name & Save dialog has a
**Write-protect** box. Ticked, the instance is saved with the switch set
to read-only, and it stays that way: the computer can read it but no
longer write to it. Saving it so goes through a power cycle, as plugging
in a module does. On the PC-1500 this turns a prepared CE-161 into a
program module, as in its manual: `NEW 256`, enter the program, run the
manual's fill program, `POKE 0,85,0,1,0,0,0,0,255`, then Name & Save with
the box ticked, and `NEW 0`.

## Opening a file

Drop a file on the window, or open it with Calc-U-1600 from your file
manager, and it is opened as what it is (the family's rules for opening files are in the
[shared part](../../../library/help/04-media.md)). A preset and a module,
disk or cassette file are told by their names; for the rest, what's inside the
file decides:

| The file holds | Opened as if by |
|---|---|
| a preset (`.pc1500`, `.pc1600`, `.pc1403h` and the other models' endings, or a line starting with `model:` or `family:`) | **File ▸ Load Preset…** ([Presets](06-presets.md)) |
| a module (`.module.yaml`), a RAM card (`.ramcard.yaml`), a floppy disk (`.floppy.yaml`) or a cassette (`.cassette.yaml`) | put into its place from where it lies and saved back there; a module only when it is clear which slot it goes into (the PC-1500's one slot, or a module that fits only one), a disk only while a floppy drive is there |
| a BASIC listing, or tokenized BASIC (`.bbin`) | **File ▸ Load Program…** ([BASIC programs](09-basic-programs.md)) |
| machine code with a CE-158 or PC-1600 header | **File ▸ Load Program…** ([Machine code](09-machine-code.md)) |
| a program of an SC61860 model: a tape image (`.tap`) or bare program lines (`.img`) | **File ▸ Load Program…** ([BASIC programs](09-basic-programs.md)) |
| machine code from a CE-140F disk (`SAVE M`) | **File ▸ Load Program…** ([Machine code](09-machine-code.md)) |
| machine code without a header, in a `.bin` file | **File ▸ Load Program…**, which asks for the address |
| an assembly source (`.asm`) with a `.machine` | assembled, then **File ▸ Load Program…** of the file it gives ([Machine code](09-machine-code.md)) |
| a cassette's sound file (`.wav`) of a PC-1500 (CE-150) or PC-1600 (CE-1600P) | by the file on the tape, as above; with several files you choose one |

Anything else, and a file over 1 MiB, is refused with a notice; the
**File** menu's dialogs have no size limit. A file
loads into the running computer, exactly like the menu item, so prepare
the computer the same way first (`NEW0` before a BASIC program, and so
on). In the browser a module, disk or cassette file is imported into the
saved media first.

On macOS you can also drop a file onto the Dock icon, or open it from the
Finder with **Open With ▸ Calc-U-1600**. On macOS, Windows and Linux,
double-clicking a preset (`.pc1500`, `.pc1600`, `.pc1403h` and the other
models' endings) opens it in Calc-U-1600.
