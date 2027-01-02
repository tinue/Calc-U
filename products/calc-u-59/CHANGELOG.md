# Changelog

## [3.2.0] - work in progress
- **Display:** the Classic style shows the digits as the TI-59's LED chips do, each segment a row of small bars, and is as bright as Modernized; in both styles the decimal point is a small bar set apart from the digit.
- **Cue cards:** texts look as on the printed cards: real sub- and superscripts, boxed keys, bars, roots; a label too wide for its cell no longer shrinks its neighbours.
- **Cue cards:** new markup: any text in `_{…}` and `^{…}`, `\key{…}`, `\small{…}`, `\bar{…}`, `\root{…}{…}`, `\stack{…}{…}`, `\angl{…}`.
- **Modules:** every module has its cue cards, as printed by TI; those of Structural Engineering, whose manual is lost, and of Agriculture are written from their programs and TI's short guide, and the help says how to use both modules; those of Master Library and Leisure Library are corrected from the originals, that of RPN Simulator's program 01 is written from its manual, which prints none. Thanks to morten64 for the work on the Math/Utilities cards.
- **Menus:** Machine ▸ Module ▸ chooses the module, Machine ▸ Program ▸ one of its programs by title; both are in More too. A click on the empty cue card area or on a module's card lists the programs as well. Programs a module uses only internally are not listed; their cards say so.
- **Debugger:** shows the steps of the programs of Investment and Structural Engineering too.
- **Mouse:** a right-click on a key presses 2nd and the key. <!-- appstore: skip -->
- **Presets:** `family: TI-59` in place of `model:` makes one preset for the TI-58 and the TI-59.
- **Harness:** `preset-list` in JSON gives `models`, a list, in place of `model`. <!-- appstore: skip -->
- **Harness on Windows:** `calcu` takes file names with other than ASCII characters as arguments, and `paper png` writes to them. <!-- appstore: skip -->
- **Linux:** the app names a missing system library and the package to install instead of not starting; the file dialogs also list suffixes in capitals. <!-- appstore: skip -->
- **Harness:** `about` names the product's version, the protocol and preset versions and the ROM files with their MD5s; `idle-state` in JSON names what is `busy`. <!-- appstore: skip -->

## [3.1.0] - 2026-12-05
- **Fixed-width text:** the paper and the debugger use the app's own font, JetBrains Mono, on every platform; a Linux desktop with a proportional fixed font no longer breaks the debugger's columns. <!-- appstore: skip -->
- **Keys:** fast typing loses no key: a key pressed while another is down goes down once that one is up, and a key typed right after a Shift binding (Shift+A for 2nd A) is no longer dropped.
- **Settings:** Startup presets lists each preset by a short name (the bundled ones: ML + PC-100C); on iPhone and iPad a long name no longer grows its row, so the rows below it can be tapped again.
- **Paper:** detaching the PC-100C keeps its paper in the panel, dimmed, with Copy and Cut, until the printer is attached again; on iPhone and iPad the empty paper with no printer fills the panel, its hint at the top.
- **Control bar:** a desktop window too narrow for the whole bar leaves out the model picker (Machine ▸ Model ▸ and More have it). <!-- appstore: skip -->
- **Debugger:** in LRN mode the CALCULATOR tab marks the step the display shows, the one the next key writes.
- **Linux:** on a Wayland desktop (Raspberry Pi OS) the AppImage opens its window, with a title bar. <!-- appstore: skip -->
- **Harness:** `coverage on` and `coverage save <file>` replace `c59 coverage`. <!-- appstore: skip -->

## [3.0.0] - 2026-11-28
- **One code base:** Calc-U-59 shares one library with Calc-U-1600: menus, Settings, presets, the debugger and the saved files work alike everywhere. Files of 2.3.0 are not read (presets, ASM overlays, cards and the TI-58C's memory have new formats, the settings start at their defaults); the help's "Media files", "From 2.3.0" shows how to convert them.
- **Mac:** the Mac app is the Qt desktop app of Windows and Linux (Apple silicon, macOS 15.8 or later), without iCloud sync of its own: cards and the TI-58C's memory are in `~/Calc-U-59`, or in an iCloud Drive folder chosen as the save folder. <!-- appstore: skip -->

### New and changed
- **Presets:** a new YAML format with key IDs (`- key: Pgm`), built from a cold boot at full speed, waiting until idle after each item, refused whole on an error; new `expect:`, `not-expect:`, `screenshot:` and `copy-paper:`; a startup preset per model in Settings, your own file on every platform.
- **Magnetic cards:** one file per card, with its cue card; sides 0 and 1; "Fit Card" is "Arm Card".
- **Calculator:** changing the module or the printer power-cycles the calculator; the TI-58C's memory keeps its partition and display format; Adv and R/S behave the same at every speed; new faceplate and cue card art.
- **Controls:** every bar ends with More, which holds every menu item; the module is chosen on the bar; a control that can't be used now is disabled, its reason in the tooltip.
- **About and app log:** About shows support information with Copy for a bug report; Help ▸ Show App Log, its level in Settings; the debugger's LOG tab is RUN LOG.
- **Examples:** Life, Conway's Game of Life on the PC-100C.
- **Printer window:** on the desktop and in the Web app on a computer, the paper moves into its own window and back. <!-- appstore: skip -->
- **Web calculator:** menus in the wide layout, cards through Import Media… and Saved Media…, every model and module offline, light or dark. <!-- appstore: skip -->

### Fixed
- **Speed:** at regular speed the TI-59 ran 0.13 % and the TI-58C 0.10 % slow.
- **Keyboard:** at full speed one Adv fed many lines; a second key pressed while another was held released the first.
- **Calculator:** Reset set the partition back to the ROM's default and ignored CPU FREEZE ON START; the PC-100C's TRACE switch went off at each detach and model switch; keycode 65 showed as |x| instead of ×.
- **Presets:** a step naming a missing card made and saved a blank one.

## [2.3.0] - 2026-11-07
- **Web calculator:** the installed app follows the device's rotation: upright the calculator and printer pages; in landscape side by side with the debugger on tablets, an opened iPhone Duo and large windows, with the printer on a phone. <!-- appstore: skip -->

### Fixes
- **Display:** rare undocumented display states look as on a real TI-59 (the double quote and apostrophe, the degree sign, the "C" indicator), and the "C" indicator's brightness changes as on the real one while a program runs.
- **Web calculator:** the installed app starts offline (open it once online to update), and on iPhone and iPad no blue line is drawn around it after the first tap. <!-- appstore: skip -->

## [2.2.0] - 2026-11-03
- **Presets:** `PROGRAM:` and `REGISTERS:` after `KEYSTROKES:` change a stopped program; `InsertCard:`, `ArmCard:` and in-file `CARD:` blocks feed cards; `PrinterTrace:`, `CutPaper:`, `DebugPanel:`, `Freeze:`, `FreezeOnStart:`, `Step:` and `Resume:` operate the controls; `SKIP-RESET:` and the virtual key `99` are gone.
- **Drag and drop:** a preset dropped on the window runs, a card dropped on a TI-59 is fitted (now also on the Mac). <!-- appstore: skip -->
- **Magnetic cards:** two sides in one file; the corners of the fitted card feed a side and show its bank; `InsertCard: Name:2` picks the side; old cards stay one-sided.
- **iPhone Duo:** opened flat, calculator, printer and debugger side by side; otherwise as on the iPhone.
- **Web calculator:** Keyboard Feedback is Off or Click Sound (Vibrate is gone); every module and preset works offline. <!-- appstore: skip -->
- **Fast mode:** the reset routine clears the whole memory on the TI-59 and TI-58 and keeps t, as measured on a real TI-59; `characters-fastmode.ti59` follows.
- **Debugger:** a plain Reset runs the reset routine out of sight; use a clean reset to watch it.

### Fixes
- **Reset:** no longer loses R29 on the TI-59; a clean reset on the TI-58 and TI-59 is an ordinary reset.
- **Debugger:** in a short window the CPU tab no longer covers the tabs.
- **Magnetic cards:** older card files show their saved bank badges.
- **iPad:** the debugger's background stays inside the safe area.
- **Web calculator:** the installed app fills the iPhone's screen. <!-- appstore: skip -->

## [2.1.0] - 2026-10-25
- **Web calculator:** rebuilt with the apps' features: the real artwork, all three models, the PC-100C, cards, presets, Settings and, in the wide layout, the debugger; installable and offline. <!-- appstore: skip -->
- **Presets:** `WaitFullSpeed:` is gone (put `FullSpeed:` before the key that starts the program); an unknown directive or a `Wait:` without a unit is an error.
- **TI-58C:** runs at the measured speed of a real one (2.6 % faster); error blink 0.91 s alone, 0.71 s on the PC-100C.
- **Printer:** prints at the measured speed of a real PC-100 (a line 0.29 s on the TI-59), 15 % slower on the TI-58C; the printer interrupt cuts a line as on the real printer.
- **Examples:** `calendar-09-dispatch.ti59` prints 2026 in 75 s.

### Fixes
- **Presets:** a too large `PARTITION:` aborts a `SKIP-RESET` load; `SKIP-RESET` with `PROGRAM:` keeps the data registers.
- **Debugger:** the CPU tab no longer stands still during the TI-58's error blink.

## [2.0.0] - 2026-10-21
- **Windows and Linux:** a desktop app for Windows (x64, ARM64) and Linux (x86_64, aarch64) with the Mac app's features; files in `~/Calc-U-59`. <!-- appstore: skip -->
- **Web calculator:** runs the apps' emulator, loads faster and updates itself. <!-- appstore: skip -->
- **Speed:** the calculator runs at real speed (it was 17 % slow on the Mac); the error blink of the TI-59 and TI-58 matches the real ones.
- **Display:** the LED display looks as the eye sees the real one: no dark flashes, sin dims it, the error blink doesn't flicker.
- **Full speed:** holding the display also speeds up printing.
- **Debugger:** the CALCULATOR tab shows X, the working value and the status register; STEP advances as SST; steady values while running.
- **Examples:** `fastmode-sst.ti59`, `printer-interrupt.ti59` and `calendar-09-dispatch.ti59`.
- **License:** GPLv3.
- **User guide:** at https://calc-u.org/59/, the web calculator at https://calc-u.org/59/play/.

### Fixes
- **TI-58C:** `REGISTERS:` fills the right registers; a preset's cue card comes back after a restart.
- **Model switch:** keeps the printer setting and the LOG, and no debugger freeze.
- **Presets:** the first key of KEYSTROKES is no longer lost; a module that can't be loaded shows an error.
- **Debugger:** a trace file that can't be written or is full shows an alert.
- **Printer:** Copy as image keeps 600 dpi for printer-interrupt tapes.

## [1.7.0] - 2026-09-15
- **Error messages:** say what failed to load (state file, card, ASM), and name a file that isn't UTF-8.
- **Cue cards:** `PencilColor:` (`black`, `pencil`, `sharpie`) for text that stands out from the template's lines.

### Fixes
- **Keyboard:** iOS 27 dropped key presses.
- **Cue cards:** `\blank` labels survived no save and reload of `ti58c.mem`.

## [1.6.0] - 2026-08-13
- **Keyboard:** the Mac app takes the physical keyboard: digits, the operation keys (`Esc` CLR, `Enter` =, `<` +/−), `a`–`e` and Shift+`A`–`E`, EE and parentheses.
- **App icon:** Liquid Glass, with Light, Dark, Tinted and Clear.
- **State files:** `Trace:`, `FullSpeed:` / `RegularSpeed:` and `ZeroElapseTime:` / `ReportElapseTime:` in KEYSTROKES.

### Fixes
- **State files:** `REGISTERS:` 60–99 on the TI-59 went to the wrong registers.
- **Keyboard:** a key could stay down when its view went away mid-press.
- **iOS:** buttons shifted with Button Shapes on.

## [1.5.0] - 2026-07-02
- **Printer:** the printer interrupt ("High Rez Graphics", PPX Exchange 1982) works; see `texas-print.ti59`.

### Fixes
- **Printer:** blank lines (Adv) match the real PC-100A/B/C.
- **Debug log:** no more crash or slowdown at DEBUG level.

## [1.4.0] - 2026-06-29
- **State files:** `MODEL:`, `WaitFullSpeed:` and `SKIP-RESET:`; loading one clears the paper.

### Fixes
- **ASM overlay:** no spurious time-out; FREEZE ON START also stops an overlay's Run.
- **CPU debugger:** KEY instructions without a spurious digit.

## [1.3.0] - 2026-06-19
- **Calculator debugger:** traces and steps module programs.
- **Portrait:** the debugger in portrait too (Settings).
- **ROM heatmap:** a block's address on hover or touch and hold.
- **Debugger:** flags in nibbles; hold STEP to step four times a second.

### Fixes
- **Debugger:** RESUME left of FREEZE; registers A–E and Sout MSN first; FREEZE ON START on a key or reset; TRACE stops at the size limit.

## [1.2.0] - 2026-06-10
- **CPU debugger:** the live view shows what the frozen one does; a ROM heatmap; debuggers always on.
- **Examples:** more of them.

### Fixes
- **Debugger:** tabs named Calculator, CPU and Log; no jumping buttons; the arrow in PROGRAM STEPS.
- **ROM:** an error in the Datamath ROM image.
- **Faceplate and cue cards:** key 9's drawing, empty cue card labels.

## [1.1.1] - 2026-05-15

### Fixes
- **File pickers:** Select File and Preset no longer stop responding after several uses.

## [1.1.0] - 2026-05-15
- **Modules:** 14 Solid State modules, chosen in Settings.
- **Cue cards:** a cue card panel; the cards of every module program, switching with the program.
- **Card files:** the `.U59` text format, with the card's cue card.
- **State files:** choose the module and the printer.
- **Full speed:** touch and hold the display.
- **Reset:** haptic and audio feedback.
- **Help:** at https://www.calcu59.ch.

### Fixes
- **TI-58C:** the cue card survives a restart.
- Loading a preset could delete the end of the program; printer scrolling could hang the Mac app; a printer copy pastes into Pixelmator.

## [1.0.0] - 2026-05-04
- **App Store:** first iOS and iPadOS release.
- **Faceplate:** better key hit areas and press feedback; a dot-matrix LED font beside the modern one.
- **Display:** no stale digits while computing; the decimal points glow on.
- **Speed:** the TI-58 and TI-58C run at their real clock.
- **Battery:** the emulation stops in the background; the TI-58C's memory survives the app being ended.
- **Examples:** programs showing fast-mode quirks.

## [0.4.0] - 2026-04-24
- **Faceplate:** edge to edge, the card over it, dark mode throughout; fixed borders on iPad mini.
- **Printer:** can be switched off; a printer button in landscape.
- **Debugger:** three tabs (LIVE, CPU, LOG), the ASM overlay in CPU; the frozen view shows the right next instruction and registers.
- **Display:** updates while the calculator is idle.
- **Disassembler:** KEY masks right, no `+0`/`-0` on `ADD #0` / `SUB #0`.

## [0.3.0] - 2026-04-18
- **Calculator:** subroutine returns (P/R, the transcendental functions and more) jumped to wrong addresses.
- **TI-58C:** stores and recalls registers and steps, 64 registers, its own constants for the functions; its memory is a readable text file saved at once; presets set H00–H03; partitions as on the TI-58.
- **Clean reset:** Cmd+Reset on the Mac, long press on iOS, zeros every register.
- **Settings:** the startup model and the trace file's place.
- **Examples:** a TI-58C repartitioning preset.

## [0.2.0] - 2026-04-06
- **TI-58C:** the real ROM and constant memory.
- **Display:** the "C" indicator as on the hardware.
- **Printer:** the PC-100C's busy timing.
- **Debugger:** a binary execution trace (`TI59_TRACE.bin`).
- **Files:** state files in iCloud Drive.
- **iPhone:** icon-only card buttons upright.
- **Examples:** RAM test presets.

## [0.1.2] - 2026-03-30
- macOS 15 and iOS/iPadOS 18 or later.

## [0.1.1] - 2026-03-29
Broken, do not use.

## [0.1.0] - 2026-03-28
- **First release:** the TI-59 and TI-58 (TI-58C as a TI-58 with kept memory), the Master Library, `.ti59` / `.ti58` presets, magnetic cards as files, the PC-100C paper with copy as text or image, and a debugger on macOS and iPad landscape.
