# Preset sections of Calc-U-1600

The grammar of the preset format (format version 2), its comments, values
and references, and the keys and steps every product has are in the
family's [Reference](../../../library/help/10-reference.md). This page
lists what a preset of Calc-U-1600 holds: its header keys, its sections
and its steps, with the YAML of `bus-rom:` and `debug:`. How to use them is
in [Presets](06-presets.md).

## Header keys

| Key | Value |
|---|---|
| `format-version:` | `2` (required) |
| `model:` | a model of [What differs by model](09-models.md), and after a colon one of its ROMs: `PC-1600`, `PC-1600:old`, `PC-1360:2`; without one its default ROM; any case (required unless `family:` is given) |
| `family:` | in place of `model:`, for every model with the same ROM, by any of their names without a ROM: `PC-1403` is also for the PC-1403H. The models of one row in **Settings ▸ Models** are such a group |
| `preset-name:` | the short name a list shows once the preset is chosen; default: the file name without its extension |
| `description:` | one line for lists, menus and tooltips |
| `timeout:` | the longest wait for the computer to become idle between two items, in seconds of emulated time; default `3600` |
| `printer:` | `CE-150`, `CE-1600P[:new\|old]` (default new; PC-1600); `CE-126P` (SC61860 models) |
| `disk-drive:` | `CE-140F` (SC61860 models with a disk drive port) |
| `interface:` | `CE-158` (PC-1500, PC-1500A, PC-1600) |
| `slot-1:`, `slot-2:` | a module by `{ name: … }` (its module name) or `{ file: … }` (a `.module.yaml` file); `slot-2:` only on a model with two slots. On the SC61860 models a RAM card, by its name (`RAM card 32 KB`) or a `.ramcard.yaml` file |
| `slot-1-rom:`, `slot-2-rom:` | `{ file: … }`: a ROM file whose bytes replace the ROM of the module in that slot ([below](#slot-n-rom)); PC-1500, PC-1500A, PC-1600 |
| `host-drive:` | `{ folder: … }`: the folder of drive `S3:` (PC-1600), of `CSAVE` and `CLOAD` (PC-1500 models; together with `slot-1:` only when that is a [device](09-devices.md) that takes a folder), or `X:` or `Y:` (SC61860 models with a disk drive port; [The host drive](09-host-drive.md)) |
| `bus-rom:` | ROM files on the 60-pin connector ([below](#bus-rom)); PC-1500, PC-1500A, PC-1600 |
| `bus-device:` | a [device](09-devices.md) on the 60-pin connector, by `{ name: … }` or `{ file: … }`; PC-1500 models, PC-1600. `slot-1:` and `slot-2:` of these models take a device in the same way |
| `debug:` | the debugger's set-up of a project preset ([below](#debug)) |

Paths are relative to the preset; `~/` is your home folder.

## Sections

| Section | Value |
|---|---|
| `program:` | `file:` a BASIC listing (`.bas`), tokenized BASIC (`.bbin`), a cassette WAV, machine code with or without a header, or an assembly source (`.asm`, assembled as Load Program… does, its includes read beside it, in the same folder; with `.entry` it is started; `defines: { NAME: value }` gives its `NAME ?= …` constants their values; `machine:` and `mem:`, on the PC-1600 `mem1:` and `mem2:`, stand in for its `.machine` and `.mem`, `.mem1`, `.mem2` lines, `none` for no module); with `address:` (needed for headerless machine code) or `length:` (not on the PC-14xx and PC-13xx, which also take `.tap` and `.img` files). Or `text: \|` with the listing in the preset, loaded like a `.bas` file |
| `keys:` | a list of steps |

Both may appear any number of times, and are carried out in file order.

## Steps

`key:`, `type:`, `wait:`, `skip-wait:`, `let-it-finish:`, `full-speed:`,
`regular-speed:`, `expect:`, `not-expect:`, `screenshot:`, `sync-clock:`,
`trace:`, `elapsed-time:`, `cut-paper:`, `copy-paper:`, and the media steps `floppy:`,
`cassette:`, `eject:`, `saveas:` ([Presets](06-presets.md#media-steps)). The
debugger steps `pause:`, `pause-on-start:`, `step:`, `resume:` and
`debug-panel:` are not available on these models.

| Step | Value |
|---|---|
| `floppy:` | `{ name: … }` or `{ file: … }`, with `side: 0\|1` (default 0); PC-1600 with the CE-1600P, or a model with the CE-140F, whose drive Y: is `place: floppy-y` |
| `cassette:` | `{ name: … }` or `{ file: … }` (a `.cassette.yaml`); with the CE-150 (PC-1500, PC-1500A), the CE-1600P or the CE-126P |
| `eject:` | `floppy`, `floppy-y` or `cassette` |
| `saveas:` | `place:` (`slot-1`, `slot-2`, `floppy`, `floppy-y`, `cassette`), `as:` (`live` or `template`), `protected: true` (CE-161 only), and `name:` or `file:` |
| `expect:`, `not-expect:` | text in one line of the display; `\\` for a backslash, `\xHH` for a character outside ASCII; `/…/` a regular expression |
| `sync-clock:` | sets the computer's clock from your computer's (PC-1500, PC-1500A, PC-1600) |
| `switch:` | `power on` or `power off`: the POWER switch of the SC61860 models, on the PC-1261 the slide switch's OFF and back; `slide off`, `slide run`, `slide pro` or `slide rsv`: the slide switch of the PC-1261 |

**Key IDs** of the PC-1500, PC-1500A and PC-1600: a single letter, digit, or `+ - * / = ( ) .`; `enter`,
`space`, `cl`, `mode`, `shift`, `def`, `sml`, `rcl`, `rsv`, `off`, `up`,
`down`, `left`, `right`, `f1`–`f6`, and `on` (or `break`); on the PC-1600
also `ctrl`, `kbii` and `bs`.

### Key IDs of the SC61860 models

| Keys | PC-14xx | PC-13xx | PC-1261 |
|---|---|---|---|
| Letters and digits | the character | the character | the character |
| `+ - * / = . ,` | `plus`, `minus`, `mul`, `div`, `eq`, `dot`, `comma` | the same | the same, without `comma` |
| `( )` | `lpar`, `rpar`; on the PC-1421 `rm`, `mplus` | `lpar`, `rpar` | — |
| `: ;` | — | `colon`, `semicolon` | — |
| ENTER, SPACE, BRK | `enter`, `spc`, `brk` | the same | the same |
| SHIFT, DEF | `shift`, `def` | the same | the same |
| SML | `sml` (PC-1403H, PC-1403, PC-1460, PC-1475) | `sml` | — |
| LOCK | `lock` (PC-1460) | — | — |
| Clear | `cce` (C·CE) | `cls` | `cce` (CL) |
| Mode | `basic`, `cal` | `mode` | `run`, `pro`, `rsv`, `mode` |
| Cursor | `up`, `down`, `left`, `right` | the same | the same |
| INS, DEL | — | `ins`, `del` | — |
| Calculator | `sign` (+/−), `pow`, `sqrt`, `sq`, `recip`, `exp`, `xm` (x→M), `rm`, `mplus`, `sin`, `cos`, `tan`, `hyp`, `ln`, `log`, `deg`, `hex`, `stat`, `fse`; on the PC-1421 only `sign`, `pow`, `sqrt`, `recip`, `xm`, `rm`, `mplus` | — | — |
| Financial | `fin-n`, `fin-i`, `pv`, `pmt`, `fv`, `pct`, `amrt`, `p1p2`, `acc`, `comp`, `cfi`, `cst`, `sel`, `mar` (PC-1421) | — | — |

`run`, `pro` and `rsv` leave the slide switch of the PC-1261 at that position.
`mode` moves it between RUN and PRO, after `shift` to RSV.

OFF is no key on these models but the POWER switch (`switch: power off`), on
the PC-1261 a position of the slide switch (`switch: slide off`).

## slot-N-rom

While a ROM module is being developed, its bytes come from the build:

```yaml
slot-1: { file: module.module.yaml }     # decode, banking, the ROM's size
slot-1-rom: { file: build/module.bin } # what the ROM holds
```

- It needs a module in the same slot, a ROM module of one region
  ([module definition format](10-module-definition-format.md)).
- The file is exactly the region's size, and it is read each time the
  preset is loaded.
- Such a module is never saved: no autosave, no Name & Save, and a
  `saveas:` of that slot fails.

## bus-rom

A list of ROM files on the 60-pin connector, for developing a ROM
extension. A bus ROM shadows a built-in ROM at the same place.

```yaml
bus-rom:
  - file: build/ext.bin
    bank: 7          # PC-1600 system bus, page B, bank 4–7
  - file: ext1500.bin
    address: &8000   # PC-1500 connector, or the PC-1600's LH5803 side
    me: 1            # optional: ME1 (default ME0)
    pv: 1            # optional: only while PV is 0 / 1
    pu: 0            # optional: only while PU is 0 / 1
```

Each item has `file` and either `bank` (4–7, PC-1600 only) or `address`
(&0000–&FFFF). `me`, `pv` and `pu` (0 or 1) go with `address` only. A
`bus-rom:` given twice refuses the preset, as any header key.

## debug

What a debug session loads, builds and starts on the computer this preset
sets up ([Debugger](07-debugger.md)). Loading the preset for use, not for
debugging, does nothing with the block beyond reading it.

```yaml
debug:
  program:
    bin: build/memtest.bin
    listing: build/memtest.dbg.json
    cpu: lh5801
    address: &7C01
    after: stopOnEntry
  symbols: [build/memtest.sym]
```

| Key | Meaning |
|---|---|
| `program` | The program to load: `bin`, `listing` (cuasm's debug info, `.dbg.json`), `symbols`, `cpu` (`lh5801`, `z80`, `lh5803` or `sc61860`), `address`, `entry`, `after` (`stopOnEntry`, `call` or `none`; default `none`), `cleanStart` (default `true`), and the bank qualifiers `bank`, `me`, `pu`, `pv` |
| `listings` | Listings of code that isn't loaded (ROM): a path, or `{ path, cpu, bank, me, pu, pv }` |
| `symbols` | Symbol tables: a path, or `{ path, cpu, bank, me, pu, pv }` |
| `romSources` | A folder, or a list of folders, with ROM sources ([Debugger](07-debugger.md#setup)) |
| `command` | A BASIC line typed to start the code: in place of the program's `CALL`, or, without a program, once the computer is set up |
| `boot` | `debug`: run the power-on under the debugger (the preset's hardware only; no `program` or `command`) |
| `reset` | `none` (default), `reset` or `allReset`: a Reset or a Cold boot that stops at the reset vector; the start-up runs from there under the debugger |
| `stopOnEntry` | Stop right after the debugger attaches (after a reset: before the first instruction) |

On the SC61860 models, `listings` and `symbols` take `bank` only,
and `program` takes no bank qualifier
([Debugger](07-debugger.md#the-sc61860-models)).

Numbers (`address`, `entry`, `bank`, `me`, `pu`, `pv`) follow the number
rule (`&`, `0x` or `$` for hex); an `entry` may also be a symbol.
