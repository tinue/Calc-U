# TODO

The living backlog: known bugs, unbuilt features, and pre-release
obligations.

## Help and release

- **No help yet** (`products/calc-u-1403/help/`, `helpUrl`, Calc-U-Site `/1403/`), pictures with it, the PC-1401/1402 included.
- **`CALCU_PRODUCT_1403` is OFF by default**; turning it on needs `=OFF` in `library.yml`, the other two workflows, the 59's XCFramework and `calcu59.py`.

## Loader and Load Program…

- **`.entry`**: the loader ignores it: for a source without `.usage` it guesses `CALL` of the first byte, also where `.entry` names another address. Pass the assembler's entry address to the advice (`Loader1403.cpp`).
- **A PC-1403 WAV as a program file** (Load Program…, `program:`) needs a libsharpdx PC-1403 WAV codec; `ProgramFile` classes a WAV as Other.
- **`c1403 save-basic` of a merged program** writes the blocks' lines as one listing; line numbers may repeat.
- **CLOAD vs the loader** (reported, not decided): CLOAD of an ID 70 file onto a protected program clears only FF14 b5 and leaves FF09–FF10, the loader zeroes them; CLOAD sets FF13 b2, the loader does not.
- **Headerless code without `address:`** was refused at run time, not read time (not re-checked).
- **`tests/program_loader_tests.cpp`, `modeKey`**: the comment says "from RUN after the boot", but the machine is in CAL there.
- **A file alone** is classified with the PC-1403's BASIC.

## Presets

- **`eject: floppy-y`** is refused ("takes floppy or cassette."): the check (`library/media/PresetMedia.cpp`) knows the model's media places only, Y: is the CE-140F's. Accept the peripherals' places too.
- **`sync-clock:`** is accepted and does nothing, as the machine has no clock, and the log says it was set: refuse it as Calc-U-59 does (`PresetRules1403.cpp`, `applies`), best before a 1.0.

## Web and menus

- **No paper in a window of its own** in the full Web app: `frontends/web/build.js` lacks the prop `paperWindow: true`.
- **No Run Log ▸ menu**: the INSPECTOR shows the log, but only the harness sets its level, so never how a preset is carried out.
- **`app/manifest.json`**'s description leaves out the PC-1401 and PC-1402.

## PC-1421

- **No faceplate in the apps**: `build_svg.py`'s 1421 top row is wrong; the other symbols' bits need the display photo.
- **No financial keywords**: they need a PC-1421 dialect in sde.
- **Clock 256 000 cycles/s** is from Wikipedia only; check against a real 1421's BEEP.

## PC-1360

- **ROM version 2**: `fetch_roms.sh` fetches its banks (`PC1360V2-BANKn.bin`) and the debugger places them, but no model runs it: a ROM version choice (preset, Machine menu) is missing.
- **No program files**: the loaders cannot store its two-byte keywords; libsharpdx has no PC-1360 device, and `sde` decodes none of its own tapes nor makes a machine-code tape of a `.machine pc1360` source (cuasm knows the machine).
- **Debugger**: the step-through regions (`Sc61860Debugging::passThrough`) are the PC-1403's ROM addresses, none of the PC-1360's.
- **The serial port** (PORT U b1-b3) is not wired.
- **The slots' pickers list the fresh cards by name** (16, 2, 32, 4, 8 KB): the library sorts names as text. A natural order (digits by value) would also reorder Calc-U-1600's module picker (CE-161 before CE-1600M): to be decided.
- **Faceplate not in the GUIs**: `build_svg_1360.py` draws it; not yet in `build.sh`, `keys.py` or the GUIs; with it, the module slots' pickers on the bar (`mobileBarMedia`) and their places in `ShellProduct1403`.

## INSPECTOR

- **Step 3**: variables (A–Z/A$–Z$, the array chain, M, the last answer); the FOR/GOSUB stacks as line numbers (and the line of FF65); a named internal-RAM view.

## Debugger

- **Internal RAM has no memory reference in VS Code** (no Hex Editor); only typed (`#[a]`).

## State and clock

- **No machine-state capability**: no state save; the POWER switch position is not kept.
- **Two counters in lockstep**: `Sc61860Machine::ticks_` and `Sc61860Board::clock_`; choose one now that the 11-pin port exists. A state save must restore both.

## Compare with a real PC-1403H

- **The wake after POWER ON** (BRK assumed).
- **Pasted text at MEMORY ALL CLEAR** waits while BUSY.
- **Keys right after ENTER** there: a 60 ms press is dropped up to ~190 ms after ENTER's release, while `idle-state` says "takes keys" from ~175 ms (`isKeyReady` counts a key-scan call as ready).
- **A fast double click on POWER** sends the old position twice.

## Display (glass)

- **A preset reading the display** shortens the next frame's duty window.
- **One raw frame** after state-restore.
- **The WAIT0 level** depends a little on the frame rate.
- **One exponent** cannot be both linear above 10 % and cleared within 0.5 s (the user's call).
- **In dark mode the pill** (`kBrownFace`) is nearly the bar's colour (`kBezelDark`), Qt and Web.

## Code cleanup

- **Faceplates**: the model → layout group mapping is repeated (`build.sh`, `keys.py`, `kFaceplates`, `layoutFor`, the tests); `build_svg.py --segments` still says "segments"; `build_svg_1600.py:60` names a non-existent `kP16BackgroundRgb`.
- **Per-step costs**: `Sc61860Buzzer` divides while a tone sounds; per-step `xin(0)`/tap work in `Sc61860Board::elapse`; `Board1403` steps every device on each ACK poll.
- **Tests**: `CalcU1403TraceReader` overlaps `CalcU1403RomDevRun`; one app-session fixture could serve `dap_tests` (`Fixture`) and `app_layer_tests` (`Rig`).
- **Watches** (unverified): log watches stop the advance per hit; `Sc61860::Reported` may count read marks twice in ADN/SBN/ANMA….
