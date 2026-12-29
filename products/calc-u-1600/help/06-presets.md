# Presets for Calc-U-1600

What a preset is, its header, its steps, waiting, `expect:` and startup
presets are the family's; the [shared part of this chapter](../../../library/help/06-presets.md)
describes them. This part covers what a preset of Calc-U-1600 holds: its
models and hardware, its programs, its steps, the examples and the
startup presets. The full list of the product's keys is
[Preset sections](10-preset-sections.md).

The file name ends with the model:

<!-- generated: models (tools/gen_models.py) -->

`.pc1261`, `.pc1350`, `.pc1350j`, `.pc1360`, `.pc1401`, `.pc1402`, `.pc1403`,
`.pc1403h`, `.pc1421`, `.pc1460`, `.pc1475`, `.pc1500`, `.pc1500a`, `.pc1500d`,
`.pc1501` and `.pc1600`.

<!-- end generated -->

## The smallest preset

```yaml
format-version: 2
model: PC-1500A
keys:
  - key: cl
  - type: NEW0
  - key: mode
  - type: PRINT "HELLO"
```

`key:` presses keys by their IDs, one after the other (`- key: shift up
up`); `type:` types a line, then ENTER. Everything after `type: ` is typed
as written, `#` and quotes included, so a `#` in BASIC (`PRINT #1`) stays.

A `type:` text can also take the computer's date and time, typed as
digits when the step runs: `{{ year }}`, `{{ month }}`, `{{ day }}`,
`{{ hour }}`, `{{ minute }}` and `{{ second }}`. `:0N` pads a value
with zeros to N digits, so `- type: D$="{{ day:02 }}.{{ month:02 }}.{{ year }}"`
types `D$="01.12.2026"` on 1 December 2026. The layout is always the
one the preset writes, never the computer's own date format, so a
program reading it gets the same on every computer.

## Adding hardware

```yaml
format-version: 2
model: PC-1600:new            # a model, and after a colon one of its ROMs
printer: CE-1600P:new         # CE-150 | CE-1600P[:new|old] (PC-1600)
slot-1: { name: CE-1600M }    # a bundled or saved module, by name
```

- **Models and ROMs** are in [What differs by model](09-models.md); without a ROM
  the default one runs.
- **Names** are Sharp's, with the hyphen, in any case: `CE-1600P`,
  `ce-1600p`.
- **By name or by file:** `slot-1: { name: … }` names a module,
  `slot-1: { file: … }` a `.module.yaml` file. Paths are relative to the
  preset; `~/` is your home folder.
- **PC-1500, PC-1500A, PC-1500D and PC-1501:** there is only `slot-1:`.
- **CE-158:** `interface: CE-158` (not together with the CE-1600P).
- **A folder as a drive:** `host-drive: { folder: … }`
  ([The host drive](09-host-drive.md)); on the PC-1500 models not together
  with `slot-1:`.
- **A device of your own:** `slot-1:`, `slot-2:` or `bus-device:` with
  `{ name: … }` or `{ file: … }` ([Devices of your own](09-devices.md)).
- **Nothing plugged in:** leave the key out.

A floppy disk and a cassette are steps, since they change while the computer
runs ([below](#media-steps)).

### The SC61860 models

```yaml
format-version: 2
model: PC-1403H
printer: CE-126P              # every SC61860 model
disk-drive: CE-140F           # those with a disk drive port
keys:
  - key: y                    # answers MEMORY ALL CLEAR O.K.?
  - floppy: { name: Formatted }
program:
  text: |
    10 LPRINT "HELLO"
    20 END
keys:
  - key: basic                # from CAL to RUN mode
  - type: RUN
  - type: SAVE "X:HELLO"
```

- **Answer the question first.** A preset builds a computer whose memory
  is empty, and [some models](09-models.md#the-sc61860-models) ask
  `MEMORY ALL CLEAR O.K.?` or `RAM CARD S1 CLEAR O.K. ?`. Press Y in a `keys:`
  section before the `program:`. The other models ask nothing.
- **RAM cards:** `slot-1: { name: RAM card 32 KB }`, and
  `slot-2:` on a model with two slots. A model with no memory of its own can't
  run anything without a card ([sizes and slots](09-models.md#the-sc61860-models)).
- **A folder as a drive:** `host-drive: { folder: … }` on the models
  with a disk drive port.
- **Mode keys:** `basic` and `cal` on the PC-14xx, `mode` on the PC-13xx; on the PC-1261 `run`,
  `pro` and `rsv` move the slide switch to that position.

## Loading a BASIC program

```yaml
format-version: 2
model: PC-1600
keys:
  - key: mode
  - type: NEW0
program:
  file: hanoi.bas             # converted and written straight into memory
keys:
  - key: mode
  - type: RUN
```

- **On an SC61860 model** a program loads in any mode and replaces
  the one in memory; no `NEW` is needed.
- **Before a `program:` section** on the other models, leave the computer in PRO mode after
  `NEW0`, as above, and switch to RUN mode afterwards. For a PC-1500
  program on the PC-1600, type `MODE1` first; for a program module,
  `INIT"S1:","P"` and `TITLE"S1:"`. The loader follows MODE and `TITLE`,
  as Load Program… does.
- `file:` works like **File ▸ Load Program…**
  ([Loading a BASIC program](09-basic-programs.md)) and is fast: the file
  is a `.bas` listing, a tokenized `.bbin`, a cassette WAV, or on an
  SC61860 model a tape image (`.tap`). What the
  file holds decides how it is loaded, as when you drop it on the window.
- `text: |` holds the listing in the preset itself and loads it as
  `file:` loads a `.bas` file. Empty lines and lines that start with `#`
  are left out:

  ```yaml
  program:
    text: |
      10 PRINT "HELLO"
      20 GOTO 10
  ```

## Machine code

```yaml
program:
  file: game.bin
  address: &7C01              # needed if the file has no header
# length: &200                # load only part of the file
```

An assembly source is assembled and loaded the same way. `machine:` and
`mem:` (on the PC-1600 `mem1:` and `mem2:`, one per slot) stand in for its
`.machine` and `.mem` (`.mem1`, `.mem2`) lines, so one source serves
several machines and modules; `mem: none` is no module. `defines:` sets the constants it declares
with `?=`:

```yaml
program:
  file: memtest.asm           # .machine pc1500 in the source
  machine: pc1500a            # here the PC-1500A: its ML area, &7C01
# mem: ce155                  # or a module, in place of its .mem
```

- **Numbers:** `&`, `0x` or `$` makes a number hex; without one it is
  decimal. This holds for every number in a preset.
- **Files with a header** (PC-1600, CE-158) bring their own address.
- **PC-1600:** the loader places the code the way Load Program… does,
  by MODE, `TITLE` and the address: in MODE 1 `address:` is an LH5803
  address. Switch MODE or `TITLE` in a `keys:` section first.
- **Auto-run:** if the header has an auto-run address, the preset types
  `CALL` for you and waits until the code returns.
- **PC-14xx:** `CALL` needs RUN mode, and these models start in CAL. For
  code that starts itself, press `basic` in a `keys:` section first.
- **INSPECTOR:** a preset builds a new machine, so it empties the
  INSPECTOR first. Then, as after Load Program…, it shows what was loaded and
  how to start it (again); for an assembly source in the words of its
  `.usage` lines.

More on machine code is in [Machine-code programs](09-machine-code.md).

## Media steps

| Step | What it does |
|---|---|
| `- floppy: { name: Formatted }` | Puts a disk into the CE-1600F (PC-1600 with the CE-1600P) or drive X: of the CE-140F, by `name:` or `file:`, with `side: 0` or `1` (default 0) |
| `- floppy: { name: Formatted, place: floppy-y }` | The same for drive Y: of the CE-140F |
| `- cassette: { file: mytape.cassette.yaml }` | Puts a cassette into the cassette recorder of the CE-150 (PC-1500, PC-1500A), the CE-1600P or the CE-126P, by `name:` or `file:` |
| `- eject: floppy` / `- eject: cassette` | Takes the disk or the cassette out; `floppy-y` is drive Y: |
| `- saveas: { place: slot-1, as: live, name: My module }` | Name & Save the module in slot 1 into your save folder. `cassette` saves the cassette, `floppy` and `floppy-y` a disk; on the PC-1460 and the PC-13xx it saves the RAM card (`slot-2` too, on a model with two slots) |
| `- saveas: { place: slot-1, as: template, name: My module }` | The same, saved as a template |
| `- saveas: { place: slot-1, as: live, protected: true, name: My ROM }` | The same, with the module's write-protect switch on (the CE-161; not a disk) |
| `- saveas: { place: slot-2, as: template, file: Module.module.yaml }` | Saves to that file, next to the preset (`.module.yaml` for a module, `.ramcard.yaml` for a RAM card, `.floppy.yaml` for a disk); the name is the file name |

A preset that prepares a module and a disk and saves both as templates
next to itself, and the preset that uses them:
[make_diskworks_media.pc1600](https://github.com/tinue/Calc-U/blob/main/products/calc-u-1600/examples/pc1600/dwx/make_diskworks_media.pc1600)
and [DiskWorks.pc1600](https://github.com/tinue/Calc-U/blob/main/products/calc-u-1600/examples/pc1600/dwx/DiskWorks.pc1600).

## Calc-U-1600's steps

Besides the [family's steps](../../../library/help/06-presets.md#steps):

| Step | What it does |
|---|---|
| `- expect: 11834` | Stops the preset with an error unless one line of the display contains that text. A backslash is written `\\`, a character outside ASCII `\xHH` (its code); between slashes (`/ERROR 1\b/`) the text is a regular expression |
| `- sync-clock:` | Sets the computer's clock from your computer's. Put it last: a preset runs at full speed, so the clock runs ahead. For the models with a clock (PC-1500, PC-1500A, PC-1600) |
| `- switch: power off` / `on` | Moves the POWER switch of a PC-14xx or PC-13xx, or switches a PC-1261 off and on |
| `- switch: slide pro` | Moves the slide switch of the PC-1261 to `off`, `run`, `pro` or `rsv` |

The debugger steps of the family (`pause:`, `pause-on-start:`, `step:`,
`resume:`, `debug-panel:`) are not available on the Sharp models.

**Key IDs for `key:`:** a single letter, digit, or `+ - * / = ( ) .`;
`enter`, `space`, `cl`, `mode`, `shift`, `def`, `sml`, `rcl`, `rsv`,
`off`, `up`, `down`, `left`, `right`, `f1`–`f6`, and `on` (or `break`);
on the PC-1600 also `ctrl`, `kbii` and `bs`. The SC61860
models have [their own IDs](10-preset-sections.md#key-ids-of-the-sc61860-models).

## The examples

The presets Calc-U-1600 comes with are under **File ▸ Examples**, by
name, in groups. The menu has the examples for the models with the same ROM
as the one that runs:

| Models | Examples |
|---|---|
| PC-1500, PC-1500A | Plotter: Lissajous on the CE-150. Machine code: a memory test of the PC-1500A |
| PC-1600 | BASIC: Hanoi, the Towers of Hanoi. Plotter, on the CE-1600P: Lissajous, Rectangles in four pens, a globe, a biorhythm chart and a character chart |
| every SC61860 model | Printer: a year's calendar on the CE-126P |
| PC-1403H, PC-1403, PC-1401, PC-1402 | Printer: also the character set of the CE-126P |

An example keeps the model that runs, unless it is for one of them only: on a
PC-1500 the memory test switches to the PC-1500A. Every
example, also those not bundled, is in the
[examples folder](https://github.com/tinue/Calc-U/tree/main/products/calc-u-1600/examples)
of the source repository; download it to open the files with **File ▸
Load Preset…**, with a model of its folder (`pc1500`, `pc1600`, …) running.

## Startup presets

**Settings ▸ Models** sets one preset per group of models with the same ROM
([Settings](08-settings.md#startup-presets)). Each list offers the startup presets
the product comes with, each by its name; **Choose…**
takes a preset file of your own (in the browser, with the files it
names; [Startup presets](../../../library/help/06-presets.md#startup-presets)).
Write your own with `family: PC-1500` and it starts both the PC-1500 and the
PC-1500A; with `model:` it starts only the model it names. A model switch starts with no modules and no peripherals, so a
startup preset is how a model gets its usual hardware.

The PC-1600's bundled startup preset:

1. plugs in the CE-1600P, with the bundled Formatted disk in the drive, a
   CE-1600M in slot 1 and a CE-1601M in slot 2;
2. formats and splits the CE-1601M as a RAM disk (`INIT"S2:","F"`,
   `INIT"S2:","M"`);
3. sets up `COM1:` at 9600 baud, 8 bits, no parity, 1 stop bit and no
   handshake (`SETCOM "COM1:",9600,8,N,1,N,N`, then `OUTSTAT`,
   `SNDSTAT "COM1:",28`, `RCVSTAT "COM1:",28` and `INIT "COM1:",8192`;
   [COM ports](09-com-ports.md) explains them);
4. puts `SAVE"COM1:"@` and `LOAD"COM1:"@` on the F1 and F2 keys;
5. shows the free memory, then sets the clock.

This is what it leaves on the LCD:

![What the PC-1600's startup preset leaves on the LCD](images/08-default-pc1600.png)
