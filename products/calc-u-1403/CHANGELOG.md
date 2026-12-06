# Changelog

## [0.2.0] - work in progress
- **PC-1401 and PC-1402:** two more models, each with its faceplate, its 16-character display and POWER switch; presets `.pc1401`, `.pc1402`. BASIC and machine-code programs load into them (listings by their own keywords); INSPECTOR shows their memory, pointers and GOSUB stack; the CE-126P prints and takes their tapes.
- **PC-1421 in the harness:** `calcu --product c1403` runs a PC-1421 (presets `.pc1421`; no faceplate in the apps yet): programs load (its financial keywords not yet), the display reads as text, the CE-126P prints and takes its tapes, traces and the debugger work.
- **VS Code debugger:** the calcu1403-debug extension debugs SC61860 machine code in the desktop app (Settings ▸ Debugger, port 32140) or the harness (`serve --dap`): Build & Load of a `.bin` with its sc61 listing, started by `CALL`, breakpoints in the source and in listings of a ROM bank, stepping, registers, memory, the display as text; presets take a `debug:` block; with `c1403.romSources` naming your clone of PC-1403-ROM, stepping into the ROM shows its annotated disassembly, elsewhere a disassembly made on the fly.
- **Faceplates:** the PC-1403H's and PC-1403's print in the original's colours (brown second-function labels, orange SHIFT and 32KB badge in its original shape), RUN and PRO joined to BASIC on the glass.
- **Displays:** the PC-1403H's, PC-1403's, PC-1401's and PC-1402's glass as measured on the originals: dot size and spacing, the status symbols' letters and places (DEG, GRAD and RAD each read as one word), the mode bars and the print under them.

## [0.1.0] - 2026-12-05
- **First version:** Calc-U-1403 emulates the Sharp PC-1403H and PC-1403, each with its own faceplate, as a desktop app (macOS, Windows, Linux) and a Web app (full app, demo and an installable mobile app that works offline); Help is not there yet.
- **Machine:** the faceplate and the host keyboard (Shift tapped alone presses SHIFT), the display with every status symbol and the liquid crystal's slow response, the POWER switch, Reset (programs and data stay) and Cold boot, and `BEEP` with its volume in Settings ▸ Sound.
- **Programs:** File ▸ Load BASIC Program… and Load Machine Code…, a dropped file and a preset's `program:` load a BASIC listing (a `.bas` file or text in the preset), a tape image (`.tap`), program lines (`.img`) or machine code (`.bin`) straight into memory.
- **CE-126P printer:** `LPRINT` and `LLIST` print on the paper panel at the printer's pace, in its character set; its cassette (WAV recordings, the cassette file kind of Calc-U-1600) takes `CSAVE`, `CLOAD`, `MERGE`, `PRINT#` and `INPUT#`, with a tape counter and Name & Save.
- **CE-140F floppy drive:** drives X: and Y:, each with a disk to pick, turn, eject and Name & Save; the disks are Calc-U-1600's CE-1600F disks.
- **Host drive:** File ▸ Host Drive… (desktop app) makes a folder on the computer a CE-140F disk, X:, or Y: beside the CE-140F's disk; `INIT` is refused.
- **INSPECTOR:** beside the paper where the window has room, the machine's state as text: pointers, memory inventory, SC61860 view, BASIC area and hex dumps.
- **Presets and harness:** presets (`.pc1403h`, `.pc1403`) set the model, printer, drive, disks, cassette, host drive and POWER switch, and type the computer's date and time (`{{ year }}`, `{{ minute:02 }}`, …); the harness `calcu --product c1403` has `open`, `inspect`, `audio`, `tape record`, `host-drive`, `c1403 list-basic` and `save-basic`, and the debugger on the SC61860 (breakpoints by ROM bank, watches, `peek`, `poke`, profile, coverage, trace).
- **Examples:** File ▸ Examples ▸ Printer: this year's calendar and the CE-126P's character set, on the PC-1403H and on the PC-1401.
