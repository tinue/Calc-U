# TO DO
Unsorted collection of ideas, bugs, observations etc.

## Core emulation
- **Keep memory on model switch** - A switch starts a new machine, so the RAM is lost (except the TI-58C's constant memory). Needs memory kept per model.
- **Emulation speed control** — a multiplier to run the emulator faster or slower than real time.
- **Rework display scanning** - Simple scanning on DIGIT 0 vs. scan per digit; Still open issues with the latter
    - **Split TMC 0501 and SCOM** - Take this to the extreme, and support out of phase DIGIT / KEY shenanigans

## Settings
- **Enable/disable persistency** - For TI-58/59 (TI-58C always is persistent by design)

## UI
- **Keyboard support** for debugging panels — the calculator itself is done (the Qt6 app and the website's `/59/play/`, see `docs/developer/App-Layer.md` § "Physical Keyboard Mapping"); the debug panels and the printer were deliberately left out. On the desktop all three panels are visible at once, so Space (R/S vs. STEP) and Ctrl+C/Ctrl+X (printer tape vs. selected debugger text) have no unambiguous owner.
- **Keyboard support on iPadOS** — an iPad with a hardware keyboard is a plausible case. The map is platform-neutral (`app/TITyping`); the Swift app's `KeyboardView` and a focus story for the portrait page navigation would need work.
- **The Web and iOS bars never drop the model picker** (`CalcU59.jsx` `useShellBarFit` ignores `dropped`; `TIBarFit` likewise); Qt does, so the CHANGELOG says "desktop window".

## Debugger
### CPU Debugger
- **Break points** The run control has PC breakpoints on the debug target `TMC0501` (`docs/developer/Debug-API.md` § "Breakpoints"), set only through the session's `break` (the harness's `break TMC0501 <address>`); the core's own `TI59Machine::addBreakpoint` is used only by the tests. Remaining: a UI in the GUIs (through the app layer, `app/`), then conditional triggers (register content, IDLE-RUN change, and more).
- **Latch keyboard entries** Support catching a keypress in single step mode: while the debugger is frozen, a key press is lost (the ROM accepts a key only when two scans one display sweep apart see it).

### Calculator Debugger
- **Break points** Support break points (e.g. STO content, t content, PGM step) — unlike the CPU Debugger, nothing exists here yet, not even PC-level.
- **Latch keyboard entries** Support catching a keypress in single step mode.

## Various
- **Event callbacks** — push notifications for display updates and register changes, replacing the current polling model.
- **Card stacking in the GUI** — presets feed cards (`card:`, `arm:`; `docs/formats/preset.md` §5.2); what remains is letting a user queue a stack by hand.
- **Card sound** — play a recorded card pass, with the emulator's pass timed to match (a real pull-through takes 1.155 s, the emulator's 0.43 s).
- **REST API** — scripted control of a running app. Headless runs (the harness `calcu --product c59`, `docs/developer/Harness.md`) and GUI decoupling (`app/`, `docs/developer/New-GUI-Guide.md`) are done.
- **Help pictures by scenarios** — make the help's pictures by scripted scenarios, as Calc-U-1600 does.
- **Frozen** - Visually indicate when the calculator is frozen in one of the debuggers (mostly useful on iPhone, where only one panel is visible at a time)

## Documentation and checks
- **`c59 partition` right after `c59 asm clear`** answers `0-1`: the calculator is restarting (`app/TIPresetCommands.cpp`); refuse it, or wait until the partition is set.
- **Solid State ROM module files accept unknown keys** (`core/ModuleFile.cpp`, `readModuleFile`), against `docs/formats/README.md` §1: refuse them, best before a format change; the bundled files use `chip`, `notes` and others, so allow those first.
- **Checks by hand** — a loaded ASM overlay on a model switch (removed or kept); the preset format's speed-dependent `Adv` text against the behaviour; the tutorial's iCloud advice; `.keystrokes.yaml` files in Load Preset.
- **`saveas: { card: }` on a TI-58** is accepted; `docs/formats/preset.md` allows it on the TI-59 only.
- **Module cue cards accept `pencil-color`** (`app/ModuleCueCards.cpp` reads them as stand-alone cue cards); `docs/formats/cue-card.md` does not allow it there.
- **`kPolledHardware`** is set by `core/TMC0501.cpp` and read by nothing: use it or remove it.
- **`tools/calcu59.py`** configures the shared `build/tools` with `-DCALCU_PRODUCT_1600=OFF`.
- **ROM articles** say "library module" and "the emulator" (TI-59-ROM-Dev `disasm/fastmode.md`, `disasm/printerinterrupt.md`, the ROM guides): use the glossary's terms.
- **Help pictures to retake** — `app-screenshot.png`, `ipad-13-2752x2064.png`, `ipad-2752x2064-asm.png`, `iphone-duo-2852x2006.png`, `cuecard-key-grid.png`, `cuecard-single-label.png`, `iphone-debug.png`; missing: the Mac window with its menus, the iPhone bar with More open.
- **Duo debug header** wraps mid-word.
- **`TIShell.mm`**: three `static_cast` enum mappings (lines 107, 237, 238).
- **Trace display snapshot** — a trace carries no display state (digits, control, decimal point position), so a trace cannot redraw the display.

## Far out (if ever)
- **Additional calculator models** Such as TI-57
