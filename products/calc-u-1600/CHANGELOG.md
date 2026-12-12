# Changelog

## [1.0.0] - work in progress
- **Linux:** when the system lacks a library the AppImage needs (Ubuntu 26.04 may lack `libOpenGL.so.0`), the app names it and the package to install, in a dialog when started from the desktop, instead of not starting. <!-- appstore: skip -->
- **Debugging with the source's memory module:** a program debugged from VS Code gets the memory module its source names (`.mem ce155`; `.mem1` and `.mem2` on the PC-1600) plugged in before the machine starts, on top of the clean-start preset and replacing what that puts into the slot; one per machine is enough, the debug presets bring no module any more. A module the model does not take is refused with the reason.
- **Debugging code that takes arguments:** "Debug current file" types `CALL` only for a source with `.entry`; one without it (started with `CALL &7C01,X`) is loaded only, and the DEBUG CONSOLE shows its `.usage` lines for you to start it; cuasm's `.breakpoint START` (cuasm 0.9.2) stops there once.
- **Assembly sources for their models:** a source names each model it runs on (`.machine pc1500a`, cuasm 0.9.2); one for other models is refused before it loads, by open, Load Program…, a preset and VS Code alike, and says which it is for. A preset's `program:` names the machine and module to assemble a source for (`machine: pc1500a`, `mem: ce155`), in place of its `.machine` and `.mem`. A `.machine pc1500` source runs on the PC-1500 only now: name `pc1500a` too where it runs there.
- **Loaded code that starts:** a program dropped or loaded with Load Program… whose file names its start is started and the machine is yours again at once: code that runs on, loops or hangs no longer keeps "Loading…" up (for up to an hour) with the keys refused. A preset still waits until its machine is idle.
- **Focus:** a window that loses the focus (a file dropped from another app, a switch to another window) lets go of the keys held, but no longer stops what is being typed: a paste goes on, and code loaded with a start address starts (it was typed half, with a "The focus was lost." dialog).
- **Assembly sources:** the machines' ROM names are built in (cuasm 0.9.1): `.include "PC1600.inc"` (`PC1500.inc`, `PC1403.inc`, …) needs no file beside the source. One that does not assemble is refused with cuasm's first error and how many more there are, not a dialog of hundreds of lines; all of them go to the app log.
- **Linux:** the file dialogs (Load Program…, Load Preset…) also list files whose suffix is in capitals (`FB.BIN`, `GAME.BAS`). <!-- appstore: skip -->
- **VS Code extension in Calc-U-SDK:** the debugger extension, the assemblers' installer, the commented ROMs and the Python test kit are now Calc-U-SDK (https://github.com/tinue/Calc-U-SDK); its one extension, Calc-U Debugger, replaces calcu1600-debug (uninstall it) and keeps its settings.
- **Python tests in Calc-U-SDK:** the pytest driver is now the package `calcu-testkit` there (`from calcu_testkit.pc1600 import Machine`, `pytest_plugins = ["calcu_testkit"]`); it also runs the installed app (`Calc-U-1600 --serve`) without a checkout.
- **ROM sources in VS Code:** stepping into the ROM shows the SDK's annotated disassembly of the ROM the machine runs (`c1600.romSources` adds your own); elsewhere a disassembly made on the fly, so the editor stays on the instruction the CPU stands on.
- **Register names** as the CPU manuals write them (AF, PC, IFF1; A, X, PU; the flags C, Z, PV): in the harness, the debugger, VS Code and the Python test API; lookups ignore case, so `pc` still works.
- **Bank 3a / 3b:** the PC-1600's two ROM halves at bank 3 are banks 3a (P1-B3) and 3b (P1-B3B) in the debugger, harness, traces and VS Code; `bank: 3` must become one of them.
- **Traces name the bank:** each Z-80 instruction in a PC-1600 trace carries its banks (format version 4; `read_trace.py` prints `3b:4021`, and still reads version 3); profiles, coverage and watch logs name banks too (`bank=3a`, `0x02/0x05` with Slot 2's vertical bank).
- **Harness without a checkout:** `Calc-U-1600 --serve` runs the harness without a window on the ROMs and examples it carries, as `calcu --product c1600 --json serve` does; `about` names the product, its version, the version of the harness protocol (0.9), the preset format and the machine's ROM files with their MD5s; the debug server tells VS Code its version and that of its protocol (0.9; `c1600/hello`). Calc-U-SDK from 0.9.7 on needs both protocol versions.
- **ROM names in the debugger:** a program's equates for ROM routines (an include) no longer rename ROM addresses in the call stack and the disassembly: the ROM's own labels stay.
- **Disassembly in cuasm syntax:** the debugger (VS Code's disassembly made on the fly, Disassembly view and call stack) and the harness's `disassemble` and `history` write instructions as Calc-U-Asm's cuasm writes them, as the SDK's ROM sources are written (`sjp 0xE33D`, `ld a, (ix + 0x05)`; undocumented Z-80 instructions as instructions, the LH5801's undocumented `vej 0xF8` … `vej 0xFE` too).
- **cuasm listings:** only cuasm's debug info (`.dbg.json`) is read as a listing; sc61/sdas/zasm listings are no longer read (convert the source with `cuasm convert`); `source` is gone from `program` and `listings` (the debug info names its sources): remove it from a preset's `debug:` block, which refuses it.
- **Load Program…:** File ▸ Load BASIC Program… and Load Machine Code… are one Load Program…, beside Load Preset… and Examples: the file's content decides how it loads, as for a drop (a headerless `.bin` still asks its address); a preset chosen there is refused; an assembly source (`.asm`, with `.machine`) is assembled by the built-in cuasm and loads as its CE-158 or PC-1600 file would, its includes read from its folder; one that does not assemble is refused with cuasm's messages; its `.usage` lines say how to start it, in place of the advice the loader guesses (harness: `start-usage:`). What was loaded and how to keep and start it goes into the INSPECTOR's text instead of a dialog, so it stays visible while you type. The harness's `open` and `load-code` take it too.
- **Assembly sources in presets:** a preset's `program: { file: x.asm }` assembles the source with the built-in cuasm and loads its file, the includes read beside it; its `.entry` starts it; `defines: { NAME: value }` sets its `NAME ?= …` constants (cuasm's `-D`); a source that does not assemble is the preset's error with cuasm's messages; the memtest examples load `memtest.asm` with the `ENTRY` of their machine; a preset empties the INSPECTOR, which then shows how to start the loaded code, as after Load Program… (a source's `.usage`).
- **Starting machine code:** a loaded file whose header names a start address (not 0 or &FFFF) is started with its `CALL`/`XCALL`; any other is not started and nothing is typed: the INSPECTOR says that no start is given and where the first byte is (harness: `start:` empty, the guess in `start-note:`). The address dialog asks the load address.
- **Programs folder:** `[folders] programs` (Settings ▸ Folders ▸ Programs folder) replaces `basic-programs` and `machine-code`; the first start takes it over from them (a fixed folder first, else the BASIC folder).
- **ROM sources from cuasm's debug info:** where the SDK's ROM source `X.asm` has its `X.dbg.json` beside it (made from it as it is now), the debugger places the source's lines from it, tables and texts too, and every label at its address; a stale one or none: the addresses in the comments, as before.
- **Assembling in the Debug Console:** while stopped, VS Code's Debug Console assembles with the built-in cuasm and writes into memory: `asm 0xC100 <instruction>[; …]` at once, printing each instruction's bytes; `asm 0xC100` alone a line at a time until an empty line or `.` (a line that fails is reported, the ones before it stay); `asm undo` / `asm undo all` write the old bytes back. Listing and ROM symbols work as names, a block's labels become symbols; the selected thread's CPU (the PC-1600's Z-80 or LH5803, `cpu=z80u` for undocumented Z-80 instructions), `bank=`, `pu=`, `pv=` after the address choose where it writes; ROM and I/O are refused, nothing written; a listing line written over no longer counts for source. The harness has the same `asm`.
- **Harness:** `list-basic` replaces `c1600 list-basic`; the Testkit's `listing()` needs Calc-U-SDK 0.9.8.

## [0.9.1] - 2026-12-05
- **Control bar:** a window too narrow for the whole bar leaves out the controls the menus also have (the CE-158, the CE-150 or the printer picker, then the model picker).
- **Fixed-width text:** the INSPECTOR, the CE-158's printer output and the display's status words use the app's own font, JetBrains Mono, on every platform, sized by the system's text size; the INSPECTOR's text shrinks to fit the panel.
- **Sound:** Settings ▸ Sound ▸ Volume, 0 (off) to 100.
- **Settings:** Startup presets lists each preset by its name alone.
- **Keys:** fast typing with keys rolled over loses none, and a fast shifted character (`"`, `;`, `:`, an accented letter) is no longer lost.
- **Paper:** a plotter taken out keeps its paper in the panel, dimmed, with Copy and Cut, until another is plugged in.
- **COM ports:** a serial port file exists only while its port does: `calcu1600-rs232c.serial` while a PC-1600 runs, `calcu1600-ce158.serial` while the CE-158 is plugged in.
- **Presets:** `type:` takes the computer's date and time (`{{ year }}`, `{{ minute:02 }}`, …); a listing in the preset (`text: |`) loads at once like a `.bas` file; `typed: true` is gone.
- **Loading programs:** a listing with its statements lined up in a column loads.
- **Floppy disks:** saved as `sharp-floppy` version 3, the disk file of every Calc-U floppy drive; 0.9 disks are read as they are.
- **Host drive:** Host Drive… swaps the mounted folder without a power cycle.
- **INSPECTOR:** the PC-1600's `ADTBL` entries give slot and bank as the ROM reads them (banks 4 to 7 too) and mark a program module's blocks.
- **Linux:** the AppImage opens its window on a Wayland desktop (Raspberry Pi OS), with its title bar; the taskbar matches the window to the app's menu entry.
- **Harness:** `load-basic`, `load-code`, `inspect [<view>]`, `tape record`, `tape status` and `host-drive <folder>|off` replace their `c1600 …` forms and `program-kind` replaces `c1600 file-kind`, the topic `tape-counter` replaces `c1600.tape-counter`, and `c1600 type-basic` is gone (in the Python test API `type_basic()`); `watch … log` with `watch-log <file>` writes watch hits to a file without stopping, `coverage on|save|off` counts the instructions run; `audio` records all of a long `wait` or typed line.

## [0.9.0] - 2026-11-28
- **One code base:** Calc-U-1600 shares one library with Calc-U-59: menus, Settings, the control bar, presets, the debugger and the media work alike on the desktop and the Web. Presets are format 2, floppy disks version 2 with sides 0 and 1, modules `.module.yaml`, a cassette a definition naming its WAV, and the settings start at their defaults; the help's "Media files", "From 0.8" shows how to convert. The harness `calcu --product c1600` replaces `pc1500_cli`, `pc1600_cli` and the probes; the VS Code debug type is `c1600` (edit `launch.json` and `tasks.json`).

### New and changed
- **Help:** the user guide at calc-u.org/1600.
- **Presets:** wait until idle after each item; `not-expect:`, regular expressions, `cut-paper:` and `copy-paper:`; bundled startup presets per model; your own preset in the browser too.
- **New hardware:** the CE-150's cassette on the PC-1600 (MODE 1); Slot 2 modules 256K custom (256 KB) and superRAM r4 by spellbound (1 MB, its SRAMINIT.BIN not included).
- **Modules and media:** choosing a module power-cycles the machine; Name & Save and the same pickers for modules, disks and cassettes everywhere; a dropped or opened file goes where it belongs.
- **Machine:** full speed doesn't spin the prompt; a held key auto-repeats as the ROM does; Machine ▸ Run Log ▸; Reset All is Cold boot.
- **Paper:** always shown, kept through detaching and model switches until Cut, and in a window of its own on the desktop; the main window reopens at its place.
- **Control bar:** a printer picker and a CE-158 button on the PC-1600; More (⋯) at the end of every bar; a phone upright shows the panels alone.
- **About and app log:** support information with Copy; Help ▸ Show App Log, its level in Settings or `--app-log-level`.
- **Installers:** the Windows installer shows the licence and starts the app; Linux knows the presets' file type.
- **Host drive `S3:`:** behaves like the MEP r4 (prompt, `CDIR ".."`, `\`, directory mode, file dates, RENAME's errors).
- **Python test API:** automated tests with pytest (`tools/machine/`).

### Fixed
- **macOS:** the app fell behind real time in the background.
- **Plotter:** after a Reset it plotted over the earlier plot.
- **PC-1500 machine code:** a load that met non-RAM wrote part of the file; it now writes nothing.

## [0.8.1] - 2026-11-14
- **CE-161:** battery-backed, with its write-protect switch (Name & Save ▸ Write-protect, `saveas: live protected slot-1:<name>`); a protected CE-161 works as a program module on the PC-1500.
- **Card files:** `write-protect:` is `protected` or `unprotected`.

## [0.8.0] - 2026-11-07

### New
- **Web version (preview):** at <https://tinue.github.io/1600>, installable and offline, with the faceplate, menus, control bar, INSPECTOR, paper and CE-158 printer; media stays in the browser (File ▸ Import Card, Disk or Tape…, Saved Media…); `?model=` and `?preset=`; no debugger, serial ports, host drive or TRACE/LOG; `Calc-U-1600-web.zip` to host it yourself.
- **Names:** presets carry `preset-name:` and `description:`, cards and disks `description:`; File ▸ Examples; Settings ▸ Default presets lists them by description.
- **Cassette:** the CE-150 and the CE-1600P (MODE 0) `CSAVE` and `CLOAD` WAV tapes in a tape folder, with a counter; compatible with Pocket Tools and real recordings.
- **Fast-load WAVs:** Load BASIC Program…, Load Machine Code… and a drop read a PC-1500 or PC-1600 tape WAV straight into memory.
- **Memory-slot cover:** a 3D-printable cover for the PC-1500/1600 (`3d-print/memory-slot-cover.scad`).

### Changed
- **INSPECTOR:** replaces the Debug panel: more pointers, grouped and decoded (three wrong PC-1500 entries gone), Memory ▾ tables and Dump ▾ hex dumps; `--inspect <view>` in the CLIs.
- **`format-version: 1`:** required in presets and card files; a card without it is not listed.
- **ROM module development:** `slot-1-rom:` / `slot-2-rom:` in a preset replace the module's ROM; `encoding: file` is gone.
- **`saveas:`:** the CLIs follow the app's rules.
- **Loading…:** a model, module or ROM switch shows it instead of freezing the window.
- **Control bar:** the ROM pickers are in the Machine menu; Machine ▸ Peripherals attaches the CE-150, CE-158 and CE-1600P.
- **`PEEK#` and `XPEEK#`:** read ME1 as the real machines do.
- **Keys:** a quick tap or double tap is never lost.

### Fixed
- **PC-1600:** `MODE` in a `.bas` file loaded as `MOD E`; the CE-158 terminal works in MODE 1; an OFF in PC-1500 machine code froze MODE 1.
- **PC-1500:** the CE-150's tape reader always saw BREAK.
- **macOS:** the floppy side letter was clipped.
- **Examples:** `flashtest_ce163f.pc1500a` and `dampflok.bas`.

## [0.7.0] - 2026-10-04

### New
- **RENUM for the PC-1500:** the debugger's ROM extension template is a keyword module adding `RENUM`.
- **The display as text:** Edit ▸ Copy Screen also copies text; presets check it with `- expect: <text>`; the CLIs write it with `--lcd-text`, the debug server answers `calcu1600/screen`.
- **VS Code:** Create Debug Project Here… in the Explorer's context menu.
- **Memory modules:** CE-151 (4 KB) and CE-161 (16 KB).

### Changed
- **App icon:** a simplified PC-1600, Dock-sized on macOS.
- **Debugger:** the history shows the registers before each instruction; `TRACE.bin` format v3.
- **Preset log:** the display as text (`lcd=[...]`); `screen=` is `input=`.
- **PC-1600 machine code:** a header's bank (1–3) is used; the advice is `CALL #bank,&addr`.
- **Debugger settings:** checked in presets and launch configurations; a bare number is decimal (`"address": "1234"` was hex); bad values are refused.
- **Serial port:** the PC-1600's file is `calcu1600-rs232c.serial` (SharpDataExchange 0.3.2).
- **LH5801/LH5803:** the undocumented "V register" opcodes behave as on the real machines.

### Fixed
- **PC-1600:** programs loaded into a CE-155 landed in the wrong place; machine code running past &BFFF from a module loads; DEGREE, RADIAN and GRAD and writes to the PC-1500 display memory show at once; RAD showed in GRAD mode; `XPEEK`/`XPOKE` on a CE-163F in Slot 2 in MODE 1; the clock rolls 02/29 over as the real one; key label colours and Shift+0.
- **VS Code:** a project's breakpoints and `command` were ignored; the extension installs on Node 18.

## [0.6.0] - 2026-09-30

### New
- **Debugger:** VS Code debugs machine code on the LH5801, Z-80 and LH5803: breakpoints of every kind, stepping in source or disassembly, registers and memory, Build & Load; on under Settings ▸ Debugger or `--dap <port>`; Debug current file, Create Debug Project…, a preset's `debug:` block, `bus-rom:` and `boot: debug` for ROM extensions.
- **Drag and drop:** a preset, a BASIC program or machine code dropped on the window (or the Dock icon) loads.
- **Keyboard:** PC-1600 accented characters, dead keys included.
- **Mount Directory:** a folder becomes drive `S3:` (or `Y:`) on the PC-1600, with subfolders as on a MEP USB drive; FILEX browses it.
- **Presets:** `host-drive:`, `floppy-file:`; `saveas:` writes next to the preset or a template; `pc1600_cli --preset` runs `saveas:` for cards.
- **Loading:** tokenized programs (`.bbin`).
- **Debug panel:** PC-1600 Pointers show the `TITLE` area, `MEM` and each slot's program module.
- **Examples:** grouped by topic, with DiskWorks v3 self-contained in `examples/dwx/`.

### Changed
- **Presets:** one naming rule; old presets need converting (User Guide, chapter 8): `slot-1:`, `slot-1-file:`, Sharp's product names, `program:` with `file:` and no `format:`, hex only with `&`, `0x` or `$`, `me: 0|1`, `saveas: live|template …`, `- modulespec-file:`; `program:` has no `slot:`.
- **Loaders:** on the PC-1600 they follow MODE and `TITLE`, as `LOAD` does; Load Machine Code refuses BASIC.
- **Debugger:** default port 32168.
- **CE-1600P ROM:** switching it keeps RAM and the disk.
- **PC-1600 power:** OFF switches off; ON, WAKE$ and an incoming call switch on.
- **Settings:** paths show as `~/…`.
- **Plotter paper:** Copy and Cut stay at 1200 DPI up to 136 mm.

### Fixed
- **Examples:** `lissajou-ce150.pc1600` plots; presets wait for the plot.
- **Presets:** a PC-1500 line replaced by one of the same length is no longer reported as rejected; an auto-run into S2 calls `#2`; `&FFFF` means no auto-run.
- **Loaders:** segmented PC-1600 programs; programs crossing a 16 KB bank.
- **PC-1600 serial port:** CTS checks, baud rate and RI follow the TC8576F data sheet.
- **Debug panel:** Dump Card YAML on an unbanked card.
- **CLIs:** find the bundled memory cards.
- **macOS:** a hang at start after the app had been killed.

## [0.5.0] - 2026-09-25

### New
- **CE-158:** RS-232C / Centronics on the PC-1500/1500A and the PC-1600 (MODE 1), with a printer pane and its own serial port `calcu1600-ce158.serial`.
- **CE-1600P:** the new or old ROM.
- **Presets:** `- saveas:` saves a card or floppy (`s1:`, `s2:`, `floppy:`); `pc1600_cli --save-dir`.
- **Templates:** `template: true` marks one; the app never writes to it.
- **Keyboard:** Scroll Lock / Insert for `RSV`, more Shift keys, a lone Shift tap latches `SHIFT`.
- **Plotter paper:** long plots scroll; Copy and Cut at 1200 DPI, physical size.
- **User Guide:** rewritten with screenshots and the full keyboard map.
- **Examples:** `dampflok.bas`.

### Changed
- **Presets:** the ROM is part of the model and plotter (`model: PC-1600:old`, `plotter: ce1600p:old`); `firmware:` is gone; on the PC-1500 `format: basic-text` no longer presses `CL` and types `NEW0`.
- **Paste:** Paste Text types the first line without ENTER; Load Machine Code types its `CALL`.
- **Requirements:** macOS 15.8 or later.

### Fixed
- **Timing and sound:** the PC-1600 matches a real unit much more closely (BASIC speed, BEEP, display, sub-CPU); the buzzer follows each machine's piezo.
- **PC-1600:** interrupts and power-off follow the ROM and the Z-80; a serial error reset clears the flags.
- **CPUs:** Z-80 chained index prefixes and R, LH5801 interrupt entry, LH5803 I/O at &8000-&BFFF.
- **Loading:** LIST after a fast load, same-length line re-typed, out-of-range binary blocks, comments after a block key, repeated `saveas:`.
- **PC-1500 clock:** `TIME=` followed by a read.
- **App:** crash on quit with TRACE; TRACE losing instructions; a missing old ROM quit the app; silent attach failures; needless rebuilds; a card rewritten every 500 ms; Reset typing queued keys.

## [0.4.0] - 2026-09-20
- **Keyboard:** a key stuck after Shift was released first; keys held as the window loses focus are let go; `_` on the PC-1600; Cmd/Ctrl shortcuts no longer type.
- **ROM modules:** `content: rom` cards; first one the CE-502B Statistics module for the PC-1500/1500A.
- **Presets:** `- module:` is gone, name a definition (`- modulespec: CE-155`); new `- screenshot:` and `- syncclock:`; PC-1600 presets with a plotter load much faster.
- **RAM:** powers up as zeros (the PC-1500's &7600-&7BFF as &FF); on the PC-1500 Reset keeps RAM, Reset All clears it.
- **Settings and Reset:** in the menus.
- **Copy and paste:** Edit ▸ Copy Screen as PNG; Edit ▸ Paste Text types the clipboard.
- **Reset:** boots at full speed to the prompt, then sets the clock.
- **Settings:** start folders for each open dialog.
- **Machine code:** File ▸ Load Machine Code….
- **PC-1600:** the old ROM, selectable.
- **Plotters:** attach and detach run a power cycle.
- **Control bar:** a module or ROM choice keeps the plotter; a model switch starts from a default machine.
- **Debug:** the PC-1500 lock register.
- **Examples:** CalCula, an RPN calculator.

## [0.3.0] - 2026-09-19
- **CE-1600F:** the PC-1600's floppy drive, with the CE-1600P: two-sided disks, a side button and a lamp.
- **Floppy disks:** formatted and blank templates; Save keeps a disk.
- **Presets:** a startup preset per model in Settings.
- **Loading:** a "Loading…" popup for long presets.
- **Settings:** in sections.
- **Control bar:** controls stay left-aligned on a model switch.
- **Windows ARM64:** native, with BASIC loading.

## [0.2.0] - 2026-09-18
- **Windows ARM64:** a native build.
- **Keyboard:** fast typing on the PC-1500/1500A loses no key.
- **Startup:** a missing or broken ROM is named in a dialog.
- **Loading:** segmented PC-1600 programs; Load Preset… doesn't ask; Load BASIC Program… loads like `LOAD`, without a reset.
- **Display:** hold the LCD for full speed.
- **Windows installer:** brings the Visual C++ runtime.

## [0.1.0] - 2026-09-15
- **First release:** the PC-1500, PC-1500A and PC-1600 as a desktop app for macOS, Linux and Windows: keyboard, display, clock, memory modules, the CE-150 and CE-1600P plotters, `.pc1500`/`.pc1500a`/`.pc1600` presets, Load BASIC Program… and the PC-1600's RS-232C port as a pseudo-terminal.
