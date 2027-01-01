# Changelog

## [1.3.0] - work in progress
- **Devices of your own (desktop, harness):** 40-pin modules and 60-pin peripherals written in C++, loaded from `Devices` in the Calc-U folder or by a path: `slot-1: { file: my-card.device }`, `bus-device:`, `attach slot-1 file:<path>`, `--devices <folder>`. They run with all your rights, and Calc-U does not ask. `host-drive:` beside `slot-1:` gives its folder to a device that takes one.
- **PC-1500 models:** presets, pasting and the harness type into a machine whose key wait a module has taken over; they waited forever.
- **Host drive for the PC-1500 models (desktop, harness):** **File ▸ Host Drive…** plugs a module with 16 KB RAM into the empty slot, or gives the folder to the device in it; a device plugged in later gets the folder too; `CSAVE`, `CLOAD` and their `M` forms use the folder (`CSAVE "HANOI"` writes `HANOI.BAS`, `CSAVE M` a `.BIN`), `HDIR` lists it. The files have the CE-158's header, as the Pocket Pi 1500's from its firmware 0.22 on; `CLOAD` does not read those of 1.3.0-pre from 2026-12-29: save them again.
- **Settings ▸ Folders ▸ Host drive:** the PC-1600, the PC-1500 models and the PC-1403 with the other SC61860 models each have a start folder of their own; `[folders] host-drive-1600`, `-1500` and `-1403` replace `host-drive`, whose folder the first start takes over for the PC-1600 and the PC-1403.
- **Examples:** DiskWorks 27.5, with two panels, a viewer and the directories of S3:; its configuration file is now `DWX.CFG` on S2:, with macros to view, edit, print and save files. The CE-150 demo draws its boxes whole, with the text below them.

## [1.2.3] - 2026-12-28
- **Mouse:** a right-click on a key types SHIFT and the key; the wheel over the display presses ↑ and ↓ (desktop and Web app).
- **CE-158 panel (desktop):** names the serial port file as soon as the CE-158 is plugged in; it said that there was no host port.
- **CE-158 serial port:** `CLOAD` receives a program from `sde put -d pc1500emul`; it waited forever once sde had sent everything.
- **sde 1.7.0:** PC-1600 programs with calculated line numbers (`GOTO 20+10*P`) no longer stop with `ERROR 1`; a line number after `ELSE` is stored as the ROM does it.

## [1.2.2] - 2026-12-26
- **PC-1500D and PC-1501 (the Japanese PC-1500 and PC-1500A):** new models with their faceplates and the key カナ, which types katakana with a CE-157. A second startup preset, *CE-150 + CE-157*, is under Settings ▸ Models.
- **CE-157 for the PC-1500, PC-1500A, PC-1500D and PC-1501:** Sharp's kana module, 4 KB RAM and katakana on the display and the CE-150 (`PRINT CHR$ 177`). Its ROM was dumped by PockEmul.
- **Display, PC-1500 models:** the indicators have the shapes and places of the real display: カナ (was JPN), SMALL, PRO, I, II and III, a fainter battery dot; the dots have the real size and the free margins around them.
- **Display, PC-1600:** the indicators have the shapes and places of the real display, I, II and III each its own; square dots, the real free margins around them and a lighter, greener glass.
- **Display, PC-1261, PC-1350 to PC-1475:** the glass is grey-green as in daylight, no longer yellow; measured on the PC-1261, PC-1401 and PC-1403H.

## [1.2.1] - 2026-12-26
- **Assembly sources, SC61860 models:** `SC61860.inc` is built in (cuasm 1.5.0), one include for every one of them; the start program of Calc-U-SDK 1.4.0 uses it. **Breaking for sources:** some ROM names in the includes of the PC-1401, PC-1421, PC-1261, PC-1360 and PC-1475 changed (`INP_KEY` is `WAIT_KEY_DISP`; the others are in [its changelog](https://github.com/tinue/Calc-U-Asm/blob/main/CHANGELOG.md)).

## [1.2.0] - 2026-12-25
- **PC-1360:** ROM version 2 beside version 5: Machine ▸ ROM Version, Settings ▸ Models, `model: PC-1360:2` in a preset, `variant 2` in the harness.
- **PC-1350 and PC-1350J (the Japanese model, with katakana):** new models with their faceplates, ROM version 1 or 0 (`model: PC-1350:0`), an 8 or 16 KB RAM card, CE-126P, cassette, INSPECTOR, BASIC listings, machine code and the debugger.
- **PC-1460:** new model with its faceplate, a RAM card of 2 to 32 KB, CE-126P, cassette, CE-140F, host drive, INSPECTOR, BASIC listings, machine code and the debugger.
- **PC-1475:** new model with its faceplate, two RAM card slots, a 64 KB card that is the RAM disk `F:` of 58,624 bytes, CE-126P, cassette, CE-140F, host drive, BASIC listings, machine code and the debugger.
- **PC-1421:** new model with its faceplate, the financial keys and signs, CE-126P, cassette, INSPECTOR, BASIC listings with the financial keywords, machine code and the debugger.
- **PC-1261:** new model with its faceplate, a display of two lines, the slide switch for OFF, RUN, PRO and RSV (`switch: slide pro` in a preset), CE-126P, cassette, INSPECTOR, BASIC listings, machine code and the debugger.
- **Keyboard, PC-1360:** Delete is CLS and Shift+Delete CA, as the clear key on every other model; Page Up is DEL and Page Down INS.
- **Debugger, PC-1360:** Step Into on a call between ROM banks stops in the routine it calls, Step Out right after the call, as on the PC-1403; Step Into (Verbose) stops in the bank switching.
- **Examples:** a year's calendar on the CE-126P for each of the new models.
- **Smaller:** the downloads are about 12 MB smaller, and the web version loads a model's faceplate about eight times faster.

## [1.1.0] - 2026-12-23
- **Look:** the window takes the colours of calc-u.org and Sharp-Data-Exchange: the aluminium ground, brown panel headers, the faceplate's orange for the accent (was blue), amber warnings; light and dark.
- **PC-1403H, PC-1403, PC-1401, PC-1402 and PC-1360:** Calc-U-1403 is part of this app, with its models, CE-126P printer, CE-140F floppy drive, host drive `X:`, RAM cards, INSPECTOR, presets and debugger; the PC-1421 and the PC-1261 run in the harness (BASIC typed, from tape or disk; no listings yet for the latter two).
- **Coming from Calc-U-1403:** settings and saved media are not taken over: copy the saved disks, cassettes and RAM cards from its save folder into `Floppies`, `Cassettes` and `RAM cards` in the Calc-U folder; the debugger's port is 32168 (was 32140).
- **Harness and VS Code:** the product word `c1403` still works and starts the PC-1403H; `c1600 save-basic` writes the program of these models.
- **Model picker and Machine ▸ Model:** one entry per group of models with the same ROM: a click in the picker or in More ▸ Model starts the group's default model, `›` or resting the pointer shows them all; a model without its ROM files is shown disabled.
- **Settings:** a window with the pages General, Models, Folders and Developer that stays open while you use the calculator; ↺ marks a setting you changed and resets it; **Copy path** copies the path of an open serial port.
- **Web, dark mode:** the titles of the menu bar are readable.
- **Settings ▸ Models:** one row per group of models with the same ROM: its default model, the ROM it starts with (PC-1500: A01, A03, A04; PC-1600: New, Old) and its startup preset; a preset whose file is gone is marked.
- **Calc-U folder (desktop):** everything the app writes goes into one folder, `~/Calc-U-1600` unless you change it in Settings ▸ Folders, with a folder in it for each kind of file.
- **Saved files, from 1.0.0 (desktop):** nothing is moved: in the Calc-U folder, put your `.module.yaml` files into `Memory modules`, `.floppy.yaml` into `Floppies`; cassettes stay in `Cassettes`. The separate folders for cassettes, traces and serial ports no longer apply: move cassettes from there into `Cassettes`; the serial port files are directly in the Calc-U folder.
- **Harness:** `--save-folder` has the same folders in it for media.
- **Startup presets, from 1.0.0:** the PC-1500 and PC-1500A share one now: the first start keeps that of your startup model, else the PC-1500A's, and the app log names a file of your own it dropped. Give a preset `family: PC-1500` in place of `model:` to start both models with it.
- **Examples:** File ▸ Examples has the examples for the running model and those with the same ROM; the `examples/` folder and the web page's `?preset=` paths start with the models' folder (`?preset=pc1600/plotter/globus.pc1600`). New: a year's calendar for the PC-1360. Most name only `family:`: opened by hand or in the harness, select a model of it first.
- **Presets:** `family:` in place of `model:` makes one preset for all models with the same ROM; loaded by hand it keeps the running model and ROM.
- **Harness:** `preset-list` in JSON gives `models`, a list, in place of `model`.
- **ROM files:** a missing or bad file takes away only the models that need it.
- **PC-14xx and PC-1360, machine code with a start address:** a CE-140F disk file (`SAVE M`, `sde convert`'s `.ce140f.bin`), under any name, and an assembly source with `.entry` load on every model and show the right `CALL`; `load-code … run`, a preset's `program:` (in RUN mode: press the mode key in `keys:` first) and the VS Code debugger start them there.
- **PC-14xx and PC-1360, harness:** `program-kind` calls machine code with a header `code-sc61860` (was `tape-code`) and gives its `start:`.
- **CE-140F and its host drive:** `COPY` takes wildcards (`COPY "X:*.*" TO "Y:*.*"`); `KILL`, `NAME` and `SET` of an open file and `OPEN … FOR APPEND` of a missing one are ERROR 8; `LOC` of a file opened `FOR INPUT` counts from 1.
- **CE-140F and its host drive, text files:** `LOAD` takes them as they are; one with LF line ends (macOS, Linux) no longer loads: put it there with `sde convert <file> -d pc1403 host:<folder>:`.
- **PC-1360:** the pickers show a description of each bundled RAM card as its tooltip; a `.ramcard.yaml` file without `content` is an empty card.
- **Host drive on Windows:** a file with a name the system's code page lacks (`メモ.txt`) in the folder no longer ends the app.
- **VS Code debugger on Windows:** a project or ROM sources in a folder with other than ASCII characters (`C:\Users\Jürgen`) are found.
- **Debugger:** a launch configuration's `model` names the model to debug on when it has no preset.
- **Linux:** choosing another model in More ▸ Model or Machine ▸ Model no longer ends the app.
- **Disk drive:** its label on the bar is `X:`, the drive's name in BASIC.
- **Speed:** the desktop app no longer stops for up to half a second when sound starts.
- **Module and disk pickers:** the bundled modules are listed in a set order (the PC-1500's by size, then the PC-1600's, the 256K custom last), the floppies Blank, then Formatted.

## [1.0.0] - 2026-12-14
- **Load Program…:** replaces Load BASIC Program… and Load Machine Code…: the file's content decides how it loads, as for a drop; what was loaded and how to start it is in the INSPECTOR instead of a dialog.
- **Assembly sources:** Load Program…, a drop, a preset's `program:` and the harness assemble a `.asm` file with the built-in Calc-U-Asm, the machines' ROM names (`PC1500.inc`, `PC1600.inc`, …) included; a source for another model (`.machine`) is refused.
- **Presets:** `program:` sets an assembly source's constants (`defines:`), machine and module (`machine:`, `mem:`).
- **Starting machine code:** code whose file names its start address is started, and the machine is yours at once, also when the code runs on; any other is only loaded, and the INSPECTOR says where its first byte is.
- **Programs folder:** `[folders] programs` replaces `basic-programs` and `machine-code`; the first start takes the folder over.
- **VS Code debugger:** now in Calc-U-SDK 1.0.0 (https://github.com/tinue/Calc-U-SDK), its extension Calc-U Debugger: uninstall calcu1600-debug, the settings stay.
- **Debugging:** edit and continue, the memory module the source names plugged in, code without `.entry` loaded only, and the commented ROM sources (your own with `c1600.romSources`) or a disassembly when stepping into the ROM.
- **Debug Console:** `asm 0xC100 <instruction>` assembles into memory while stopped, `asm undo` takes it back; the harness has the same `asm`.
- **Listings:** the debugger reads only Calc-U-Asm's debug info (`.dbg.json`) and writes disassembly in its syntax: convert sdas and zasm sources with `cuasm convert`, and remove `source` from a preset's `debug:` block.
- **Banks 3a and 3b:** the PC-1600's two ROM halves at bank 3 have their own names in the debugger, harness and traces: change `bank: 3` to one of them. Traces (format version 4), profiles, coverage and watch logs name the bank.
- **Register names:** as the CPU manuals write them (AF, PC, IFF1; A, X, PU); lookups ignore case.
- **Python tests:** the pytest driver is Calc-U-SDK's package `calcu-testkit`: import `Machine` from `calcu_testkit.pc1600`.
- **Harness:** `Calc-U-1600 --serve` runs it from the installed app, without a window; `about` names the versions and ROM files; `list-basic` replaces `c1600 list-basic`; `idle-state` in JSON names what is `busy`.
- **Run Log:** its lines, such as how a preset is carried out, show in the INSPECTOR.
- **Focus:** a window that loses the focus no longer cuts off what is being typed or pasted.
- **Linux:** the app names a missing system library and the package to install instead of not starting; the file dialogs also list suffixes in capitals (`FB.BIN`). <!-- appstore: skip -->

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
