# Debugger — internals

How the DAP debugger is built, and the rules its code relies on. The user
manual is [help/07-debugger.md](../../help/07-debugger.md); the DAP protocol as
the server speaks it is [docs/DAP.md](../../../../docs/DAP.md).

## Behaviour not in the manual

- **Transport:** the server listens on 127.0.0.1 only and takes one client
  at a time; a second one is told the debugger is busy. `--dap <port>`
  overrides Settings for one run; a port outside 1024 to 65535 is said
  (Qt6: the app log and a notice; the harness: standard error, exit status 2) and
  the server stays off for that run.
- **Hosts:** the server is the app layer's `DapPart`; the Qt6 frontend
  and the harness (`calcu --product c1600 serve --dap <port>`) host it, the
  Web frontend does not. Under the harness emulated time passes, unpaced,
  while the DAP session has the machine running (no wall clock): a
  scenario that pauses by a breakpoint repeats exactly, one that pauses by
  hand does not.
- **Run control:** the library's (`library/debugger/`): the
  `DebuggerPart` among `SharpAppPart`'s parts is the machine session's gate
  whether or not a client is attached. Pause, step and resume come from
  the DAP, the harness (`calcu --product c1600`), Machine ▸ Resume and the
  session commands; the window's title says "Paused (debugger)" whoever
  paused it. A DAP `stopped` comes from the run control's state after the
  host call the pause landed in, or after the request that paused it
  (`DapSession::poll()`); the pauses of the set-up are not told.
- **The set-up waits for `configurationDone`:** `attach` leaves the machine
  paused; a program started with `after: call` (or `stopOnEntry`) in the
  set-up runs only from `configurationDone`, so the client's breakpoints
  are set first.
- **Traces:** the library's trace session (`trace` command, the
  Qt6 frontend's Machine ▸ Trace as `trace {button: true}`, a preset's
  `trace:` step through the library's preset engine) writes the core's
  records (`c1600.trace-records`, `app/SharpTraceRecorder`) into the trace
  folder, limits every trace to `[trace] max-file-size-mb` MiB and says so
  in a notice. The Web has no trace folder: a trace fails there.
- **`launch` is `attach`:** `calcu::dap::DapSession` treats a `launch` request as
  `attach`, which the CLion recipe relies on.
- **Installing the extension:** VS Code ignores extensions symlinked into
  `~/.vscode/extensions`. Calc-U-SDK's `tools/install_vscode_extension.sh`
  packages the `.vsix` and installs it.
- **"LH5801/PC-1500"** in VS Code's debugger list comes from the separate
  `pchambre.lh5801-asm` extension, not from ours.

## Where the code is

- **`core/CPU/`:**
  - `HistoryRing.hpp`: the per-CPU history, recorded in `step()`;
  - `DebugStop.hpp`: the machines' stop latch;
  - breakpoint / skip-once / watch hooks in `LH5801` and `SC7852`, on the library's
    `BreakpointSet`, `WatchSet` (two spaces: ME0 or the Z-80's memory, ME1) and `TraceRing`
    (`library/debugger/`).
- **`core/Debug/`:**
  - `Disasm/`: `disasm::decode`, cuasm's decoder (libsharpdx's `cuasm_decode`) in cuasm syntax
    (LH5801, LH5803, the Z80 as `z80u`), with the CPU cores' lengths and flows where cuasm
    writes bytes as `.db` (a DD or FD before an opcode without an index form, or before ED,
    runs as one instruction with it; the LH5801's even opcodes F8-FE are cuasm's undocumented
    `vej 0xF8` … `vej 0xFE`)
    and the LH580x's vector calls resolved to their handlers (`tests/disasm_tests.cpp`
    holds it against sdas's test vectors and every opcode's length against the cores);
  - `SharpDebugging` + `CpuViews`: the machine's `calcu::machine::Debugging`, one
    `SharpDebugTarget` per CPU (LH5801; SC7852 and LH5803) with the spaces `me0`,
    `me1`, `me1-written` / `memory`, `io`, `io-written`, the bank windows and the
    qualifier fields; `SharpMachine::advance` runs it while a check is on;
  - `CpuRegisters`: the register tables and the shared types (`Register`, …);
  - `AttachKeys`: the product's attach keys (the tables of `library/debugger/AttachKeys`);
  - `Listing/`: the sdas and zasm readers; `listingFormats()` is the table the library's
    `debugger/Listing` reads them by;
  - `ProgramLoader`: Build & Load's rules (the address, the entry, the range a listing
    binds to); it places the bytes with the product's machine-code loader (`core/Loaders`).
- **`app/`:** `SharpDebuggerSetup` (the `DebuggerPart`'s set-up: `cpu` only, the
  trace session, no run-control steps on the Sharp models), `SharpTraceRecorder`,
  `SharpSymbolReaders` (sdas, zasm, `.SYMBOLS:` for `symbols`), `SharpDapProduct` (the
  `DapProduct` the library's DAP server runs on: `c1600`, port 32168, the CPUs,
  the attach keys, the listings, `ProgramLoader`, the display text).
- **The library** (`library/debugger/`: `Expression`, `SourceMap`, `Listing`,
  `Qualifier`, `AttachKeys`, `DebugBlock`; `library/dap/`): the DAP server and its
  hosts, described in [docs/DAP.md](../../../../docs/DAP.md).
- **Hooks elsewhere:**
  - `SharpAppPart`: the `DebuggerPart` and, through the library's parts, the `DapPart`;
  - the library's typing engine (`typeText` with ENTER) types a configuration's `command`
    and the program's starting command;
  - `PresetsPart::loadWithin`: a preset loaded inside the set-up's operation;
  - `main.cpp`: `macDisableWindowRestoration()`.
- **The extension** is Calc-U-SDK's `vscode/calcu-debug/`. Install with its `tools/install_vscode_extension.sh`.

## Design rules

- **Arming:** the library's rule: breakpoints and watches are checked
  only while no operation runs (`Checks`). A boot, a preset or a load is an
  operation and never parks on a breakpoint; those loops would hang.
- **Queueing:** the server's own rule: a message that arrives while
  an operation of the session runs (any: the startup preset, a menu's
  load, the DAP's own set-up) waits, and the held ones are answered in
  their order when it ends (`DapPart::operationEnded`). No nested event
  loop: a request that loads a preset is answered at the end of its
  operation. An attach handled during the startup preset would rebuild the
  machine under the running loader.
- **Typing:** the GUI paste never presses ENTER; that's deliberate. The DAP
  types with ENTER (the engine's `typeText`, on every model).
- **Build & Load order:** clean start (the configuration's `preset`, else
  the model's startup preset, else Cold boot), then a direct load (no
  dialog or popup), then auto-start. `cleanStart: false` skips the clean
  start.
- **Memory references** must stay numeric (VS Code can't parse `1:0000`);
  see `calcu::dap::memoryReference()`.
- **Scripted launches:** never SIGTERM the app; quit via `c1600/quit`
  and launch with `-ApplePersistenceIgnoreState YES`. The scenarios run
  against the harness without an app (the repository's `tools/dap_smoke.py
  --product c1600 --harness`, the scenarios in `tools/dap_scenarios.py`,
  CTest `CalcU1600DapSmoke`); `--app` is for the Qt check
  (`CalcU1600DapSmokeQt`).
