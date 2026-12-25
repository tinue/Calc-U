# What differs by model

[Models and machine control](../../../library/help/03-models-and-machine-control.md)
describes the model, the variant, Reset, Cold boot and the power cycle for
every product. This page says what they mean on the models of Calc-U-1600.

## The models

| Model | Processor | Memory | Display |
|---|---|---|---|
| PC-1500, PC-1500A | LH5801 | built in, and a module | 156 × 7 dots |
| PC-1600 | SC7852 (Z80) and LH5803 | built in, and two modules | 156 × 32 dots |
| PC-1403H | SC61860 | 32 KB | 24 characters |
| PC-1403 | SC61860 | 8 KB | 24 characters |
| PC-1401 | SC61860 | 4 KB | 16 characters |
| PC-1402 | SC61860 | 10 KB | 16 characters |
| PC-1421 | SC61860 | 4 KB | 16 characters |
| PC-1460 | SC61860 | a RAM card | 24 characters |
| PC-1360 | SC61860 | one or two RAM cards | 4 lines of 24 characters |
| PC-1350, PC-1350J | SC61860 | 4 KB, and a RAM card | 4 lines of 24 characters |
| PC-1261 | SC61860 | 10 KB | 2 lines of 24 characters |

A model whose ROM files are missing or damaged can't be chosen; the others
run.

## ROM variants

| Model | Variants | In the Machine menu |
|---|---|---|
| PC-1500 | ROM A01, A03 or A04 (the default) | **ROM Revision** |
| PC-1500A | one ROM, no choice | — |
| PC-1600 | ROM New (the default) or Old | **ROM Version** |
| PC-1360 | ROM 5 (the default) or 2, the older one | **ROM Version** |
| PC-1350, PC-1350J | ROM 1 (the default) or 0, the older one | **ROM Version** |
| PC-14xx, PC-1261 | one ROM, no choice | — |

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

On the PC-14xx, the PC-13xx and the PC-1261:

| | PC-14xx | PC-13xx, PC-1261 |
|---|---|---|
| **Reset** | the memory is kept; the computer is in CAL mode again | the memory and the RAM cards are kept; the computer is in RUN mode |
| **Power cycle** | the same | the same |
| **Cold boot** | the memory is emptied; the PC-1403H, PC-1403 and PC-1460 ask `MEMORY ALL CLEAR O.K.?` | the PC-1360 asks `RAM CARD S1 CLEAR O.K. ?`; Y empties the card. The PC-1350, PC-1350J and PC-1261 empty their memory without asking |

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
