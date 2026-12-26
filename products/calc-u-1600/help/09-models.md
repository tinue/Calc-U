# What differs by model

[Models and machine control](../../../library/help/03-models-and-machine-control.md)
describes the model, the variant, Reset, Cold boot and the power cycle for
every product. This page says what they mean on the models of Calc-U-1600.

## The models

| Model | Processor | Memory | Display |
|---|---|---|---|
| PC-1500, PC-1500A, PC-1500D, PC-1501 | LH5801 | built in, and a module | 156 × 7 dots |
| PC-1600 | SC7852 (Z80) and LH5803 | built in, and two modules | 156 × 32 dots |

A model whose ROM files are missing or damaged can't be chosen; the others
run.

## The SC61860 models

<!-- generated: models (tools/gen_models.py) -->

| Model | Memory of its own | RAM cards | Display | ROM versions | Disk drive port | Asks |
|---|---|---|---|---|---|---|
| PC-1261 | 10 KB | — | 2 lines of 24 characters | one | — | — |
| PC-1350 | 4 KB | one slot, 8 or 16 KB | 150 × 32 dots | 1, 0 | — | — |
| PC-1350J | 4 KB | one slot, 8 or 16 KB | 150 × 32 dots | 1, 0 | — | — |
| PC-1360 | none | two slots, 2, 4, 8, 16 or 32 KB | 150 × 32 dots | 5, 2 | yes | yes |
| PC-1401 | 4 KB | — | 16 characters | one | — | — |
| PC-1402 | 10 KB | — | 16 characters | one | — | — |
| PC-1403 | 8 KB | — | 24 characters | one | yes | yes |
| PC-1403H | 32 KB | — | 24 characters | one | yes | yes |
| PC-1421 | 4 KB | — | 16 characters | one | — | — |
| PC-1460 | none | one slot, 2, 4, 8, 16 or 32 KB | 24 characters | one | yes | yes |
| PC-1475 | none | two slots, 2, 4, 8, 16, 32 or 64 KB | 2 lines of 24 characters | one | yes | yes |

<!-- end generated -->

A display of 150 × 32 dots shows 4 lines of 24 characters. Of several ROM
versions the first is the default, the others are older. The **disk drive
port** takes the CE-140F floppy drive and a folder as a drive. A model that
**asks** wants to know after a Cold boot whether to clear the memory
([The first steps](02-getting-started.md#the-first-steps-on-an-sc61860-model)).

## ROM variants

| Model | Variants | In the Machine menu |
|---|---|---|
| PC-1500 | ROM A01, A03 or A04 (the default) | **ROM Revision** |
| PC-1500A, PC-1500D, PC-1501 | one ROM (A04), no choice | — |
| PC-1600 | ROM New (the default) or Old | **ROM Version** |
| SC61860 models | [by their number](#the-sc61860-models); most have one ROM and no choice | **ROM Version** |

Which ROM a model starts with is a setting
([Default models](08-settings.md#default-models)).

The CE-1600P has its own ROM, New (the default) or Old: **Machine ▸
CE-1600P ROM** while the CE-1600P is plugged in
([The plotters](05-peripherals.md#the-plotters)).

## Reset, power cycle and Cold boot

Each of them ends when the machine is ready for keys again.

| | PC-1500, PC-1500A | PC-1600 |
|---|---|---|
| **Reset** | the reset button: the memory is kept | the reset button: the internal memory is kept |
| **Power cycle** | switched off and on again: all memory is kept | the same |
| **Cold boot** | the machine's own memory is emptied, as taking the batteries out would (the PC-1500 has no ALL RESET of its own) | the internal memory is emptied: the PC-1600's ALL RESET |

On the SC61860 models:

| | SC61860 models |
|---|---|
| **Reset** | the memory and the RAM cards are kept; the PC-14xx are in CAL mode again, the others in RUN mode |
| **Power cycle** | the same |
| **Cold boot** | the memory is emptied. A model that asks does it after your answer (`MEMORY ALL CLEAR O.K.?`; the PC-1360 and the PC-1475 `RAM CARD S1 CLEAR O.K. ?`, where Y empties the card) |

**Memory modules.** A Reset and a power cycle keep what is in a module. A
Cold boot also empties a RAM module that has no battery of its own (CE-151,
CE-155), as the real device would; a battery-backed module (CE-161,
CE-1638, CE-163F, CE-1600M, CE-1601M, 256K custom, superRAM r4, and your own with
`battery: true`) keeps its content.

**The clock.** The PC-1500, PC-1500A and PC-1600 have one. After a Reset or a Cold boot the calculator's clock is set
from your computer. A Reset of the PC-1500 or PC-1500A first puts it back
to 1 January 2000; a Reset of the PC-1600 leaves it.

## What causes a power cycle

A power cycle is what the real machine needs to find a changed module or
peripheral, because its ROM looks for them at power-on. It happens when:

- you choose a module in a slot picker (also the empty slot);
- you attach or detach a peripheral (CE-150, CE-158, CE-1600P); the
  CE-126P and the CE-140F need none;
- you mount or unmount a folder as a drive (PC-1600,
  [A folder as a drive](09-host-drive.md));
- you Name & Save a CE-161 with its write-protect switch set: the module
  then reads as a program module.

The memory is kept. When the layout of the memory changed on a PC-1500,
PC-1500A or PC-1600, the ROM finds it and asks you to set BASIC up again: the calculator shows
`NEW0? :CHECK`, and you type `NEW 0`, as on the real device. On a PC-1500,
plugging a program module in or out moves BASIC's program area
([Media](04-media.md)).

## A model switch

A model switch gives you a fresh machine with no modules and no
peripherals, cold booted. The startup preset of its group
([Settings](08-settings.md#startup-presets)) is applied straight after the
switch. Reset, Cold boot and a model switch stop whatever runs (a preset, a
load).
