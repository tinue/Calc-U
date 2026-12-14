# Debug API Reference

The debugger has four layers:

| Layer | Where | What |
|---|---|---|
| Core | `TIMachine`, its debug target `TMC0501` (`core/TIDebugging.hpp`), the capability `c59.trace-records` (`core/TraceRecords.hpp`), the debug panel's product kinds `c59.asm-overlay`, `c59.calculator-state`, `c59.machine-log` (`core/TIDebugKinds.hpp`) and the program memory `c59.program-memory` (`core/TIProductKinds.hpp`), over `TMC0501` (`core/`) | Registers, RAM, program and SCOM access, breakpoints, the observer's marks, the trace ring, step-boundary latch, the machine's log lines, the ASM overlay |
| Library | The library's `DebuggerPart` (`library/debugger/`): the run control (the machine session's gate), the topics `run-state` and `trace`, the trace session; the run-control buttons of the component sets | Pause, step, resume, pause-on-start, breakpoints, one trace at a time |
| App layer | `TIDebugPart` (the six product topics, the panel's commands, the product entries), `TILevelRules`, `TITraceRecorder`, `TIDebuggerSetup`, `DebugModel`, `DebugSnapshots`, `DebugText`, `DebugLog`, `TraceWriter`, `AsmOverlay` (`app/`) | The TI's levels and trace records, the panels' data and text, the dumps, the ASM overlay format |
| GUI | Swift: `EmulatorViewModel` → `frontends/swift/Bridge/TIAppSession` (commands and the product topics), views in `frontends/swift/App/Views/` (`DebugView`, `LiveDebugView`, `CPUInspectorView`). Qt: `EmulatorController`, widgets in `frontends/qt6/app/debug/` (`DebugPanel`, `LiveDebugWidget`, `CpuInspectorWidget`, `RomHeatmapWidget`, `AsmOverlayBox`, `LogWidget`). Web: the product topics' values (`frontends/web/bindings.cpp`), `frontends/web/src/Debugger.jsx` (`LiveDebug`, `FreezeHeader`, `CpuInspector`, `Heatmap`, `AsmOverlay`, `LogTab`; wide layout only) | Drawing only |

All three GUIs send the same commands (the library's for pause, step,
resume, pause-on-start and trace; `TIDebugPart`'s `c59.*` for the panels)
and draw the same topics:

| Topic (state) | Payload (`app/TIDebugPart.hpp`) | Carries |
|---|---|---|
| `c59.calculator-debug` | `TICalculatorDebug` | the CALCULATOR tab's snapshot (computed while a frontend shows the tab: `c59.show-calculator-debug {on}`) |
| `c59.program-listing` | `TIProgramListing` | the whole listing of the program that runs, its source and current index; empty while the machine runs |
| `c59.cpu-debug` | `TICpuDebug` | the CPU tab's instructions (while shown, `c59.show-cpu-debug {on}`, or paused) |
| `c59.heatmap` | `TIHeatmap` | the counts of 0000 to 13FF, about 10 Hz |
| `c59.asm-overlay` | `TIAsmOverlayState` | file name, number of instructions, status line, whether the overlay runs |
| `c59.debug-view` | `TIDebugView` | the tab `debug-panel:` (or Run) asked for last, a count of the requests |

A payload's value (`toValue`) is the form the Web page draws; the harness
reads it with `state <topic>`. The control state carries the
product entries `c59.asm-run`, `c59.calculator-tab`, each
`{available, reason}` (TRACE can always be pressed: a trace folder that
cannot be written refuses the start). The commands: `c59.show-calculator-debug {on}`,
`c59.show-cpu-debug {on}`, `c59.heatmap-reset`, `c59.dump {what: scom|memory|prog|vars}` (replies with the
lines), `c59.asm-load {name, text}`, `c59.asm-run`, `c59.asm-clear`; the
harness's `c59 asm load|run|clear`, `c59 dump …`,
`c59 heatmap reset`. The RUN LOG button sends the library's `log-level
{level: off|info|debug}` and shows its `log-level` topic (the harness's
`log-level …`). Which panel lives where: `Frontend-Parity.md`
§ "Debugger". The session and controller: `App-Layer.md`. Panel
behaviour from a user's point of view: the user guide,
https://calc-u.org/59/.

---

## Calculator-level machine access

The core's memory calls the golden runs and the core tests use (through
`TIMachineTesting`); the app layer and a
preset read and write through the kind `c59.program-memory` (`core/TIProductKinds.hpp`). Writes are made
on the session's thread between two advances. The debugger itself goes through the debug target `TMC0501`
(`core/TIDebugging.hpp`) and the run control (§ "Freeze / Step Controls").

| Call | Effect |
|---|---|
| `copyRAMReg(reg, out16)` / `writeRAMReg(reg, n16)` | A raw 16-nibble RAM register by **physical** index (0 … `ramRegCount()` − 1) |
| `readProgramStep(step)` / `writeProgram(keycodes, count)` | Program keycodes from step 0 |
| `writeProgramStep(step, keycode)` | One program step; the others stay (a preset reload) |
| `writeDataRegister(nn, n16)` | Data register Rnn (encode with `cu59::encodeBcd`, `app/Bcd.hpp`) |
| `decodeBCD(n16)` | A register as `double` |
| `partitionProgramRegs()` / `setPartitionProgramRegs(n)` | RAM registers given to the program, a multiple of 10 in [0, 120] |
| `snapshotCPU()` | A `CpuFrame` of the CPU now; safe while running. Its identity fields are not meaningful |
| `lastStepBoundary()` | The CPU state latched at the last step boundary or idle entry (see below) |
| `TIMachine::printerBufferContent()` | Characters in the PC-100C's buffer not yet printed (`PC100C::bufferContent()`; empty without a PC-100C; no caller above the core) |

Helpers in `app/DebugSnapshots.hpp`: `programSteps(m)` (the partition's
steps, clamped to physical RAM), `romKeycodes(m)` (the 384 constant-ROM
keycodes), `decodeProgramCounter(cpu)`.

RAM layout, step nibbles and BCD register format: `Core-Architecture.md`
§ "User RAM (TMC0598)" and § "BCD data registers".

**Partition.** `n Op 17` gives `(12 − n) × 10` program registers,
`(12 − n) × 80` steps and `n × 10` data registers. `setPartitionProgramRegs`
writes what the ROM's Op 17 writes, with no key simulation:

| SCOM nibble | Value (`p` = program registers / 10) |
|---|---|
| SCOM[9][0] | `p` |
| SCOM[13][8] | `p % 10` |
| SCOM[13][9] | `p / 10` |

---

## Freeze / Step Controls

FREEZE, STEP, RESUME and FREEZE ON START are the
library's run control (`library/debugger/RunControl`), the machine
session's gate; `TIAppPart` follows its state and rebuilds the panels
(`DebugModel`). The panel's FREEZE, STEP and RESUME are the run-control
buttons of the component sets (Qt6 `calcu::qt6::RunControlButtons`, React
`CalcuRunControlButtons`; Swift follows `calcu::debugger::buttonUse`
through the bridge), with the labels FREEZE, STEP and RESUME.

| The panel | The session's command |
|---|---|
| CALCULATOR FREEZE | `pause {level: program}` |
| CPU FREEZE | `pause {level: cpu}` |
| STEP (held: every 250 ms) | `step {level, count: 1}` of the tab's level |
| RESUME | `resume` |
| CALCULATOR FREEZE ON START / ARMED | `pause-on-start {level: program}` / `{off: true}` |
| CPU FREEZE ON START / ARMED | `pause-on-start {level: cpu}` / `{off: true}` |
| TRACE | `trace {button: true}` / `{off: true}` |
| `setLiveDebugEnabled` / `setCpuDebugEnabled` | `c59.show-calculator-debug` / `c59.show-cpu-debug` |

### The run state (`run-state`, `calcu::debugger::RunState`)

Its fields and reasons are the library's:
[`docs/formats/session-protocol.md`](../../../../docs/formats/session-protocol.md)
§11. On the TI models `owner`, the level of the pause, is `program` (the
CALCULATOR tab) or `cpu` (the CPU tab): the tab whose STEP and RESUME
apply; a step of the other level takes it over. `armed` is the level of
FREEZE ON START, or none.

Arming one level disarms the other; a pause disarms both. A pending pause
or a step says running until it lands.

### The levels (`app/TILevelRules`)

| | `program` | `cpu` |
|---|---|---|
| Pause | lands at the next program step boundary, or after 50000 weights (IDLE instructions count 4) when none comes (waiting for a key, an ASM overlay) | the same |
| One step | to the next step boundary — one program byte, as SST; a jump completes in the byte that causes it — or 50000 weights | one instruction, carried out again up to 32 times while the PC stays put (a HOLD, `WAIT Dn`) |
| Pause-on-start | fires at the next step boundary | fires when the CPU leaves the keyboard scan loop after it was seen there, or jumps to 0000 (a Reset or Cold boot on every model) |

The rules read the marks of `core/TIDebugging.hpp` (boundary, scan loop,
weight). A pause or a step waiting to land runs on inside the host call
that asked for it (`TIDebugging::setRunOn`). When it lands the core runs the next instruction's pre-execution
phase (`beginNextStep()`), so the views show the next step.

### Threading

- Everything runs on the session's thread. A `pause` or `step` command
  replies when the pause has landed (a deferred reply).
- At every call `TIDebugPart::follow` reads the run control: a
  pause or step that landed gets its frozen view (`DebugModel::frozenView`,
  rebuilt when the tick count moved; reason `StepInstruction` for a `cpu`
  step, else `Freeze`), and the core's frame ring is on while the CPU tab
  shows, the machine is paused or a start is armed. A machine replaced by
  a model switch is synced first, so its pause is never shown on the new
  one.
- A Reset or Cold boot resumes a paused machine (`tellRestarted`); a model switch builds a new machine (the run control
  disarms everything).

### What a frozen view rebuilds

`DebugModel::frozenView(m, reason)` rebuilds the CPU history always,
and the CALCULATOR snapshot and listing for every reason except
`StepInstruction` (a `cpu` step). Showing the CALCULATOR panel while frozen rebuilds its
snapshot at once (`rebuildLive`).

The full listing is built only while frozen and sent on its own topic,
`c59.program-listing` (emptied when the machine runs again), so the 60 Hz
running snapshot never carries the whole program. It is never rebuilt from a `SolidStateReturn` snapshot (SCOM[0]
then holds a raw CROM address, not a step); the previous listing is kept.

### Frozen-display semantics

The CALCULATOR tab shows calculator-level boundaries only, running or
frozen, never the CPU mid-operation. `TMC0501::noteStepBoundary` latches
the CPU at each one (`lastStepBoundary()`), and `cu59::calcViewState` hands
the latest latch to `buildLiveSnapshot`:

- **Step boundary:** the next instruction is the interpreter's step dispatch
  (`0837` TI-59/58, `082B` TI-58C), once per executed program byte from RAM,
  a module or the constant-ROM keycode table. `step()` reports it with
  `kStepBoundary`; STEP and the armed CALCULATOR freeze stop on that bit.
- **Idle entry:** `0624` on every variant, where the ROM falls into the idle
  loop after a key operation or when a program stops (latched, no bit).

The position shown is **pre-execution**, as the LRN display shows it:
`currentStep` is the next step to execute, marked `← next` when frozen and
`← running` while running (`cu59::currentStepMarker`). Registers, flags, X
and T are the state before that step. `currentStep` comes from:

- **RAM programs and ROM keycode programs:** the SCOM[0] step counter. At a
  step boundary it names the byte about to execute. At idle entry it names
  the last one, so the next is counter + 1 — except after RST or a jump,
  which leave the target there with fB[11] (reload) set (`08B9`).
  In LRN mode (fB[10]) the counter is the step the LRN display shows,
  the one a key writes or Ins/Del acts on, so `currentStep` is the
  counter itself.
- **Solid State:** the library exec latch (`libExecPC`), the module byte
  fetched for dispatch. See `Core-Architecture.md` § "The user-visible
  module step (`libExecPC`)".

The CPU tab is instruction-level and post-execution.

The frozen listing: `DebugModel::listing()`, `listingSource()`,
`listingCurrentIndex()`, sent as `c59.program-listing` (Swift `programListing`, `programListingSource`,
`programListingCurrentIndex`; Qt `programListing()`,
`programListingSource()`). The view scrolls to the current entry.

---

## Live Debug Snapshot

`cu59::LiveDebugSnapshot` (`app/DebugSnapshots.hpp`) is the CALCULATOR
tab's data, built by `buildLiveSnapshot` from the latched boundary and held
by `DebugModel::live()`. It is rebuilt at 60 Hz while running and the panel
shows, and once per freeze or keycode step. The frontends compare with
`operator==` before redrawing. Swift copies it through `TILiveDebugSnapshot`
into `vm.liveDebugSnapshot` (a Swift struct with the same fields); Qt reads
`liveSnapshot()`. Text and colours both panels draw: `app/DebugText.hpp`.

| Field | Source | Meaning |
|---|---|---|
| `nonZeroRegs` | RAM | Non-zero data registers: `{num, value, isHidden}`; `isHidden` = TI-58C extra register H00–H03. Built by `nonZeroDataRegs()`, which `dumpVars()` shares |
| `programRegCount` | SCOM[9][0] | The claimed partition (not clamped to physical RAM) |
| `dataRegCount` | | Displayable data registers (`partitionDataRegCount()`) |
| `programWindow` | | `StepEntry` ±5 around `currentStep` (running view) |
| `currentStep` | | The next step to execute; −1 = unknown |
| `hir[0..7]` | SCOM[1..8] | HIR 1–8 |
| `tRegister` | SCOM[11] | T |
| `xValue`, `xRaw` | A or C, fA/fB | X, see below |
| `calcFlags[0..9]` | SCOM[0][11..15] | User flag N: nibble 11 + N % 5, bit 0 for N < 5, bit 1 otherwise |
| `fixIndicator` | SCOM[0][0] | `"-"` for 0, else (raw − 2) mod 10 |
| `statusRegister` | SCOM[0] | The whole status register (HIR 0), 16 hex digits, nibble 15 first; the DEBUG row shows it as `HIR0:` |
| `fA`, `fB` | | The flag registers |
| `invIndicator`, `secondIndicator` | fA bits 8, 9 | `"INV"`, `"2nd"` or empty |
| `engIndicator` | fB bit 7 | `"Eng"` or empty |
| `angleMode` | SCOM[13][0] | 0 = Deg, 1 = Grad, C = Rad, else unknown (C++ `optional<AngleMode>`; Swift `Int`, −1 unknown) |
| `prSourceFlag` | SCOM[0][3] | PRG SOURCE, raw |
| `programSource` | | `prSourceFlag` decoded with the CPU PC (`programSourceFrom`, `app/ModuleImage.hpp`) |
| `pendingOpsCount` | SCOM[13][0] | Provisional: the raw nibble (exact bits not established) |
| `scomRows` | SCOM | 16 rows as lowercase hex, nibble 0 first |
| `returnAddresses`, `returnAddressSourceFlags` | SCOM[14..15] | Return stack L1–L6 (below) |

`StepEntry`: `stepNum`, `keycode`, `mnemonic` (an operand step shows its
number), `isCurrent`.

### Program source

PRG SOURCE values and how the firmware tests them: `Core-Architecture.md`
§ "PRG SOURCE flag". The listing's keycodes by `ProgramSource`:

| `ProgramSource` | Steps from |
|---|---|
| `UserProgram`, `FastMode` | Program RAM (`programSteps`) |
| `Rom` | The 384 constant-ROM keycodes (`romKeycodes`) |
| `SolidState` | The running module program (`ModuleImage::libraryStep`), steps program-relative |
| `SolidStateReturn` | None; the previous listing is kept |

Solid-state display details: `App-Layer.md` § "Solid-State Program
Display".

### X

X is decoded from the latched CPU (`decodeX` in `app/DebugSnapshots.cpp`;
number formats: `TI-59-ROM/disasm/TI59-ROM-Guide.md`):

- A result on display (fB[5] set): C, normalized (nibble 0 = 0xC), signs in
  fB[2]/fB[3].
- Otherwise A, signs in fA[2]/fA[3]. Normalized at the first step of a
  keycode sub-program such as P→R. Else the entry image of a number being
  typed (digits 15–3, exponent 2–1, digits after the point in 0); at idle
  shifted back two places while B's exponent field is set (ROM `0662`; at
  the step dispatch the ROM has already done so at `07C1`).

When the register holds no number (mid-calculation, LRN mode, fast mode),
`xRaw` is `"C=…"` or `"A=…"` (nibble 15 first) and the line is amber. Both
panels show X with all 13 digits, before T.

### Return address stack

SCOM[15][0] counts the active levels (0–6). Each level is five nibbles:
PRG SOURCE, then a Base-80 address.

| Level | Nibbles |
|---|---|
| L1, L2, L3 | SCOM[15][1..5], [6..10], [11..15] |
| L4, L5, L6 | SCOM[14][1..5], [6..10], [11..15] |

`address = n[5]×800 + n[4]×80 + n[3]×8 + n[2]` for a level at nibble 1,
the same encoding as the SCOM[0] step counter. A library level holds a CROM
address instead. Colour by source (`returnLevelColor`): green RAM (0),
purple module (1, and 2 = saved CROM return address), yellow ROM (8), grey
otherwise; dimmer when the address is 0.

---

## CPU Inspector

One list, `DebugModel::cpuHistory()`, serves both states:

- **Running** (CPU panel visible): the newest 32 instructions,
  `recentInstructions(readTraceRing(m))`, the last one current; rebuilt in
  the 60 Hz frame only when the ring's newest `seqno` changed.
- **Frozen:** `inspectorHistory(m)` on every freeze and step — every frame
  still in the trace ring (read, not drained, up to 1024), then the next
  instruction (`isHistory = false`, zeroed frame), shown even at the same
  PC (WAIT and KEY loops re-execute one instruction).

```cpp
struct InspectorEntry {        // app/DebugSnapshots.hpp
    uint16_t pc;
    uint16_t opcode;
    std::string disasm;
    CpuFrame frame;   // state after the instruction (zeroed for the next one)
    bool isHistory;   // executed; false for the next instruction
    bool isCurrent;   // the last executed instruction
};
```

Swift receives `TIInspectorEntry` (frame as `TICpuFrame`, `frontends/swift/Bridge/TITypes.h`)
and copies it into `vm.cpuHistory`; `vm.cpuHistoryUpdateID` changes with
it, so `CPUInspectorView` scrolls to the current entry. The frames come
from the core's ring through the product kind `c59.calculator-state` (they
hold what the debug target names no register for: `Sout`, the display
state). The ROM heatmap is a window of `TIDebugPart` on the library's
execution counter (`library/debugger/ExecutionCounter`: `ExecutionWindow`
on the exec counts of `TMC0501`'s `rom` 0000 to 13FF, one per instruction
carried out while the CPU tab shows; apart from the profile and the
coverage, which count on the same counter). The machine feeds the counter
itself: `TIDebugging::setExecutionSink` hands it to `TIMachine::stepOne`,
which counts into the counter's array of the ROM space (the fast path,
`AsmOverlay::enter` and the checked path alike), so counting needs no
observer, set to zero by `c59.heatmap-reset` (the CLR
button), when the tab comes into view, at a Reset and on a new machine; the
topic `c59.heatmap` carries it (`app/RomHeatmap.hpp`: the grid, steps and
colours; Swift `vm.romHitCount`).

### CpuFrame fields

`CpuFrame` (`core/TraceTypes.hpp`) holds one instruction's CPU state. Every
frame the ring emits is **post-execution**: COND is finalized after the
jump-chain auto-restore, then written into the previous frame with the rest
of the state.

| Group | Captured with | Fields |
|---|---|---|
| Identity | always | `seqno` (gaps = ring overflow), `pc`, `opcode` (13 bits), `digit`, `postDigit`, `cycleWeight` (1 active, 4 idle) |
| Light | `TRACE_REGS_LIGHT` | `KR`, `SR`, `fA`, `fB`, `cpuFlags` (bit 0 IDLE, bit 11 COND), `R5` |
| Full | `TRACE_REGS_FULL` | `A`–`E` (16 nibbles, index 0 = least significant), `SCOM[16][16]`, `Sout[16]`, `EXT`, `PREG`, `flags`, `m_libAddr`, `REG_ADDR`, `RAM_ADDR`, `RAM_OP`, `m_libAddrReadPos`, `displayOn`, `maxDigitDecay` |

### Trace flags

`core/TraceTypes.hpp`. Only `TIMachine` sets them: any consumer
(the debug panel through `c59.calculator-state`'s `setFrameRing` — CPU tab
shown, paused, a start armed —, a trace through `c59.trace-records`, the
run control's checks) gives `TRACE_PC | TRACE_REGS_FULL`; none gives
`TRACE_NONE`, the fast path.

| Flag | Cost | Records |
|---|---|---|
| `TRACE_PC` | Low | Identity fields |
| `TRACE_REGS_LIGHT` | Medium | + light registers |
| `TRACE_REGS_FULL` | High | + full snapshot |
| `TRACE_BREAKPOINTS` | Low | Check of the core's own breakpoints per step (the tests only) |

### Breakpoints

The run control's breakpoints: the debug target `TMC0501`
(`core/TIDebugging.hpp`) stops an advance before the instruction at a
breakpoint's ROM address while the run control's checks say so; a resume
passes it once. They are set through the session's `break` command (the
harness's `break TMC0501 <address>`); no GUI sets them. The core's own breakpoints (`TRACE_BREAKPOINTS`, `kBreakpointHit`)
are used only by the core tests.

### Disassembler

`static std::string TIDebugging::disassemble(uint16_t pc, uint16_t opcode)`
(the target's `decode`) needs no
machine state and returns a mnemonic such as `"ADD A, C [MANT]"`
or `"BR 0x03A2"`.

---

## RUN LOG tab

The log is the library's `log` topic: the machine's own lines (the
product kind `c59.machine-log`, at their level; the lines of one host call
in one message, parted by `\n`) and the product's lines (a Reset, a preset's
steps, the dumps) at every level. Each frontend keeps the tab's view, the
last 2000 lines (`cu59::RingLog`, `app/DebugLog.hpp`, in Qt6's
`EmulatorController` and the Swift bridge; an array in the Web page), and
its clear button empties the view, not the log.

| `TIDebugPart` (command) | Output |
|---|---|
| `dump("vars")` (`c59.dump {what: vars}`) | Non-zero data registers of the partition, sorted: `V05 = 2.5`, TI-58C extras as `H01` |
| `dump("scom")` | 16 rows, nibble 15 first: `S00 0000000000000000` |
| `dump("prog")` | Non-zero program registers as their 8 keycodes in step order: `P000: 76 11 …` |
| `dump("memory")` | Every non-zero RAM register by physical index, in the register-line format of `ti58c.memory.yaml` |
| the library's `log-level {level}` | Level Off → Info → Debug → Off (the button cycles; the `log-level` topic shows it): Info adds how a preset is carried out, Debug every register write |

`TIDebugPart` passes the session's level to the core (`c59.machine-log`'s
`setLevel`), for each new machine too. App-layer
code logs through the session's `log` (`SessionContext::log`).

### Core debug events

`TMC0501::emitDebug(level, fmt, …)` queues a `DebugEvent` (80-character
message, `vsnprintf` truncates) and is a no-op above the current level, so
it costs nothing when the LOG is off. `TIDebugPart` takes the queue after
every host call (`c59.machine-log`'s `take`, events at or below the level)
and writes them into the session's log.

| Level | Shown at | Use for |
|---|---|---|
| 1 (INFO) | Info, Debug | Infrequent events such as mode changes |
| 2 (DEBUG) | Debug | Per-instruction events such as register writes |

`emitDebug` is private to `TMC0501`; the core needs a public helper or
a call through `m_cpu`. `fmtNibs(d, buf, reverse)` in `TMC0501.cpp` formats
16 nibbles (`reverse = true`: nibble 15 first). Current DEBUG events:

| Message | Trigger |
|---|---|
| `STO SCOM[NN] = …` | SCOM write (STO / STOF / STOG), nibble 15 first |
| `MEMWR RAM[NNN] = …` | RAM write (MEMWR or RAM_OP), nibble 0 first |
| `RAM_OP CLR ALL` | RAM_OP clear all (op 2) |
| `RAM_OP CLR10 RAM[NNN]` | RAM_OP clear-10 (op 4) |

---

## ASM Overlay

Runs hand-assembled TMC0501 code from a debug-only ROM region, for
ROM-level experiments. Core: the product kind
`c59.asm-overlay` (`core/TIDebugKinds.hpp`: `load`, `clear`, `loaded`,
`enter`, `running`). App layer: `cu59::readAsmOverlay` (`app/AsmOverlay.hpp`),
driven by `TIDebugPart::loadAsm`, `runAsm`, `clearAsm` (the commands
`c59.asm-load`, `c59.asm-run`, `c59.asm-clear`); an `.asm` file opened by
any way (the library's `open`) is read as by Select File.

**Address range.** `0x1800–0x1FFF` (2048 instructions), outside the normal ROM.

**File format: ASM overlay format 2.0** (the help's `help/10-asm-overlay.md`;
`examples/assembly/README.md`).

```
Calc-U-59 ASM 2.0
PROGRAM:
; listing for people, not read
1800:   01D8    MOV     A.ALL,#0
        ...

HEX:
01D8 01DB 0D00 0A37 1805 1007   ; a comment
```

The first line is exactly `Calc-U-59 ASM 2.0`; everything up to the line
`HEX:` is for the reader. After it a `;` starts a comment; what remains is
runs of hex digits (each optionally after `0x`), four digits an
instruction, 0000 to 1FFF. Refused, with a notice that says which: an older
format (no first line, or another version), no `HEX:` line, nothing after
it, a run not a multiple of four digits, an instruction above 1FFF, a word
that is neither hex digits nor a comment, more than 2048 instructions.
The instructions loaded before stay.

**Run.** A paused machine resumes, and the machine runs to the next keycode
boundary. COND is set, and `PREG = EXT = 0x1800` is forced on every step —
as the hardware's external debugger does — until the computed jump lands
on `0x1800` (`TMC0501::runDebugInjectedProgram`). Not reaching it within
8192 steps is an error ("ASM entry failed after n step(s).", also a
notice). If FREEZE ON START of the CPU tab was armed, the machine is paused
at 1800 with the reason pause-on-start (`RunControl::fireStart`);
otherwise it runs the overlay in real time, and the panel shows the CPU
tab. Run cannot be used while an operation runs (the entry `c59.asm-run`).

**Its life.** It runs from the entry until a Reset, a Cold
boot or Clear; a FREEZE does not end it, and while it runs the CALCULATOR
tab cannot be chosen (the entry `c59.calculator-tab`). A Reset keeps its
instructions (Run enters them again); a Cold boot and a new machine (a
preset, a model switch) remove them. Clear resets the machine if the
overlay was running.

---

## Trace File

The format of the file is `docs/formats/trace.md`. The library's trace
session starts, limits and ends every trace, one at a time: the file goes
into the trace folder (on the Web, which has none, it is handed over with
`keep-file` when it ends), the limit is `[trace] max-file-size-mb` MiB for
every trace (it ends the trace with a notice), and a new machine ends it
with a log line. `app/TITraceRecorder` gives the records (`app/TraceWriter`
encodes them) from the frames of `c59.trace-records`; `tools/read_trace.py`
reads them. No USER_EVENT is written, whoever starts the trace.

**Ring overflow.** The core's trace ring holds 1024 frames. When the drain
falls behind, a TRACE_GAP record gives the count lost, and `seqno` jumps by
the same amount. The trace session drains after every 1/60 s piece of the
run control's advance.

---

## TI-58C Constant Memory File (`ti58c.memory.yaml`)

The format is `docs/formats/media.md` §4; when the file is read and
written: `App-Layer.md` § "TI-58C Constant Memory". `app/ConstantMemoryFile`
reads and writes it (one register line per non-zero register,
`app/Bcd.hpp` `registerLineHex`), `app/ConstantMemoryKeeper` decides when,
through `TIFileAccess` in the save folder each host names.
