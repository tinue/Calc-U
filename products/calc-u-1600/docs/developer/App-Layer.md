# App layer: core, app layer, frontends

Calc-U-1600 is built in three layers, so the desktop app and the
WebAssembly client ([Web-Client.md](Web-Client.md)) run the same emulator
and the same app logic:

```mermaid
flowchart TB
    Qt["frontends/qt6/app/ — desktop GUI<br/>(widgets, dialogs, menus, the DAP's socket)"]
    Web["frontends/web/ — web client<br/>(React, canvas, IndexedDB, AudioWorklet)"]
    App["app/ — the app layer, no GUI<br/>SharpAppPart on the library's app session, media kinds, settings, paths, layouts"]
    Core["core/ — the hardware<br/>CPUs, machines, modules, loaders"]
    Qt --> App
    Web --> App
    App --> Core
```

- **`core/`** is the emulated hardware and what drives it: CPUs, machines,
  memory modules and connectors, program loaders, the debugger core. Presets are
  the library's (`library/presets/`).
- **`app/`** is everything above `core/` that is not drawing: the product's
  part of the library's app session (the live machine and its operations,
  the media kinds of the library's media part), the pacing profiles, settings keys, file
  locations, and the layout numbers renderers draw with. The session
  itself -- operations, busy, pacing, sound policy, messages -- is the
  library's (`library/sessions/`, `library/pacing/`).
- **A frontend** keeps widgets and painting, dialogs, menus, settings
  storage, the audio device, the debugger transport and packaging.

Both libraries are built by the product's [`CMakeLists.txt`](../../CMakeLists.txt)
(`calcu1600_core`, and `calcu1600_shared` for `app/`) for the Qt app, the harness, the tests and the WebAssembly check.

## Rules

- **Non-GUI logic goes in `app/`.** A frontend translates types only
  (QString ↔ `std::string`, Qt keys → `calcu::typing::HostKeyEvent`, pixel buffers →
  QImage) and shows what the app layer decides.
- **Portable C++20, standard library only.** No Qt, Cocoa or Emscripten
  headers in `core/` or `app/`. Paths are UTF-8 `std::string`s converted
  through the library's `files/Files.hpp` (`calcu::files::toPath`, `fromPath`; Windows code pages).
- **Single-threaded and never blocking.** Everything runs on the
  frontend's one thread. Long machine work (a boot, a preset, a typed
  program, a power cycle) is a resumable job (below), never a blocking
  loop with a yield hook. There is no threaded mode.
- **The app layer never decides where files live.** The frontend hands it the
  host's folders (`calcu::settings::HostDirs`: home, the settings base of its
  platform, on the Web the save folder) and the bundled-resources folders
  (`cu1600::BundleDirs`; the Qt6 frontend's is the library's
  `calcu::qt6::bundledDataDir`: `Contents/Resources` of the macOS bundle,
  `share/calc-u-1600` of a Linux install, else `resources` beside the
  program), and opens the settings file, `Calc-U-1600.ini`
  (`calcu::settings::SettingsFile` at `settingsFilePath()`); the
  library's `calcu::settings::Paths`, `cu1600::AppPaths` and
  `cu1600::Settings` (the declaration of every key, `settingsDecl()`) do the
  rest. No frontend keeps a setting in QSettings or `localStorage` (CTest
  `CalcU1600NoPlatformSettings`).
- **Messages for the user** come back as English sentences (the app has no
  translations).

## The pieces

| File | What it is |
|---|---|
| `Families` | The product's two model families as one: the PC-1500, PC-1500A and PC-1600 (`core/`, the `Sharp…` files here) and the SC61860 models (`sc61860/`, [its App-Layer.md](../../sc61860/docs/developer/App-Layer.md)). Neither knows the other (CTest `CalcU1600FamilySeam`). `familiesCatalogue`, `lookUpRoms` and `familyAttachKeys` join both lists; `FamilyMachines`, `familyTyping`, `FamilyPresetRules`, `faceplateLayout`, `faceplateArt`, `lcdLayout`, `familyDisplayText` and `makeTraceRecorder` pass a call on by the model |
| `SharpAppPart` | Calc-U-1600's part of the library's app session (a `calcu::sessions::SessionPart`): the live machine of either family as one `calcu::machine::Machine` handed to the machine session, memory-module slots, peripherals, tape, host drive, trace; the library's parts it hosts: `MediaPart` (the media); `PresetsPart` (`load-preset {ref \| content,name; buildOnly}`, `check-preset`, `preset-list`, `run-step`, `wait-idle`) and `StartupPart` (`start`, `model {name}`, `variant {name}`, `attach {place, peripheral, variant?}`, `detach {place}`, `reset`, `cold-boot`, `power-cycle`); the library's media commands (`media.choose`, …), the product command `c1600.ce1600p-variant` (a plug change of the library's machine control; the host drive's `mount-host-drive` is the library's, `media/HostDrive`); the product topic `c1600.serial-links` (`SharpTopics.hpp`; the tape counter is the media part's `tape-counter`, the tape's and the floppy's lamps its `media-activity`; `roms-missing` is the `StartupPart`'s); the rules of the control state (`SharpControlRules`) and the library's `ControlPart`, first in the one order of `LibraryParts::sessionParts` (see "The machine" below). `SharpAppPartOptions`: `hostFolders` (the host hands over a folder; the Web says no, and Host Drive… and Unmount are not there), `uploadFolder` (the Web's uploads folder, where several files of Load Preset… become one folder) |
| `SharpDebuggerSetup`, `SharpTraceRecorder` | The library's debugger for the Sharp models: the `DebuggerPart`'s set-up (`cpu` only, the trace session on the core's records, no run-control steps, the library's symbol readers), the trace records into the trace file |
| `SharpPrinters` | The CE-150's, the CE-1600P's and the CE-126P's papers for the library's `PaperPart` |
| `SharpDapProduct` | What the library's DAP server (`library/dap/`, [docs/DAP.md](../../../../docs/DAP.md)) needs of the product (not in the Emscripten build): its harness name `c1600` for the requests, port 32168, the CPU names, the attach keys (`core/Debug/AttachKeys`), the listings, Build & Load (`core/Debug/ProgramLoader`) and the display text; `SharpAppPart` gives it to `LibraryParts`, which builds the `DapPart`; the Qt6 host is the library's `qt6/DapHost`, the harness's the library's `serve --dap` |
| `SharpTyping` | The PC-1500, PC-1500A and PC-1600: typing on the library's typing engine (`library/typing/`): the typing profile per model (`typingProfile`: 4 + 4 frames, 6 more after SHIFT and KBII on the PC-1600, readiness rules, the characters, the `key` names), the keyboard map per model (`SharpKeyboardMap`), `typingProduct()` for the session's `TypingPart` |
| `SharpSession` | `makeSharpSession()`: the library's app session with the control part and the part, which the session owns (on the library's `calcu::shell::makeHostSession`: `SharpSessionOptions` is its `HostSessionSetup`; Qt6 with the library's `SettingsPart` over `AppPaths::folders()`, tests, `tools/wasm_smoke`; the Web engine calls the builder itself); a host talks to it through the library's `calcu::sessions::Listener` (Qt6: the Qt6 component set's `SessionHost`) |
| `SharpControlRules` | The product's side of the library's control state: the product entries `c1600.ce158-printer-panel`, `c1600.ce1600p-next-variant` and `c1600.module-yaml` (`{enabled, reason}`: disabled on a model without memory modules) (the host drive's entries `host-drive`, `host-drive-folder` are the library's, `media/HostDrive`); `SharpAppPart` gives it to `LibraryParts` as the `ControlPart`'s rules (its catalogue and printers, CE-150, CE-1600P and CE-126P, are `LibraryParts`', from the papers). Every other entry of the control state is the library's generic one, from the descriptors (one pin-out per 60-pin place) |
| `SharpShellProduct` | What the product gives the library's shell, one source for Qt6 and the Web: `shellProduct()` (name, help address, About texts, variant labels, the product's File items and its Machine items Trace and Run Log ▸, which follow the topics `trace` and `log-level` and send `trace` and `log-level`), `faceplateHitMap()` (the library's `shell::hitMap` of `KeyLayout`, distance 24), `settingsSpec()` (the pages of the Settings window); their Value forms for the page are the library's (`shell/ValueForms`), `faceplateMapValue()` is the library's `shell::faceplateValue` with the model's LCD layout |
| `SharpWebPart` | What only the Web page asks for (the page is the React set's shell): `c1600.shell-product`, `c1600.faceplate-map`, the INSPECTOR's Module YAML (`c1600.module-yaml`; its views are the library's `inspector-menu` and `inspector-view`), Copy Screen's picture, the stream `c1600.printer`; with the CMake option `CALCU_WEB_TEST_AIDS` (not in a release Web build) the Web tests' `c1600.upload` and `c1600.display-text` (`{on, rows, indicators, text}`: the display as the harness's `display-text` reads it, `text` its rows joined). On an SC61860 model Copy Screen's picture is refused: the size of its display is not known |
| `SharpMediaKinds` | The four kinds of medium of the library's `MediaPart`: the battery-backed module (`.module.yaml`), the PC-1360's RAM card (`.ramcard.yaml`, `sc61860/app/MediaKinds1403`), the floppy disk (the library's, `media/Floppy`: `.floppy.yaml`, version 3) and the cassette (the library's, `media/Cassette`: `.cassette.yaml` with its WAV), their codecs, which module fits which slot; the media part keeps the pickers, Name & Save, `saveas:`, autosave and the saved media |
| `SharpPresetRules`, `SharpPresetKeys` | The product's part of the library's preset loader: its rules per model (when the machine is idle, what `expect:` reads, what `screenshot:` writes), its keys and sections (`program:`, `host-drive:`, `slot-N-rom:`, `bus-rom:`, `debug:`), and the `debug:` block (the library's `debugger/DebugBlock` over the product's attach keys). The bundled presets are the library's preset list from `examples/bundle.yaml` (`calcu::presets::presetList`, the `preset-list` request); a bundled example is addressed as `examples:<path>` |
| `SharpProductMachines` | The machines for the library's start, model and variant switches and plug changes |
| `PacingProfiles` | The Sharp pacing profiles (slices of 2 ms, no jitter) |
| `Settings`, `AppPaths` | Every settings key with its default (the declaration of `Calc-U-1600.ini`); the bundled folders and how a label shows a path (the places the app writes to are the library's `calcu::settings::Paths`, `AppPaths::places()`) |
| `SharpChrome` | The GUIs' look and layout values (the library's `shell::Chrome`, light and dark): the panels' colours as the Qt6 app has them, the window's controls for the Web, the panel header 28 and button bar 40, the pill, the bar, the slot picker's 12 em, the view rule's least room for the panels' row below the faceplate (200, none beside it; the library's `shell::view`, which both GUIs use: below it the calculator alone), the least width at which an upright faceplate is still used, `faceplateUsableWidth` (678: in landscape, the faceplate's natural orientation, it is always shown; upright, a narrower faceplate, a phone, gives way to the panels alone, a tablet keeps it), the INSPECTOR beside the paper where the window is at least `debuggerMinWidth` (700) wide (narrower, the paper while a plotter is plugged in, else the INSPECTOR); both GUIs fit the bar below the faceplate by the library's `shell::barFit` (Qt6: `calcu::qt6::Shell::fitBar`, the labels "Cassette:", "X:" and "More"); Qt6 builds its stylesheets of it, the Web gets it with `c1600.shell-product` |
| `KeyLayout/`, `LcdLayout` | The faceplate of each model as the library's `shell::FaceplateLayout` (`KeyLayout::layoutFor`: the art's size, the key and LCD rectangles, no switch; written by `faceplate/keys.py`) and its LCD as the library's `shell::DotMatrixLayout` (`lcd::layoutFor`: the dot matrix, the status indicators, the names of the glass and ink colours in `SharpChrome`), by `ModelId`; every GUI draws by them (Qt's `FaceplateView` and `DotMatrixLcd`, the Web's `ShellFaceplate` and `paintDotMatrix`) |
| `SharpProgramLoader` | The product's program loader (`opening::ProgramLoader`) under the library's program loading (`docs/formats/opening.md` §8): `program-kind` (what a file is, a WAV's files), `load-basic`, `code-plan` (the one plan, asked again as the address is typed), `load-code` (the load and its advice; an operation with `run`), the file kinds `basic-program` and `machine-code-program` by the loaders' classifier (headerless code only in a `.bin`), an assembly source (`.asm`, assembled with libsharpdx's cuasm, then machine code), and the preset section `program:`; stateless, each call carries the file. MODE/TITLE, a WAV's files and the auto-run `CALL` stay behind it. The harness has it too (the common `program-kind`, `load-basic`, `load-code`) |
| `SharpFileKinds` | Opening a file: a drop, Open With, the file named at the start and Load Preset… send the library's `open` (the `OpenPart` that `SharpAppPart` owns, after the program part among the parts), and the drag `open-would-take`. The library tells presets (one suffix per model, `.pc1500` … `.pc1360`, or a `model:` line) and media by their names; the library's program kinds take the rest by `SharpProgramLoader`. A program file opened by a way with a window is the stream topic `program-opened`, on which each frontend runs the library's program flow (`qt6/ProgramLoading`, the Web's `useProgramLoading`); in the harness it is loaded at once. The limit is 1 MiB for a drop, Open With and the start argument. The library's `opening/StartFile` picks the file named when the Qt6 program starts |
| `ModuleYamlDump` | The INSPECTOR's Module YAML: each slot's module RAM as an `initial-content:` block |
| `HarnessProduct`, `SharpHarnessCommands` | The product in the harness `calcu` (`calcu --product c1600`): the library's app session with `SharpAppPart` as the frontends host it, plus `LcdTextPart` and `SerialScripts`; the commands under `c1600` (`serial`, `call`, `save-basic`; the loaders, `list-basic`, `inspect`, `host-drive` and `tape` are the library's) ([Harness.md](Harness.md)) |
| `LcdTextPart`, `SharpDisplayLines` | The display as text with the ROM's own font: the preset steps `expect:`/`not-expect:` and the harness's `display-text` (with the cell under the cursor) |
| `BasicListing` | The harness's `list-basic`, behind `SharpProgramLoader`: the program as listing lines, with the model's keyword table |
| `SerialScripts` | The serial ports of `c1600 serial <port> …`: a feed paced in emulated ticks, a capture file, the report's counts |
| `Text` | Small string helpers |

## The machine

`SharpAppPart` builds the live machine and hands it to the library's
machine session (`MachineSession::setMachine`, with its pacing profile),
which owns it (the library's machine interface, `library/machine/`). Nothing in `app/` or a frontend names
`PC1500Machine` or `PC1600Machine`: the CTest `CalcU1600CoreSeam`
(`tools/check_machine_includes.sh`, Frequent and CI) fails the build when a
file in `app/`, `frontends/`, `tools/` or `dev/` includes or names one.

- **Building.** `calcu::machine::build(catalogue, builder, request)`, the builder `FamilyMachines`' (the model's family: `SharpMachineBuilder` or `sc61860/`'s),
  with a copy of `familiesCatalogue()` (the models and peripherals of both
  families; the host drive is one peripheral that fits both) to which the module definitions are added
  (`sharp::addModuleDefinitions`, `moduleDescriptor`; the CE-502B's and the
  CE-157's from the ROM set; a definition that does not read is left out, and a warn line
  of the app log names it and why, as one does a host drive ROM that does
  not read where the host offers the drive). The ROM images come from the session's ROM set: one
  lookup when `SharpAppPart` is made (`lookUpRoms` of `app/Families`) over the bundled resources folder,
  then `RomSet::imagesFor()` for every build and attach. A model runs when its own files are good; when
  none does, the `start` command is refused with the lookup's message and the
  `roms-missing` topic carries it. Every rebuild is then a `coldBoot()`.
- **Operations and keys.** `reset()`, `coldBoot()`, `powerCycle()` (the
  off / on sequence runs inside the core, `core/Machine/PowerCycleSequence`),
  driven by the library's machine control until the machine is ready for keys. Keys are key IDs
  (`keyDown`/`keyUp`; `on` is one of them). Typing (holds, gaps, key
  readiness, Paste Text) is the library's typing engine; the PC-1600 offers
  the generic kind `typing-support` (its SHIFT and KBII latches).
- **Peripherals** are `attach`/`detach`/`replace` in the places `slot-1`,
  `slot-2`, `printer`, `interface`, `host-drive` and `bus-rom` (a ROM on
  the 60-pin connector that only a preset plugs in, any number), and
  `bus-device`. A compiled device (`docs/formats/device.md`) is a peripheral
  like the others: `app/devices/DeviceLibrary` loads its library and adds the
  descriptor, whose product data (`sharp::DeviceData`) makes the card in the
  core (`core/Connector/DeviceCard`), which loads nothing itself. A change on a running
  machine reaches the bus at the off point of the power cycle that follows.
  The CE-1600P with the CE-158, or a second printer, is refused with a
  sentence.
- **What only a Sharp machine has** is a capability: the product kinds
  `c1600.loader-memory`, `c1600.module-image` (the INSPECTOR's Module
  YAML), `c1600.ce158-printer-port`, `c1600.trace-records`, `c1600.routine-call`
  (the harness's `c1600 call`)
  (`core/Machine/SharpProductKinds.hpp`); the library's `tape-deck` (the
  tape counter, `peripherals/TapeDeck`), `serial-port`,
  `real-time-clock`, `controls` (the CE-161's write-protect switch), `host-drive-folder`,
  `inspector` (the INSPECTOR's views, `core/Debug/Inspect`, by the names of
  `Harness.md`) and `paper-output` (the plotters, `core/Connector/PlotterPaperOutput.hpp`);
  the debug targets are the machine's `debugging()`
  (`core/Debug/SharpDebugging`). The program loaders reach memory only
  through `c1600.loader-memory` (`core/Loaders.hpp`).
- **Serial ports and clock.** The library's peripherals session part
  (`calcu::peripherals::PeripheralsPart`, listed before `SharpAppPart`)
  holds the `HostLinks` (the pseudo-terminals, `calcu1600-rs232c.serial`,
  `calcu1600-ce158.serial`), pumps them before and after each host call and
  sets the real-time clocks from the host at a new machine and at the end
  of every operation.
- The machines hold no lock and start no thread; the host links'
  own reader and writer threads touch only their rings.

## How a frontend drives it

A frontend hosts the library's app session and talks to it by
messages: it sends commands and requests, and keeps what the topics send.

1. Open the `SettingsFile`, build `Settings` over it and `AppPaths` (with
   its `HostDirs` and `BundleDirs`), then the session with
   `makeSharpSession()` (or, like the Web engine, the part and the
   library's `calcu::shell::makeHostSession` with a `HostSessionSetup`), and
   listen with a `calcu::sessions::Listener`, stating
   the frontend's host services (an audio sink; a folder picker offers
   File ▸ Host Drive…).
2. Send `start` (the `StartupPart`): the startup model (or the one
   named), cold booted, then its startup preset or the preset named; a
   startup preset that can't be loaded gives the built-in default machine
   and a notice -- an operation.
3. Call `session().call(now)` from a ~60 Hz timer. The library's pacer
   runs the machine at the speed last commanded (`speed {full}` while the
   display is held), or one part of the running operation; the parts do
   their per-call duties (autosave, tape); the topics that changed go out.
   Repaint from the library's `display` topic (`calcu::sessions::DisplayState`; the indicators by `shell::litIndicators` of `lcd::layoutFor`).
4. Send keys as the library's typing commands: a host key as
   `host-key-down` / `host-key-up` with what the host reported (the
   product's keyboard map in the session decides), an on-screen key as
   `screen-key-down` / `screen-key-up` (a right-click as
   `screen-key-shifted`, the wheel over the display as `wheel`), Paste Text as `paste`, focus loss
   as `focus-lost`. Keys pressed while an operation runs are dropped.
5. Start operations with their commands (`load-preset`, `reset`, `cold-boot`, `model`, `variant`, `attach`, `detach`, the
   library's `media.choose`, …; `SharpTopics.hpp`). The reply comes when the operation ends; the `busy`
   topic says it runs and whether at full speed ("Loading…"). A failure is
   also a notice. Reset, Cold boot and a model switch stop a running one.

The Qt app does this through the Qt6 component set:
`MachineController` makes the session and a `calcu::qt6::SessionHost` over
it (both in a `calcu::qt6::ProductHost`; the host folders and the settings
file are `calcu::qt6::HostFolders`, `AppPaths::folders()`), which hosts it on the GUI thread (a 60 Hz timer, one host call per
tick, the listener, the host services, harness attach in development
builds); `MainWindow` is put together from `calcu::qt6::Shell`, which draws
the menus, the control bar, Settings, About, the notices, "Loading…" and
"ROMs missing" from the topics and sends the library's commands, and keeps
the product's: the faceplate and LCD (the media controls of the bar are
the shell's: the disk's `calcu::qt6::DiskPlaceControl`, the cassette's
`calcu::qt6::TapeControl`), the INSPECTOR (the library's `calcu::qt6::InspectorPanel`
with the product's Module YAML pill) and the CE-158 panel; the program
flows of File ▸ Load Program… and of an opened
program file are the library's `calcu::qt6::ProgramLoading` (with
`CodeAddressDialog`), which the shell makes for a product with program
suffixes (`SharpShellProduct`); the host keys and the SHIFT tap are the library's
`calcu::qt6::WindowKeys`. The buzzer plays
through the library's `calcu::qt6::AudioOutput` (a QAudioSink behind the
library's `shell::SoundFeed`), at the
calculator's volume (`[sound] volume`, applied by the session to what the
sink gets). The `--shots` runner and the pacing probe
are clients of attach. The Web engine does it in the
library's worker ([Web-Client.md](Web-Client.md)). The harness `calcu`
runs the library's app session on the product's machine.

## Jobs: resumable machine work

Long machine work is a C++20 coroutine of the library
(`calcu::sessions::Task`, `Job`, `request`, `library/sessions/Operation.hpp`)
that runs inside an operation of the app session. A `Job` runs the
coroutine a budget at a time (`step(cycles)`), or straight through
(`runToCompletion()`). The core's tests type through the library's typing
engine on the machine (`tests/support/Typing.hpp`, the model's typing
profile, the waits of the product's idle rule).

A run request is never split by the budget, so a job sliced into frame
ticks makes exactly the machine calls of one run straight through. That a
preset run in parts equals one in one go is a test of the presets
(`tests/sharp_presets_tests.cpp`).

Writing one: every function that (transitively) runs the machine returns
`calcu::sessions::Task<T>` and awaits the ones it calls; take parameters by value
(except the machine and out-pointers) — a Task starts lazily, after the
expression that created it.

## WebAssembly

`tools/build_wasm_check.sh` builds `core/` and `app/` with Emscripten and runs
`tools/wasm_smoke.cpp` under node: the library's app session in virtual
time, three presets through `load-preset`, typed input. `libsharpdx-wasm.a` is the
program loaders' Rust library built for `wasm32-unknown-emscripten`
(`tools/sharpdx/refresh.sh`). Native wasm exceptions
(`-fwasm-exceptions`), no threads; there are no host links there (the
library's `NoHostLink.cpp`). The web client builds the same libraries as the `calcu1600_web`
target ([Web-Client.md](Web-Client.md)).
