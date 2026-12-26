# Debugger on the Sharp models

The family's debugger (running and paused, traces) is described in
[Debugger](../../../library/help/07-debugger.md). The Calc-U-1600 window
has no run-control buttons: you pause and step from the debugger in VS
Code, and **Machine ▸ Resume** resumes. This page covers what Calc-U-1600
adds: debugging machine code from VS Code, and the INSPECTOR panel.

Calc-U-1600 can debug machine code while it runs, from VS Code:
- LH5801 code on the PC-1500 and PC-1500A;
- Z80 (SC7852) and LH5803 code on the PC-1600;
- SC61860 code on the SC61860 models.

You get breakpoints (with conditions, hit counts and log messages), data
breakpoints on memory, stepping by line or by instruction, registers,
memory, disassembly, and your `.asm` source.

This page first covers the one-time installation and setup, then four ways
of working:
1. [Developing your own program](#1-developing-your-own-program)
2. [A program found online](#2-a-program-found-online)
3. [Developing a ROM extension](#3-developing-a-rom-extension)
4. [Firmware analysis](#4-firmware-analysis)

The examples are for the PC-1500 and the PC-1600;
[The SC61860 models](#the-sc61860-models) says what is different on those. The [Reference](#reference) lists the views,
breakpoints, expressions and every key. The [INSPECTOR](#the-inspector) at the end shows what is in the
machine right now, without a debugger.

```mermaid
flowchart LR
    subgraph IDE["VS Code"]
        ext["Calc-U Debugger extension<br/>configurations, builds, commands"]
    end
    subgraph Project["your folder"]
        asm[".asm source"]
        preset["project preset (optional)<br/>.calcu/debug.pc1600 / .pc1500a"]
    end
    subgraph App["Calc-U-1600"]
        dap["debug server<br/>127.0.0.1:32168"]
        machine["emulated machine"]
    end
    asm -- "cuasm" --> bin["program + debug info"]
    ext -- "Debug Adapter Protocol" --> dap
    preset -. "machine set-up + debug: block" .-> dap
    bin -.-> dap
    dap --> machine
```

---

## One-time installation

**1. Turn the debug server on.** In **File ▸ Settings… ▸ Developer**, tick
**Let VS Code connect** (`[debug] dap-enabled`, see
[Settings](08-settings.md)). The **Port** is 32168 by default (1024 to
65535), and the **Status** line says whether the server is listening and
whether a debugger is attached. Alternatively, start Calc-U-1600 with
`--dap 32168`: that turns the server on for that run only and leaves the
settings alone. A port outside 1024 to 65535 is reported, and the server
stays off for that run.

**Without a window.** The harness `calcu`, which you build from the source
repository ([Building](https://github.com/tinue/Calc-U/blob/main/docs/Building.md)),
serves a debugger too: `calcu --product c1600 serve --dap 32168`. It has no
wall clock: while VS Code has the machine running, emulated time passes as
fast as the computer allows. A session that stops at breakpoints repeats
exactly; a pause by hand lands wherever the machine got to.

**The harness in Calc-U-1600.** `Calc-U-1600 --serve` runs the same harness
without a window, on the ROMs and examples Calc-U-1600 carries: it reads one
command per line on standard input and writes one JSON reply per line, like
`calcu --product c1600 --json serve`, so test scripts need only Calc-U-1600
installed. On a Mac the program is `Calc-U-1600.app/Contents/MacOS/Calc-U-1600`.
Its command `about` names the release and the ROMs the machine runs on. The
commands are in the [harness protocol](https://github.com/tinue/Calc-U/blob/main/docs/formats/harness.md).

**2. Install the extension.** Calc-U Debugger is part of
[Calc-U-SDK](https://github.com/tinue/Calc-U-SDK) and brings the assembler
Calc-U-Asm, the include files and the commented ROMs with it. Download
`calcu-debug-<version>.vsix` from the
[latest release](https://github.com/tinue/Calc-U-SDK/releases/latest), then
choose **Install from VSIX…** in the menu (three dots) of VS Code's
Extensions view.

To have `cuasm` on the command line too, install from a clone instead. You
need `git`, `python3`, `curl` and VS Code's `code` command on the `PATH` (with
Rust's `cargo`, cuasm is built from source; without it, its release is
downloaded):

```sh
git clone https://github.com/tinue/Calc-U-SDK.git && cd Calc-U-SDK
./install.sh                         # cuasm, and the extension, Calc-U Debugger
```

Then reload the VS Code window. Run `./install.sh` again after updating the
clone. The extension is installed for your user, so it works in every folder;
cuasm runs inside it, so builds need nothing else. The extension's own
manual is the
[Calc-U Debugger Manual](https://github.com/tinue/Calc-U-SDK/blob/main/docs/debugger/manual.md).

**3. The language comes with it.** The extension gives `.asm` files the
`cuasm` language: syntax colouring, breakpoints by clicking next to a line,
and errors in the Problems view while you type. If another extension has
taken `.asm` files, choose *cuasm* in the status bar's language picker, or
set `"debug.allowBreakpointsEverywhere": true` in your VS Code settings.

---

## Setup

The extension's settings are in VS Code's user settings (**Settings ▸
Extensions ▸ Calc-U Debugger**, or `settings.json`):

| Setting | What it is | Default |
|---|---|---|
| `c1600.port` | the debug server's port | `32168` |
| `c1600.romListings` | ROM listings that every session loads | none |
| `c1600.romSymbols` | ROM symbol tables that every session loads | none |
| `c1600.romSources` | folders with ROM sources of your own, besides the SDK's | none |

The [Calc-U Debugger Manual](https://github.com/tinue/Calc-U-SDK/blob/main/docs/debugger/manual.md#33-settings)
lists its other settings (edit and continue, checks while typing).

**ROM sources** show the firmware's annotated disassembly whenever you step
into the ROM, without assembling anything. They come with Calc-U-SDK
(`machines/pc1600/disasm/` and `machines/pc1500/disasm/`), and the VS Code
extension always looks there; `c1600.romSources` adds folders of your own:

```jsonc
"c1600.romSources": ["~/my-rom-sources"]
```

The debugger looks through the folders for cuasm sources (`.asm` files) and takes the ones
made from the ROMs your machine runs: each file names its ROM dump by its
MD5, and so does every ROM of Calc-U-1600. Where the assembler's debug info
`X.dbg.json` (`cuasm --debug`) sits beside `X.asm` and was made from it as
it is now, it places every line, tables and texts too; otherwise the
addresses in the source's comments do (`; AAAA  <bytes>`, as `cuasm disasm` writes them). So the
PC-1500's A01, A03 or A04 ROM, the PC-1600's new or old one, each version of
an SC61860 model's, and the CE-150,
CE-158 and CE-1600P ROMs where they are attached each get their own file.
The routines' labels name the code in the Call Stack and the
Disassembly view. A line shows only while its bytes are in memory, so a
bank that isn't switched in never shows its source.

**Disassembly on the fly.** Where neither a listing nor a ROM source covers
the code, a step still lands on a source: a disassembly of the routine
around the instruction, made on the spot (named by its address, e.g.
`C00E.asm`, or by a label you gave; on the PC-1600's Z80 with the bank it
is in, e.g. `4021 (bank 3a).asm`, and it shows only while that bank is).
It ends at the routine's first jump or return after the instruction, since what
follows need not be code. You can set breakpoints in it like in any source. It
stays the same document while you work in it.

**ROM listings** give source lines and names of ROM code in every session
from an assembler's listing of your own. The ROMs Calc-U-1600 runs need
none: their ROM sources (above, from Calc-U-SDK's `machines/*/disasm/`, with
the `X.dbg.json` beside each source) already give their lines and names. A
listing is for ROM code you assembled yourself: cuasm's debug info
(`X.dbg.json`, `cuasm --debug`). List it in your settings with the CPU and
the bank it lives in:

```jsonc
"c1600.romListings": [
  { "path": "~/my-rom/MYROM.dbg.json", "cpu": "z80", "bank": 0 }
]
```

A listing that doesn't match the machine's memory (another ROM variant, for
example) is reported and not used, so a listing for the other model does no
harm.

---

## 1. Developing your own program

You work in the program's own folder. *Create Debug Project…* sets it up
once, and from then on F5 builds, loads and starts it.

**Create the project.** Open a folder in VS Code, then run
**Calc-U-1600: Create Debug Project…** from the Command Palette. Choose
*PC-1600 program* or *PC-1500A program* and a name. The extension makes a
folder of that name with:

| File | What it is |
|---|---|
| `main.asm` | a small program that runs: it shows HELLO, WORLD! until a key is pressed |
| `.gitignore` | the build outputs |

No launch configuration is needed: with `main.asm` open, F5 is *Debug
current file* ([use case 2](#2-a-program-found-online)). It runs on the
plain machine the extension brings, or on the folder's **project preset**
when there is one: `.calcu/debug.pc1600` or `.calcu/debug.pc1500a` next to
the source. A project preset is an ordinary preset ([Presets](06-presets.md)),
so you can also open it in Calc-U-1600 (**File ▸ Load Preset…**). A PC-1600
one that keeps BASIC off the program area looks like this:

```yaml
format-version: 2
model: PC-1600

keys:
  - key: mode
  - type: NEW0
  - key: mode
```

Add memory modules, a printer or anything else a preset can hold, and every
debug session starts on that machine. A `debug:` block in it decides what
is loaded instead ([use case 3](#3-developing-a-rom-extension)); Calc-U-1600
ignores the block when loading the preset.

**Debug.** Press **F5** with `main.asm` open. The extension assembles it
with cuasm; problems show in the Problems view (also while you type). Then
Calc-U-1600 does a clean start: it applies the preset, loads the program,
types its `CALL` and stops at its first line. The program goes to
Calc-U-1600 in memory: a debug session writes no files.

**Change and reload.** With the session running, a saved edit goes into the
machine at once, in place; the Calc-U Debugger Manual says when it refuses one
([Edit and continue](https://github.com/tinue/Calc-U-SDK/blob/main/docs/debugger/manual.md#31-edit-and-continue)).
**Restart** in the debug toolbar (`Cmd+Shift+F5` / `Ctrl+Shift+F5`)
assembles the source again, does the same clean start and loads the new
program without ending the session. Breakpoints move with the code. If the
source has an error, the session goes on with the old program.

```mermaid
sequenceDiagram
    participant You
    participant VS as VS Code
    participant App as Calc-U-1600
    You->>VS: F5 / Restart
    VS->>VS: assemble (cuasm)
    VS->>App: attach / restart, with the program
    App->>App: clean start: project preset
    App->>App: load the program, bind its debug info
    App->>App: type CALL (or command)
    App-->>VS: stopped at the entry
```

**Where the program goes.** A headerless `.bin` loads at its listing's
lowest address, the source's `.org`. On the PC-1600, where it ends up also
follows the calculator's MODE and the program area its `TITLE` selects. The
PC-1500A template uses &7C01, the machine-language area BASIC never uses.
The PC-1600 template uses C0C5H, the start of the BASIC program area: fine
while there is no BASIC program. To keep BASIC off your code, put a `NEW`
that reserves it into the preset's `keys:`: on the PC-1500 `NEW &addr` (the
first address after your program), on the PC-1600 `NEW "S0:",n` (n bytes
from the start of the area). When you load a program by hand,
**File ▸ Load Program…** shows the exact `NEW` for it
([Machine-code programs](09-machine-code.md)).

**LH5803 code on the PC-1600.** LH5801 code can also run on the PC-1600's
LH5803. Write it with `.cpu lh5803` and give the program `cpu: lh5803` and
its LH5803 address. The debugger starts it with `XCALL`, the PC-1600's BASIC command
for LH5803 code, and stops on the LH5803 thread.

**A program called with arguments.** The debugger types `CALL` only for a
program whose source gives `.entry`. A program without it, such as one
started with `CALL &7C01,X`, is loaded only: the DEBUG CONSOLE shows its
`.usage` lines, and you start it yourself on the calculator. Put a
`.breakpoint` line into the source (`.breakpoint START`, several addresses
separated by commas, or several lines), and the debugger stops there the
first time the program reaches it:

```asm
        .usage      "X=[number of passes]: CALL &{START},X"
        .breakpoint START
```

**Starting it differently.** In the `debug:` block:
- `entry: START` starts at a symbol (or an address) instead of the default;
- `command: CALL &C0C5,X` types that line instead of the plain `CALL`, e.g.
  to pass a variable to the program (also without `.entry`);
- `after: call` starts the program without stopping; `after: none`, the
  default, only loads it. The program starts only once VS Code has set your
  breakpoints, so a breakpoint at its first lines is not missed.

---

## 2. A program found online

You collect programs (typically `.bin` files) in one folder, have an AI
agent disassemble each into an `.asm` file, and then want to step through
them. You don't want a configuration per program.

**Debug the file in the editor.** Open the folder, open one `.asm` file, and
press **F5**. The first time for each file, VS Code asks **Select debugger**:
choose *Calc-U-1600*. The source's `.machine` line names the model; if it names
several, VS Code asks which one. The session assembles the file, loads it at
its `.org` into a plain machine, and stops at the address its `.entry` names.
Without `.entry`, the program is loaded only.

If the folder has a `launch.json`, F5 starts the configuration selected in the
Run and Debug view instead. *Debug current file on PC-1600 (cuasm)*, *… on
PC-1500A (cuasm)* and *… on PC-1500 (cuasm)* are in that view's list in every
folder, under *Calc-U-1600*.

**Give one program its own machine.** Some programs need more than a plain
machine: a memory module, a printer, their data, or a `NEW` that reserves
their memory. Put a preset with the program's name next to it:
`DATABROS.pc1600` next to `DATABROS.asm`. *Debug current file* uses the
first preset it finds:

```mermaid
flowchart TD
    start["Debug current file:<br/>FOO.asm"] --> a{"FOO.pc1600 / .pc1500a / .pc1500<br/>next to it?"}
    a -- yes --> useA["use it"]
    a -- no --> b{"debug.pc1600 / .pc1500a / .pc1500<br/>in .calcu/ next to it,<br/>or in the workspace folder?"}
    b -- yes --> useB["use it"]
    b -- no --> useC["a plain machine<br/>(bundled with the extension)"]
```

**Tips for disassembled code.**
- Ask the agent to keep the original load address as `.org`, to name the
  model with `.machine` and to name the entry point with `.entry`.
- **Don't overwrite the original.** The build task (*Run Build Task*,
  `cuasm: build current file`) writes `<name>.bin` next to the source. On a Mac disk, `DATABROS.bin` and `DATABROS.BIN` are the same
  file, so building `DATABROS.asm` next to the original `DATABROS.BIN`
  replaces it. Give the disassembly its own name (`DATABROS-dis.asm`) or keep
  it in a subfolder, then compare the rebuilt `.bin` with the original to
  check that the disassembly is complete.
- Restart assembles the file the session started with, even if another
  file is in focus.

---

## 3. Developing a ROM extension

A ROM extension (like Calc-U-1600's own host drive ROM) isn't loaded into
RAM and called. It is plugged into the machine before power-on, and its
code runs from the ROM's own module handling or from BASIC commands. The
debugger supports that too.

**Create the project.** **Calc-U-1600: Create Debug Project…** offers two
ROM targets:

| Target | What you get |
|---|---|
| *PC-1600 ROM extension* | a minimal ROM module (ID, jump table, reset entry) in page 1, bank 6 of the 60-pin connector |
| *PC-1500 ROM extension* | `RENUM`, a new BASIC command in a ROM at &8800 on the 60-pin connector (see [the example below](#example-renum-on-the-pc-1500)) |

Each gets `main.asm`, `.gitignore` and its machine in `.calcu/` (`debug.pc1600`
or `debug.pc1500a`), whose paths are relative to `.calcu/`. With `main.asm`
open, F5 builds the ROM and starts that machine.

**Plugging the ROM in.** The project preset's `bus-rom:` puts your `.bin`
on the 60-pin connector ([Preset sections](10-preset-sections.md)):

```yaml
format-version: 2
model: PC-1600

bus-rom:
  - file: ../main.bin
    bank: 6                 # PC-1600 system bus: page 1 (4000H-7FFFH), bank 4-7

debug:
  boot: debug
  listings:
    - path: ../main.dbg.json
      cpu: z80
      bank: 6
```

On the PC-1500 (or the PC-1600's LH5803 side), a bus ROM has an `address:`
instead of a `bank:`, and it can be limited to one PV / PU state with
`pv:` / `pu:`, like the CE-158's ROM. Each clean start reads the file again,
so F5 and Restart always run your latest build. Calc-U-1600 doesn't need
restarting.

**Replacing a bundled ROM.** A bus ROM takes precedence over a built-in
device's ROM at the same place. To work on a new version of the host drive
ROM, for example:

```yaml
format-version: 2
model: PC-1600
host-drive: { folder: files }   # the drive itself: its I/O stays Calc-U-1600's
bus-rom:
  - file: build/hostdrive.bin
    bank: 7                 # your build replaces the bundled bank-7 ROM
```

**Getting into the code.** A real ROM extension is rarely called directly.
It usually adds BASIC commands: the firmware finds the extension at
power-on, activates its commands, and the commands run the extension's
machine code. The `debug:` block has two ways to reach that code:
- **`command:`** types a BASIC line once the machine is up: one of your new
  commands (`RENUM 100,,10` in the PC-1500 template), or `FILES "S3:"` for a
  file device. Set a breakpoint in the code behind it, press F5, and it
  stops there.
- **`boot: debug`** runs the power-on under the debugger. The preset only
  sets the machine up; then the debugger switches it on, with your
  breakpoints armed. That's how you debug a module's reset or
  initialisation, which runs before BASIC's prompt appears. The preset's
  `keys:` are skipped in this mode, and a `program` or `command` is refused.

```mermaid
flowchart LR
    subgraph normal["normal clean start"]
        p1["preset: machine + bus ROMs"] --> b1["boot to the prompt<br/>(no breakpoints)"] --> k1["keys:"] --> c1["command: typed<br/>breakpoints armed"]
    end
    subgraph boot["boot: debug"]
        p2["preset: machine + bus ROMs"] --> r2["power on"] --> b2["boot runs under the debugger<br/>breakpoints armed"]
    end
```

**Restart** in a ROM project rebuilds the ROM and does the whole set-up
again: power-on with the new ROM, listings read again, `command` typed (or
the boot run under the debugger).

### Example: RENUM on the PC-1500

The *PC-1500 ROM extension* template is a complete extension: it adds
`RENUM [new][,[old][,step]]` to PC-1500 BASIC, the PC-1600's command for
renumbering a program. The PC-1500 ROM looks for such modules by itself, so
the command works like a built-in one: typed, abbreviated as `REN.`, with
the usual error messages.

1. **Create it.** Open a folder, run **Create Debug Project…**, and
   choose *PC-1500 ROM extension*. You get `main.asm` and
   `.calcu/debug.pc1500a`.
2. **Look at the module.** The top of `main.asm` is what the firmware looks
   for: the `55H` at &8800, the power-on entry `INIT` at &880A, an index by
   first letter, and the keyword table with `RENUM`'s code and address. The
   comments say what each byte means.
3. **Set a breakpoint and press F5.** Put one on `RENUM` (the first
   instruction of the command) or on `RENFIX` (where the references are
   rewritten). F5 builds the ROM, starts a PC-1500A with it, enters the
   sample program from `.calcu/debug.pc1500a` and types `RENUM 100,,10`. The
   debugger stops at your breakpoint. Step through it, and watch the
   program area in memory (it starts at the address in &7865).
4. **Look at the result.** Continue, switch to PRO mode and `LIST`: the
   lines are now numbered 100, 110, … and every `GOTO`, `GOSUB`, `THEN` and
   `RESTORE` was changed to match. `RUN` (in RUN mode) still prints 3, 2, 1
   and DONE.
5. **Change it.** Edit `main.asm`, then **Restart**: the machine starts
   again with the new ROM and runs `RENUM` again.
6. **Debug the power-on.** Add `boot: debug` to `debug:` (and remove
   `command:`), set a breakpoint on `INIT`, and press F5: the firmware calls
   `INIT` while it starts up.

How the firmware finds a keyword module, and what each field of the table
does, is in [PC-1500 keyword modules](09-keyword-modules.md).

**ROM modules in a memory slot.** A ROM in a memory module (the PC-1500's
module slot, or the PC-1600's Slot 1 or Slot 2) needs two things: a module
definition (`.module.yaml`, see [Module definitions](09-module-definitions.md)
and [the format](10-module-definition-format.md)) that says how the module
decodes, and your `.bin` for what the ROM holds. The module's ROM region
carries a placeholder, so the definition loads on its own:

```yaml
    content: rom
    initial-content:
      blocks:
        - offset: 0x0000
          encoding: addressed-hex
          bytes: |
            $0000: FF...          # placeholder: the preset's slot-1-rom: replaces it
```

The project preset plugs the module in and puts your build into its ROM:

```yaml
slot-1: { file: module.module.yaml }     # or slot-2: on the PC-1600
slot-1-rom: { file: build/module.bin } # read at every clean start
```

The `.bin` must be exactly the ROM's size, so pad it to the full size. Calc-U-1600
never saves such a module back. There is no template for slot modules.

A PC-1500 *BASIC* program module (header, reserve area, program, &FF fill,
closing `65279 END` line) follows Sharp's layout in
[CE-161-Program-Module.md](https://github.com/tinue/Calc-U/blob/main/products/calc-u-1600/docs/developer/CE-161-Program-Module.md#program-modules-in-general);
the system ROM finds it by its &55 header at power-on.

---

## 4. Firmware analysis

You study the calculator's own ROM, in any folder.

**Debug the ROM's reset.** Run **Calc-U-1600: Debug ROM Reset** from the
Command Palette. It uses whatever machine Calc-U-1600 runs, does a Cold boot
and stops before the first instruction: E000 on the PC-1500, 0000 on the
PC-1600's Z80. Step from there, or set breakpoints and continue. Without a
debug session, the command starts one; during a session, it does the Cold boot
in that session.

**With source.** With the [ROM sources or ROM listings](#setup) in your
settings, you step through the disassembly's source, and you can set a function breakpoint on a
routine by name (`SCANMODS`, say). Listings of banked ROM need their bank
qualifier (`bank:` on the PC-1600, `pv:` / `pu:` on an LH580x), so a
breakpoint in them stops only while that bank is selected.

**A particular machine.** To study the firmware with a printer, a module or
a floppy disk attached, give the configuration a preset. Add a configuration
to the folder's `launch.json`:

```jsonc
{
  "type": "c1600", "request": "attach", "name": "Firmware with CE-1600P",
  "sdkVersion": "0.9.0",
  "preset": "${workspaceFolder}/with-plotter.pc1600",
  "reset": "reset", "stopOnEntry": true
}
```

---

## The SC61860 models

The same debug server on the same port debugs these models, with the same
configuration type `c1600`. The steps above apply to them too, with these
differences:

| | SC61860 models |
|---|---|
| The source's CPU and model | `.cpu sc61860`, and `.machine` with the model in small letters without its hyphen: `.machine pc1403h`; for the PC-1350J `pc1350` |
| `cpu` in a `debug:` block | `sc61860` |
| Thread in the Call Stack | `SC61860` |
| Bank qualifier `bank` | the ROM bank at 4000–7FFF, by the numbers in the table below |
| `me`, `pu`, `pv`, `bus-rom:`, `slot-1-rom:` | not on these models |
| Frames of the Call Stack | the instructions run before a stop are recorded only while a breakpoint, a data breakpoint or a step is active |

The ROM banks of each model, as `bank` takes them:

<!-- generated: models (tools/gen_models.py) -->

| Models | `bank` |
|---|---|
| PC-1360, PC-1475 | `0x00` to `0x07` |
| PC-1403, PC-1403H | `0x08` to `0x0b` |
| PC-1460 | `0x00` to `0x03` |
| PC-1261, PC-1350, PC-1350J, PC-1401, PC-1402, PC-1421 | none: no ROM banks |

<!-- end generated -->

*Step Into* on a call between two ROM banks stops in the routine it calls, and
*Step Out* right after the call: the ROM's own bank switching runs through.
*Step Into (Verbose)* stops in it.

A small program that debugs on the PC-1403H, at the start of its memory:

```asm
        .cpu     sc61860
        .machine pc1403h
        .org     0x8030
        .entry   START
START:  lii      0x12
        rtn
```

The [Calc-U Debugger Manual](https://github.com/tinue/Calc-U-SDK/blob/main/docs/debugger/manual.md)
has a tutorial on the PC-1403H. The annotated ROMs of these models are in
Calc-U-SDK too (`machines/pc1403/disasm/`, `machines/pc1460/disasm/`, `machines/pc1360/disasm/`,
`machines/pc1350/disasm/`, `machines/pc1261/disasm/`).

---

## Reference

### What you see in VS Code

- **Call Stack:** one thread per CPU: `LH5801` on the PC-1500; `Z80 (SC7852)`
  and `LH5803` on the PC-1600, where the CPU that owns the bus is marked
  `[bus]`. A stop always stops both CPUs and names the one that caused it.
  - **Frame 0** is the live state.
  - **Frames 1–20** are the last 20 instructions that CPU executed, newest
    first, e.g. `C0EE  call KEYGET`. Like frame 0, each shows the registers
    *before* its instruction ran, and its source line if it has one; what an
    instruction did shows in the next newer frame (or the live state). An
    interrupt shows as `interrupt at …`, with the registers at the point it
    interrupted. After a data breakpoint, frame 1 is the instruction that
    made the access. The history is always recorded, so it is there even
    when you attach after something went wrong.
- **Variables ▸ Registers:** the selected frame's registers, plus *Flags*
  and, for the live frame, *Banks* (PC-1600 page banks, or PU/PV).
- **Source:** frame 0 always has one: your listing's line, the ROM source's
  ([setup](#setup)), else a disassembly made on the fly, so the editor stays
  on the instruction the CPU stands on after a step or a breakpoint.
- **Disassembly:** right-click a frame ▸ **Open Disassembly View**; a step by
  instruction there stays in it.
- **Memory:** VS Code shows memory in Microsoft's Hex Editor extension
  (`ms-vscode.hexeditor`), which it offers to install the first time.
  - **Open it:** while paused, hover over a 16-bit register or a Watch entry
    and click **View Binary Data**. A Watch entry can be any address or
    expression, e.g. `0x7600` or `x+0x10`.
  - **Offsets** count from the address you opened. To see real addresses,
    open it from a Watch entry `0`; then **Cmd+G** (Go to offset) jumps
    anywhere.
  - **Edit** in *Replace* mode (status bar, or **Hex Editor: Switch Edit
    Mode**), then save (**Cmd+S**). An insert or a delete can't be saved;
    undo it with **File: Revert File**.
  - **Which CPU:** memory opens as the selected frame's CPU sees it. Select
    an LH5803 frame to see the PC-1600's LH5803 side.
  - Device registers that a read would disturb (the UART, a module's I/O
    window) show as unreadable.
- **Title bar:** the window shows *Paused (debugger)* while the machine is
  paused, whoever paused it; **Machine ▸ Resume** runs it again (also
  without VS Code).

### Stepping

- **Step into / over / out** work by source line. In the Disassembly view
  they work by instruction.
- **Step over** a call (`SJP`, `VEJ`, `VMJ`, `CALL`, `RST` and the
  conditional forms) runs until the stack is back where it was, even when a
  `VMJ`'s inline parameters move the return address.
- **Step out** runs until a return (`RTN`, `RTI`, `RET` …) leaves the
  current routine.
- A long step (over a slow ROM call) keeps the window responsive.

### Breakpoints and expressions

- **Source, function and instruction breakpoints** take a condition
  (`A == 0x10 && [0x7A00] != 0`), a hit count (`5`, `>= 5`, `% 3`) and a log
  message (`X={X}`).
- **Function breakpoints** name a symbol from a listing or symbol table, and
  stop on the CPU that listing belongs to, only while its bank qualifier
  holds.
- **Data breakpoints** watch memory reads and/or writes. Instruction fetches
  don't trigger them. The machine stops right after the instruction that
  made the access. Registers can't be watched; use a conditional breakpoint.
- **Breakpoints stop only while the debugger runs the machine.** A preset, a
  load or a normal boot never stops on one. Use `boot: debug` for code that
  runs at power-on.
- **Expressions** (conditions, Watch, hovers, the Debug Console, register
  edits) accept registers and flags in any case (`PC`, `CF`, `zf` …), listing symbols,
  `[addr]` (byte), `w[addr]` (word, in the CPU's byte order), `#[addr]` (a
  byte of an LH580x's ME1), and C operators.
- **Assembling in the Debug Console** (while stopped): `asm 0xC100 ld a, 5; ret`
  writes the instructions at once and shows their bytes; `asm 0xC100` alone
  takes a line at a time until an empty line or `.`; `asm undo` (or
  `asm undo all`) writes the old bytes back. The CPU is the selected
  thread's (`cpu=z80u` for the Z-80's undocumented instructions); listing
  symbols and a block's labels work as names; `bank=3a`, `pu=1`, `pv=0`
  after the address choose where it writes. ROM and I/O (ME1, the
  Z-80's ports) are refused, nothing written.

### Listings

- **Formats:** cuasm's debug info (`X.dbg.json`, `cuasm --debug`), which
  names each line's file and line, its paths relative to the `.dbg.json`;
  and `.SYMBOLS:` tables (`HHHH name` per line, `cuasm --sym`). A source
  written for another assembler is converted first:
  `cuasm convert --from sc61|sdas|tasm|zasm X.asm -o Y.asm`.
- **Checked against memory.** A listing whose bytes don't match memory is
  reported and not used for source: the wrong build, or another ROM variant.
  A frame whose bytes no longer match its line (self-modifying code) shows as
  disassembly.
- **Bank qualifiers** tie a listing, and its breakpoints, to a memory state.
  A qualifier that can never hold for the listing's code is reported and the
  listing isn't used: a plain `bank: 3` for code in 4000–7FFF (give `3a` or
  `3b`), or `3a` / `3b` anywhere else.

| Qualifier | Meaning |
|---|---|
| `bank` | PC-1600 Z80: the page bank 0–7 selected for the address; page B's (4000–7FFF) bank 3 is one ROM chip with two halves, `3a` (P1-B3) and `3b` (the hidden BASIC ROM P1-B3B), which port 3DH switches |
| `me` | LH580x: ME0 or ME1 (code always runs from ME0, so `me: 1` is for data) |
| `pu`, `pv` | LH580x: the PU / PV flip-flops, for code in banked ROMs |

### The `debug:` block and launch configurations

A launch configuration and a project preset's `debug:` block take the same
keys. With `project`, the block supplies whatever the launch configuration
leaves out, and the configuration's own keys win. `program` merges key by
key, and the configuration's `listings`, `symbols` and `romSources` add to the block's
(the extension sends the `c1600.romListings` / `romSymbols` settings
there, and the `c1600.romSources` folders join the configuration's
`romSources`). The project is read again at every restart.

Numbers (`address`, `entry`, `bank`, `me`, `pu`, `pv`; `bank` also takes
`3a` and `3b`) follow the preset
rule in both places: `&`, `0x` or `$` makes a number hex, a bare number is
decimal. So `address: &C0C5` and `"address": "0xC0C5"` are the same
address; `C0C5` without a prefix is refused (for `entry` it can still be a
symbol). A launch configuration may also give a plain JSON number, which is
decimal.

| Key | Meaning |
|---|---|
| `project` | (launch configuration only) a project preset: it sets the machine up, and its `debug:` block gives the rest |
| `preset` | a preset for the clean start; default: the model's startup preset from the settings, else a Cold boot |
| `model` | without a preset, or with one that has `family:`, the model to debug on, by its full name (`PC-1600`, `PC-1403H`); default: the one that runs |
| `program` | the program to load: `bin`, `listing` (the `.dbg.json`), `symbols`, `cpu` (`lh5801` / `z80` / `lh5803`), `address`, `entry`, `after` (`stopOnEntry` / `call` / `none`; default `none`), `cleanStart` (default `true`), bank qualifiers |
| `listings` | listings of code that isn't loaded (ROM): a path, or `{path, cpu, bank, me, pu, pv}` |
| `symbols` | `.SYMBOLS:` tables: a path, or `{path, cpu, bank, me, pu, pv}` |
| `romSources` | a folder, or a list of folders, with ROM sources ([setup](#setup)) |
| `command` | a BASIC line typed to start the code: in place of the program's `CALL`, or, without a program, once the machine is set up |
| `boot` | `debug`: run the power-on under the debugger (the preset's hardware only; no `program` or `command`) |
| `reset` | `none` (default) / `reset` / `allReset`: a Reset or a Cold boot without the boot, starting at the reset vector |
| `stopOnEntry` | stop right after attaching (after a reset: before the first instruction) |

The VS Code extension adds these keys:

| Key | Meaning |
|---|---|
| `build` | `{assembler: cuasm, file, inMemory}`: assemble this file before the session and on Restart; with `inMemory` (*Debug current file* sets it) the program goes to Calc-U-1600 in memory, nothing is written |
| `buildTask` | a task to run instead, e.g. a Makefile target from `tasks.json` |
| `currentFile` | `pc1600` / `pc1500a` / `pc1500`: debug the `.asm` in the editor (use case 2) |
| `port` | the server port, if not `c1600.port` |
| `sdkVersion` | the format of the configuration, `0.9.0`; the extension refuses a configuration without it or with an older one, and offers to delete it |

The preset sections for ROM development, `bus-rom:` and `debug:`, are listed
with the other sections in [Preset sections](10-preset-sections.md).

### Limitations

- The PC-1600's vertical banks (port 28H, module banks 1 and up) can't be
  used as a bank qualifier.
- ME1 can't be written from the debugger; on both machines it is I/O.
- No stepping backwards.
- One debugger at a time: a second session is refused while one is attached.
  **File ▸ Settings… ▸ Developer ▸ Disconnect** drops the attached one; the
  calculator runs on.
- The Web frontend has no debug server.

---

## The INSPECTOR

The INSPECTOR panel shows what is in the machine right now, as text you can
select and copy (while text is selected, **Edit ▸ Copy Screen** reads
**Copy Log Selection** and copies it). Its text gets smaller to fit the
panel's width, down to 7 pixels; a narrower panel scrolls sideways. To step through a program or set breakpoints, use the
debugger above.

![The INSPECTOR after Pointers](images/09-debug-panel.png)

- **Pointers:** the BASIC and system work-area variables, in groups:
  program, errors and BREAK, variables and stacks, mode and system. Flags
  are decoded (MODE 0/1, RUN/PRO, TRON …). At the end are the derived
  figures, worked out the way the ROM works them out: `MEM`, the program
  size, the machine-language reserve, the variables. On the PC-1600 there
  are also the program areas (`TITLE`, `ADTBL`, S1/S2 with their free
  space), the file buffers, and the SC7852's stack pointer. On a PC-1500 a
  CE-150 or CE-158 adds its own variables.
- **Memory ▾:** tables of the memory.
  - **Inventory:** every ROM and RAM in the machine, built in, in the
    memory slots and on the 60-pin connector, with its size, banks and where
    the CPUs see it.
  - **Z80 View** (PC-1600): what pages A–D of the SC7852 show at the moment,
    with the bank registers and SLOTMAP.
  - **LH5803 View** / **LH5801 View:** the LH5803's (PC-1600) or LH5801's
    (PC-1500) address space at the moment: RAM, display RAM, the peripheral
    ROM window at the current PU/PV, and the I/O in ME1. On the PC-1600 it
    also shows what the LH5803 sees at 0000–3FFF for each kind of work: for
    a PC-1500 statement or `XPEEK`, the program's bank in MODE 1 and in
    MODE 0 whatever the Z-80 left mapped; for functions and arithmetic,
    always what the Z-80 left mapped. Under the table it says whether
    `MODE 1` would be accepted right now, or why it would get ERROR 110.
  - **BASIC Area:** the BASIC area from bottom to top: on the PC-1600 the
    banks it is made of, in `ADTBL` order, with the header,
    machine-language reserve, program, free space and variables in each
    bank.
  - **Program Areas** (PC-1600): S0, S1 and S2 with their start, end, limit
    and free space, and which one `TITLE` selects.
  - **Disk Areas** (PC-1600): the RAM disks S1: and S2:, where they sit in
    the module (on S2: which vertical banks), and what the boot sector says.
  - **Physical RAM:** each RAM chip and what each part of it holds, for
    example "S0: program", "RAM disk S2:" or "unused".
- **Dump ▾:** hex dumps of the BASIC area, a program module's area (S1, S2),
  a RAM disk (S1:, S2:), and on the PC-1500 the machine-language area
  7C00–7FFF. An entry that doesn't apply right now is greyed out.
- **SC61860 models:** Memory has **Inventory**, **SC61860 View** (what the
  processor sees at the moment, with the selected ROM bank) and **BASIC
  Area**; Dump has the BASIC area, the program, the system RAM, the display
  RAM and the processor's internal RAM. The PC-1360 and the PC-1475 have no views yet: there
  the INSPECTOR shows only what was loaded and the run log.
- **Module YAML:** the memory module in each slot, as an `initial-content:`
  block for a module definition (see
  [Module definitions](09-module-definitions.md#a-module-with-content-already-on-it)).
  Disabled on the SC61860 models, which have no memory modules.
- **Clear** (bin icon): empties the INSPECTOR.

Two items of the **Machine** menu belong with it (desktop only):

- **Trace:** starts or stops a CPU instruction trace into a file named
  after the model (`CALCU1500_TRACE.bin`, `CALCU1500A_TRACE.bin`,
  `CALCU1600_TRACE.bin`, `CALCU1403H_TRACE.bin` and so on) in `Traces` in the Calc-U folder; a tick
  shows it runs. Each instruction of the PC-1600's Z80 carries the banks
  it ran in (ports 31H, 3DH and 28H), so a trace tells bank 3a from 3b;
  `tools/read_trace.py` of the source prints each address with its bank
  (`3b:4021`). The size limit and its notice are the family's
  ([Debugger](../../../library/help/07-debugger.md)).
- **Run Log ▸ Off, Info, Debug:** the level of the run log, whose lines
  appear in the INSPECTOR; the one in use is ticked. At Info the log also
  shows how a preset is carried out, each step as it is done; Debug adds
  nothing yet.

The harness prints the same views without a window:
`calcu --product c1600 inspect <view>` with `pointers`, `inventory`,
`z80`, `lh`, `basic`, `programs`, `disks`, `physical`, `dump-basic`,
`dump-s1`, `dump-s2`, `dump-disk-s1`, `dump-disk-s2` or `dump-ml`, on the
SC61860 models except the PC-1360 and the PC-1475 also `sc61860`, `dump-program`, `dump-system`, `dump-display` and
`dump-iram`;
`inspect` alone lists the views of the model.
