# Machine-code programs

**File ▸ Load Program…** opens a `.bin` file, an assembly source (`.asm`,
below), or a machine-code file on
a cassette WAV (see [BASIC programs](09-basic-programs.md#fast-loading-a-cassette-wav)),
and writes it into the calculator's memory. It runs the code only where
the file's header names where to start. The PC-14xx, the PC-13xx and the PC-1261 have
[their own section](#on-the-pc-14xx-the-pc-13xx-and-the-pc-1261). On a
PC-1600 the calculator's MODE and the program area `TITLE` selects decide
where it goes and which CPU it is for; Calc-U-1600 never changes them. What
happens next depends on the file:

```mermaid
flowchart TD
    F["File ▸ Load Program… (.bin)"] --> H{"Header?"}
    H -->|"PC-1600 header (16 bytes)"| Z["Z-80 code, address known"]
    H -->|"CE-158 header (27 bytes)<br/>PC-1500/1500A, or a PC-1600 in MODE 1"| L["LH5801 code, LH5803 address known"]
    H -->|none| D{"MODE (PC-1600)"}
    D -->|"MODE 0"| DZ["dialog: Z-80 address"]
    D -->|"MODE 1"| DL["dialog: LH5803 address"]
    Z --> P["target: &C000-&FFFF internal RAM;<br/>&8000-&BFFF the module of the selected program area"]
    L --> P
    DZ --> P
    DL --> P
    P --> B["INSPECTOR:<br/>NEW that protects the code, how to start it"]
    B --> C{"start address in the header?"}
    C -->|yes| R["started with its CALL / XCALL"]
    C -->|no| N["not started: see the program's documentation"]
```

A file without a header needs a load address. The dialog proposes the
start of the selected program area (on a stock PC-1600 &C0C5, with a RAM
module in slot 2 &80C5 there). On a PC-1600 the dialog says
which address space it expects: in MODE 0 a Z-80 address (Z-80 code is
assumed), in MODE 1 an LH5803 address as on a PC-1500 (LH5801 code is
assumed; the internal RAM is &4000-&7FFF there). For every address that
holds, the dialog says where the code goes: the internal RAM, a module, or
the work area. An address in the work area (&F000-&FFFF, LH5803
&7000-&7FFF) is allowed with a warning that says what lies there. Many
programs live at the top, in the area of the CE-1F01A bar-code reader pen
(&FF40-&FFFF); `CLOCK.BIN`, for example, loads at &FF3A and so also covers
part of the WAKE$ strings. The PC-1500A's machine-code area &7C01 is
PC-1600 system work area, one reason the PC-1600 is compatible with the
PC-1500 only.

![Load address for a file without a header](images/06-start-address.png)

On a PC-1500, a load that meets a byte that is not RAM writes nothing. After loading, Calc-U-1600 adds two things to the INSPECTOR's text, where they stay while you work:
- which `NEW` keeps BASIC from overwriting the code: `NEW "S0:",size` in
  MODE 0, `NEW &addr` the PC-1500 way in MODE 1, `NEW "S1:",size` for code
  in a selected program module;
- how to start it. A file whose header names a start address (other than
  0 or &FFFF) has been started already, with `CALL` for Z-80 code, `XCALL`
  for LH5801 code. Any other file names no start: the INSPECTOR says so and
  where the first byte is, which is often, but not always, where the code
  starts. See the program's documentation; nothing is typed for you.

![The advice after loading a PC-1600 program](images/06-loaded.png)

**Assembly sources.** Load Program… (and a drop) also takes an assembly
source (`.asm`) written for cuasm, Calc-U-Asm's assembler, which
Calc-U-1600 has built in. It assembles the source as `cuasm` would and loads
the file that gives, exactly as above: the source's `.machine pc1600` (with
`.cpu z80`) gives a PC-1600 file, `.machine pc1500` or `pc1500a` (or
`pc1600` with `.cpu lh5801` or `lh5803`) a CE-158 file; `.entry` names where
it starts. `.machine` names each model the program runs on
(`.machine pc1500, pc1500a`): a source for other models than the one
running is refused, and says which it is for. The ROM's names are
built in: `.include "PC1600.inc"` (or `PC1500.inc`, `CE158.inc` and the
others of the SDK) needs no file. Other files it includes are read from its
folder, so keep all of a program's files in one folder, without subfolders
(in the browser it has only itself, so put everything into the one file).
On Windows, a source on a network path (`\\server\…`, and WSL's
`\\wsl.localhost\…`) cannot be assembled: assembling is supported on
macOS and Linux, on Windows through WSL with the project on a Windows drive. A source that does not assemble, or that has no `.machine`, is
refused with cuasm's first message, which says the line and what is wrong,
and how many more there are; all of them go to the app log. A source that says how to start it, with `.usage` lines
(`.usage "X=[number of passes]: CALL &{ENTRY},X"`), gets these lines,
values filled in, in the INSPECTOR, in place of the `NEW` and the `CALL`;
with `.entry` it is started all the same, so leave `.entry` out of a
program that must not start on its own.

To load code into a program module, select it first (`TITLE"S1:"`); to load
several files in one go, use a preset: its `program:` section takes
machine code and assembly sources too ([Preset sections](10-preset-sections.md)).

**Debugging.** With the debug server on (**File ▸ Settings… ▸ Developer**),
VS Code can attach to Calc-U-1600 and debug the program. It can build, load
and start the program; stop at breakpoints in your `.asm` source; step
through it; and show registers and memory. It also works for ROM code. See
[Debugger](07-debugger.md).

## On the PC-14xx, the PC-13xx and the PC-1261

**File ▸ Load Program…** takes these files with SC61860 code:

| File | Load address | Start address |
|---|---|---|
| a CE-140F disk file (`SAVE M`, or `sde convert`'s `.ce140f.bin`), under any name | in the file | in the file, if it was saved with one |
| a tape image of `CSAVE M` (`.tap`) | in the file | none |
| an assembly source (`.asm`) with `.cpu sc61860` and a `.machine` | its `.org` | its `.entry` |
| code without a header (`.bin`) | you give it | none |

The code must lie in the model's memory, or nothing is written:

| Model | Memory |
|---|---|
| PC-1403H | &8000–&FFFF |
| PC-1403 | &E000–&FFFF |
| PC-1401, PC-1421 | &3800–&47FF |
| PC-1402 | &2000–&47FF |
| PC-1460 | the RAM card, up to &FFFF |
| PC-1360 | the RAM cards, up to &FFFF |
| PC-1350, PC-1350J | &6000–&6FFF, and the RAM card below it: from &4000 (8 KB) or &2000 (16 KB) |
| PC-1261 | &4000–&67FF |

After loading, the INSPECTOR says how to keep BASIC off the code and how to
start it. For three bytes at &8030 on a PC-1403H:

1. In RUN mode, type `POKE &FF01,&33,&80`. BASIC then starts at &8033,
   right after the code.
2. In PRO mode, type `NEW`. This erases the BASIC program.
3. In RUN mode, type `CALL &8030`.

On the PC-1401, PC-1402 and PC-1421 the `POKE` goes to &46E1, on the PC-1350 and PC-1350J
to &6F01, on the PC-1261 to &66E1. Type the two
statements one by one: joined with `:` they are ERROR 1.

Code with a start address is started for you with its `CALL`. That needs
RUN mode, so press **BASIC** first on a PC-14xx in CAL mode.
