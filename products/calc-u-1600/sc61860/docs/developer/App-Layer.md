# The SC61860 models in the app layer

`sc61860/app/` is what only the PC-1403H, PC-1403, PC-1401, PC-1402,
PC-1360, PC-1350, PC-1350J, PC-1421, PC-1261 and PC-1460 have above their core (namespace `c1403`). It knows
nothing of the PC-1500, PC-1500A and PC-1600, nor they of it (CTest
`CalcU1600FamilySeam`); the product's `app/Families` joins the two by
model, and `app/SharpAppPart` hosts them in one session
([App-Layer.md](../../../docs/developer/App-Layer.md) of the product, which
also has the settings, the shell's data, the chrome and the Web page's
requests).

| File | What it is |
|---|---|
| `Product1403` | The machines (`Machines1403` on a catalogue), typing (`Typing1403`: a profile and a host keyboard map `KeyboardMap1403` per model of `core/Machine/Models1403`, at its clock and on its keys: ( and ) on RM and M+ where there is no ( key, End is SML where there is one, Tab the model's MODE or BASIC; on the PC-1360 and PC-1350 Insert INS, Delete DEL, Home CLS), the ROM lookup by model, the display font and the display read as text, the trace recorder |
| `Faceplates1403` | A model's faceplate layout and the file name of its art |
| `Faceplate1403Layout` | The faceplate tables, one per layout group: the PC-1403H and the PC-1403, the PC-1401 and the PC-1402 (a group's art differs only in its print), the PC-1460, the PC-1360, the PC-1350, the PC-1350J, the PC-1261 (`Faceplates1403` names each model's art and group), written by `faceplate/keys.py`: the image, the LCD and the keys as the library's `shell::FaceplateLayout`, the dot grid, the indicators with their captions and font, the power switch or the PC-1261's slide switch (art only, an overlay for each position the art does not show), the palette |
| `LcdLayout1403` | The LCD as the library's `shell::DotMatrixLayout`, in the units of the LCD rectangle: the dots centred where the generator draws them, a box per core indicator (its caption stretched across its box, M inverted, the mode bars as bars), the glass clear so that the art's shows; the PC-1261's two lines of cells (`DotGrid::cellRows`), its RUN, PRO and RSV on the slide switch and not on the glass |
| `MediaKinds1403` | The PC-1360's, PC-1460's, PC-1350's and PC-1350J's RAM cards as the kind `ram-card` (docs/formats/media.md §5): held by the module slots `slot-1` and `slot-2` (the PC-1460, PC-1350 and PC-1350J: `slot-1`, the PC-1350's with a pin-out of its own for 8 and 16 KB), its templates the bundled empty cards of the product's `frontends/qt6/resources/cards/`, from which `addRamCards` also makes the catalogue's peripherals `RAM-2K` … `RAM-32K` (each host's own copy), a saved card plugged as the card of its size with its bytes; the codec of `.ramcard.yaml`. Registered beside the product's other kinds (`app/SharpMediaKinds`) |
| `Loader1403` | The library's `opening::ProgramLoader` over the core's loader (`core/Program/`: `ProgramFile` asks libsharpdx what a file is, `ProgramLoader` writes it into the RAM through the capability `c1403.program-memory`), and with it the library's file kinds of `open`, the session's program requests and commands, the GUIs' program flows and the preset section `program:`. A file opens by its name and content: a header decides under any name (a tape image, a CE-140F disk file); without one `.bin` is machine code, `.bas`, `.tap`, `.img` BASIC, other names neither; a `.tap` holds one program. An assembly source (`.asm`) is the library's file kind: the loader assembles it with libsharpdx's cuasm (`assemble`) and loads it as machine code, and a source whose `.machine` names other models only is refused. Machine code without a header asks its address (hex: `E030`, `&E030`, `$E030`, `0xE030`); the plan names where it goes or the core's refusal (outside the model's RAM); loaded code is not started, its reply gives the `CALL` of the header's start address as the starting command (`load-code … run`, a preset's `program:`); it advises how to keep BASIC off the code and start it (a source's `.usage` lines, else `program::codeAdvice`: in RUN mode `POKE` the BASIC start pointer, FF01 or 46E1, with the address after the code, then `NEW` in PRO mode; none for code in the PC-1403's RAM base + 00–2F, below the BASIC start, or reaching the variables, or while the pointers frame no BASIC area; `CALL` its start). The machine's program memory names its system RAM and its BASIC (the PC-1403's or the PC-1401's keywords and characters), which the loader tokenizes and de-tokenizes with. Also the program area as listing lines (`docs/developer/Harness.md`) |
| `PresetRules1403` | The presets' rules of every model, at its clock (`Models1403`): idle is key readiness held for 1/3 s of emulated time, `expect:` reads the display with the ROM set's font, `screenshot:` and the debugger's steps do not apply |
| `DriveLog1403` | The drive's lines (an error and its meaning, a refused `INIT`) into the session's log, a failure of the computer's files also into the app log |
| `AttachKeys1403` | The attach keys of a launch configuration and of a preset's `debug:` block for these models ([Debug-Target.md](Debug-Target.md)) |
| `DapLoad1403` | The DAP server's Build & Load and where each ROM image is seen ([Debug-Target.md](Debug-Target.md)); not in the Emscripten build |

## The buzzer

The control port's BZ1-BZ3 (5F b4-b6) drive Xout, the buzzer's line
(`core/Board/Sc61860Buzzer`): low, high, the CPU's own 2 kHz or 4 kHz
tone, or Xin passed through. The ROM writes 5F once per tone and the tone
runs on the board's clock until the next write; `BEEP n` is n tones of
4 kHz, each about 203 ms, with as long a pause between. The library's
`machine::PiezoSampler` turns the line into the machine's sound at the
session's rate (48 000 samples per second, `Machines1403::soundRate`),
through one high-pass at 1 kHz; while a tone sounds the machine is busy with "the
buzzer" (`busyWith`), so presets and `wait` wait for a BEEP. The Qt window
plays it through the library's `qt6::AudioOutput`, the Web page through
the library's audio worklet, both at the calculator's volume (`[sound]
volume`, which the session applies to what the sink gets); the harness
records it with `audio`, as made.

The 11-pin port's device select runs over the same line, as a level held
high, so a real PC-1403H ticks faintly when it leaves CAL or MEMORY ALL
CLEAR O.K.?, prints or uses a disk (PC-1403-Ref
`PC-140x/PC-140x-Machine-Overview.md`, § Buzzer). Here a held level is not
heard: these make no sound, and no host opens its audio device for them.
Heard are the tones (BEEP, a tape being written), Xin passed through (a
tape being read) and a level that machine code toggles within 3 ms
(`Sc61860Buzzer::kToneGapMs`). The port gets the whole line.

## The INSPECTOR

Both frontends show the library's INSPECTOR beside the paper (Qt6
`calcu::qt6::InspectorPanel`, the Web's `ShellInspector`); its views are a
machine's capability `inspector` (`library/debugger/Inspector.hpp`),
reached through the session's `inspector-menu` and `inspector-view` and
the harness's `inspect`. The PC-1403's views are the core's
(`core/Debug/Inspect/`), described in `Inspector.md`.
