# Changelog

## [0.4.0] - work in progress
- **Machine code with a start address:** a CE-140F disk file (`SAVE M`, `sde convert`'s `.ce140f.bin`), under any name, and an assembly source with `.entry` load on every model, the PC-1401 too, and show the right `CALL`; `load-code … run`, a preset's `program:` (in RUN mode: press the mode key in `keys:` first) and the VS Code debugger start them there.
- **Harness:** `program-kind` calls machine code with a header `code-sc61860` (was `tape-code`) and gives its `start:`.
- **Host drive on Windows:** a file with a name the system's code page lacks (`メモ.txt`) in the folder no longer ends the app.
- **VS Code debugger on Windows:** a project or ROM sources in a folder with other than ASCII characters (`C:\Users\Jürgen`) are found.
- **CE-140F and host drive:** `COPY` takes wildcards (`COPY "X:*.*" TO "Y:*.*"`); `KILL`, `NAME` and `SET` of an open file and `OPEN … FOR APPEND` of a missing one are ERROR 8, as on the CE-140F.
- **CE-140F and host drive:** `LOC` of a file opened `FOR INPUT` counts from 1, as on the CE-140F.
- **PC-1360:** the pickers show a description of each bundled RAM card as its tooltip; a `.ramcard.yaml` file without `content` is an empty card.
- **Text files on a host drive or CE-140F disk:** `LOAD` takes them as they are; one with LF line ends (macOS, Linux) no longer loads: put it there with `sde convert <file> -d pc1403 host:<folder>:`.

## [0.3.0] - 2026-12-18
- **PC-1360:** a model with its faceplate, POWER switch and presets (`.pc1360`), RAM cards of 2 to 32 KB in its two slots (`slot-1`, `slot-2`; smallest first in the pickers; without a card it does not start, its startup preset puts in 32 KB; Name & Save keeps a card as a `.ramcard.yaml` file), INS, DEL, CLS and MODE on the host keyboard, Load Program… onto its card, the CE-126P, the CE-140F and the host drive; `fetch_roms.sh` fetches its ROMs.
- **CE-140F and host drive:** a file written with `PRINT#` ends with 1A, as on the CE-140F; `INPUT#` splits a file into items as the CE-140F does (numbers, trailing spaces, quotes, lines over 80 characters, the empty file).
- **Startup presets:** the PC-1403H and PC-1403 start ready, MEMORY ALL CLEAR O.K.? answered; with settings from an earlier version, pick them in Settings ▸ Startup presets.
- **Buzzer:** no more clicks at the start and while the printer or a disk is used; BEEP, tapes and machine-code tones sound as before.
- **Speed:** the desktop app no longer stops for up to half a second when sound starts.

## [0.2.0] - 2026-12-14
- **PC-1401 and PC-1402:** two more models with their faceplates and presets (`.pc1401`, `.pc1402`), program loading, INSPECTOR and the CE-126P with its cassette.
- **PC-1421:** in the harness only (`.pc1421`), without its financial keywords in loaded programs.
- **Load Program…:** replaces Load BASIC Program… and Load Machine Code…: the file's content decides how it loads, as for a drop; what was loaded and how to start it is in the INSPECTOR instead of a dialog.
- **Assembly sources:** Load Program…, a drop, a preset's `program:` and the harness assemble a `.asm` file with the built-in Calc-U-Asm, the machines' ROM names (`PC1403.inc`, …) included; a source for another model (`.machine`) is refused.
- **Presets:** `program:` sets an assembly source's constants (`defines:`) and machine (`machine:`).
- **Starting machine code:** loaded code is not started: the INSPECTOR shows how to, or where its first byte is.
- **Programs folder:** `[folders] programs` replaces `basic-programs` and `machine-code`; the first start takes the folder over.
- **VS Code debugger:** Calc-U-SDK 1.0.0 (https://github.com/tinue/Calc-U-SDK) debugs SC61860 machine code in the desktop app (Settings ▸ Debugger) or the harness (`serve --dap`): breakpoints, stepping through the commented ROM, registers, memory, edit and continue; presets take a `debug:` block.
- **Debug Console:** `asm 0xE030 <instruction>` assembles into memory while stopped, `asm undo` takes it back; the harness has the same `asm`.
- **Displays and faceplates:** the glass as measured on the originals (dots, status symbols, mode bars), the print in the original's colours.
- **Harness:** `Calc-U-1403 --serve` runs it from the installed app, without a window; `about` names the versions and ROM files; `disassemble` and `history` write Calc-U-Asm's syntax; `list-basic` replaces `c1403 list-basic`; `idle-state` in JSON names what is `busy`.
- **INSPECTOR:** also shows the log: why a preset stopped, a refused `INIT`.
- **Web:** files and settings are no longer lost when Calc-U-1600 is open in the same browser; those kept by 0.1.0 are taken over.
- **Focus:** a window that loses the focus no longer cuts off what is being typed or pasted.
- **Linux:** the app names a missing system library and the package to install instead of not starting; the file dialogs also list suffixes in capitals (`FB.BIN`). <!-- appstore: skip -->

## [0.1.0] - 2026-12-05
- **First version:** Calc-U-1403 emulates the Sharp PC-1403H and PC-1403, each with its own faceplate, as a desktop app (macOS, Windows, Linux) and a Web app (full app, demo and an installable mobile app that works offline); Help is not there yet.
- **Machine:** the faceplate and the host keyboard (Shift tapped alone presses SHIFT), the display with every status symbol and the liquid crystal's slow response, the POWER switch, Reset (programs and data stay) and Cold boot, and `BEEP` with its volume in Settings ▸ Sound.
- **Programs:** File ▸ Load BASIC Program… and Load Machine Code…, a dropped file and a preset's `program:` load a BASIC listing (a `.bas` file or text in the preset), a tape image (`.tap`), program lines (`.img`) or machine code (`.bin`) straight into memory.
- **CE-126P printer:** `LPRINT` and `LLIST` print on the paper panel at the printer's pace, in its character set; its cassette (WAV recordings, the cassette file kind of Calc-U-1600) takes `CSAVE`, `CLOAD`, `MERGE`, `PRINT#` and `INPUT#`, with a tape counter and Name & Save.
- **CE-140F floppy drive:** drives X: and Y:, each with a disk to pick, turn, eject and Name & Save; the disks are Calc-U-1600's CE-1600F disks.
- **Host drive:** File ▸ Host Drive… (desktop app) makes a folder on the computer a CE-140F disk, X:, or Y: beside the CE-140F's disk; `INIT` is refused.
- **INSPECTOR:** beside the paper where the window has room, the machine's state as text: pointers, memory inventory, SC61860 view, BASIC area and hex dumps.
- **Presets and harness:** presets (`.pc1403h`, `.pc1403`) set the model, printer, drive, disks, cassette, host drive and POWER switch, and type the computer's date and time (`{{ year }}`, `{{ minute:02 }}`, …); the harness `calcu --product c1403` has `open`, `inspect`, `audio`, `tape record`, `host-drive`, `c1403 list-basic` and `save-basic`, and the debugger on the SC61860 (breakpoints by ROM bank, watches, `peek`, `poke`, profile, coverage, trace).
- **Examples:** File ▸ Examples ▸ Printer: this year's calendar and the CE-126P's character set.
