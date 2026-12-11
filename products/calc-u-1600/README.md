# Calc-U-1600

Calc-U-1600 is an emulator for the Sharp PC-1500, PC-1500A, and PC-1600
pocket computers, built as a Qt6 desktop app (macOS / Linux / Windows).
The same emulator runs in the browser at
<https://calc-u.org/1600/play/>.

## Quick Start

1. From the [Releases page](https://github.com/tinue/Calc-U/releases),
   download the package for your platform. The sample presets and BASIC
   programs used below are in the
   [examples folder](https://github.com/tinue/Calc-U/tree/main/products/calc-u-1600/examples)
   of the source repository.
2. Launch the app and pick one of the presets under **File ▸ Examples**:
   each builds a machine and runs a program on it.
3. Open **Settings…** (Cmd-, / Ctrl-,), and point the **Presets folder**
   and the **Programs folder** at the downloaded `examples/` folder.
4. Pick a model (PC-1500, PC-1500A, or PC-1600) from the control bar, and
   attach a memory module and/or a plotter if you'd like to try those.
5. **File ▸ Load Program…**, pick a `.bas` file from `examples/`
   (e.g. `plotter/lissajou-1600.bas` on a PC-1600), and `RUN` it.
   `examples/README.md` lists what else is in there.

## Status

This is a **beta release**. The emulation itself is complete and
working: all three models run their real firmware, not a simulated
subset. Future releases will focus on the surroundings around that core
— things like the debugger and the Inspector — rather than the emulation
itself. What changed in each release is in [CHANGELOG.md](CHANGELOG.md).

## Web version (preview)

<https://calc-u.org/1600/play/> runs the same emulator in the browser,
compiled to WebAssembly, with the desktop app's faceplate, menus, control
bar and panels. It is a preview, made for tablets and desktop browsers; a
phone works, and in landscape it shows the calculator alone. The browser
can install it as an app (<https://calc-u.org/1600/calc/app/>), which
then runs offline.

- **File ▸ Examples** has the bundled examples; **File ▸ Load
  Preset…** loads your own.
- Modules, disks and cassettes you save stay in the browser.
  **File ▸ Import Media…** brings files in, **File ▸ Saved
  Media…** downloads or deletes them. Only one tab saves; a second tab
  says so.
- A link can choose the model (`PC-1500`, `PC-1500A` or `PC-1600`) and a
  bundled preset to start with:
  `https://calc-u.org/1600/play/?model=PC-1600&preset=plotter/lissajou-1600.pc1600`.
- Not in the browser: the debugger, the serial ports, the host drive
  `S3:`, and Machine ▸ Trace and Run Log ▸.

## Documentation

**Using the emulator**

The user guide is the help: on the web at <https://calc-u.org/1600/>, and
as Markdown in [help/](help/) (its product parts; the parts shared with
the family's other products are in
[library/help/](../../library/help/)). Each release carries it as
`Calc-U-1600-help.zip`. Start with
[Introduction](help/01-introduction.md) and
[Getting started](help/02-getting-started.md); the
[keyboard map](help/10-keyboard-map.md) has every host key, and
[the host drive](help/09-host-drive.md) a folder on your computer as
PC-1600 drive `S3:`.

- [Examples](examples/README.md) — what each sample preset and program does.

**Writing programs for the PC-1500 / PC-1600**

- [Debugger](help/07-debugger.md) — debugging machine code (and the ROMs)
  from VS Code: your own programs, programs found online, ROM extensions,
  firmware analysis.
- [Calc-U Debugger Manual](https://github.com/tinue/Calc-U-SDK/blob/main/docs/debugger/manual.md) — the VS Code
  extension of Calc-U-SDK: installation, debugging, settings.
- [PC-1500 keyword modules](help/09-keyword-modules.md) — how a ROM
  extension adds BASIC commands to the PC-1500.

**Module definitions**

- [Module definitions](help/09-module-definitions.md) — what a
  `.module.yaml` describes, and why.
- [Module definition format](help/10-module-definition-format.md) — every
  key of a `.module.yaml` file.

## Serial port

The emulated PC-1600's RS-232C port appears on your computer as a serial
port file, `calcu1600-rs232c.serial` (the CE-158's as
`calcu1600-ce158.serial`) — **macOS and Linux only** for now. Point any serial program at it, for example
[Sharp-Data-Exchange](https://github.com/tinue/Sharp-Data-Exchange) to copy
programs to and from the calculator. The help's
[COM ports](help/09-com-ports.md) chapter has the settings.

## License

Copyright (C) 2026 Martin Erzberger. Calc-U-1600 is free software,
licensed under the [GNU General Public License, version 3](../../LICENSE)
(GPLv3); see [NOTICE](NOTICE) for the full copyright notice.

It's built on [Qt6](https://www.qt.io/), used under the LGPLv3 -- see
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) for Qt and other
third-party components (including the `roms/` ROM images, which are
third-party copyrighted material not covered by this project's license).

---

Building Calc-U-1600 from source, or working on the emulator itself? Start
at [docs/developer/README.md](docs/developer/README.md).
