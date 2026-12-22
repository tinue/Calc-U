# Calc-U-1403 app layer

`app/` is everything above the core that is not drawing (namespace
`c1403`). Every host builds on the library's parts (`parts::LibraryParts`)
with the product's data, `librarySetup` in `app/Product1403`: the harness
(`app/HarnessProduct`, emulated time) and a GUI (`app/AppPart1403`).

| File | What it is |
|---|---|
| `Product1403` | The machines (`Machines1403` on a catalogue: the GUIs' five models, or the harness's with the PC-1421), typing (a profile and a host keyboard map `KeyboardMap1403` per model of `core/Machine/Models1403`, at its clock and on its keys: ( and ) on RM and M+ where there is no ( key, End is SML where there is one, Tab the model's MODE or BASIC; on the PC-1360 Insert INS, Delete DEL, Home CLS), the settings declaration (the family's keys, Load Preset…'s folder, the programs folder `programs`, the window's place), the ROM lookup by model, the display font, the trace recorder, the debugger, the preset suffixes (one per model of the catalogue: `.pc1403h` …), `ProductData1403` (the program loader and the media codecs among it), the built-in default machine (the model alone; the PC-1360's 32 KB card comes from its startup preset) and `librarySetup` (the program loader, 1 MiB for a drop, Open With and the start argument) |
| `HarnessProduct` | The product in the harness `calcu --product c1403`: every model and the PC-1421 (`harnessCatalogue()`, `.pc1421`), the library's parts on the run's settings, typing in emulated time, the ROM set of `roms/` (or of `CALCU1403_ROMS_DIR`), the `c1403` commands (`docs/developer/Harness.md`) |
| `AppPart1403` | A GUI's app layer: the library's parts on `librarySetup`, paced hosting, the models the GUI draws (`hostDraws`: those with a faceplate, every model), the bundle of `examples/`, the Web's upload folder and file cache; `make1403Session` builds the app session over `shell::makeHostSession` |
| `ShellProduct1403` | The family shell's data: the CE-140F's disks X: and Y: and the CE-126P's cassette on the bar (`mediaPlaceLabels`), File ▸ Host Drive… and Unmount (there where the host hands over a folder), the program loader's suffixes (`.bas` `.tap` `.img` `.bin` `.asm`: File ▸ Load Program…, its filter and the Web's accepted files), no help address (Help is shown disabled with the library's `kNoHelpYet`), the About texts, the presets' filter and uploads (with the program files a preset names), the settings dialog (`familySections`), the faceplate of a model (`faceplateLayout`), its hit map, the Web's faceplate map |
| `Chrome1403` | The GUIs' look and layout values: light in the case's colours, dark in the bezel's, the LCD's from the generator's lit-LCD palette; the view rule's panels' row below the faceplate (200) and `faceplateUsableWidth` (634, the letter-key pitch at which Calc-U-1600's faceplate is still used) |
| `Faceplate1403Layout` | The faceplate tables, one per layout group: the PC-1403H and the PC-1403, the PC-1401 and the PC-1402 (a group's art differs only in its print; `ShellProduct1403` names each model's art and group), written by `faceplate/keys.py`: the image, the LCD and the keys as the library's `shell::FaceplateLayout`, the dot grid, the indicators with their captions and font, the power switch (art only), the palette |
| `LcdLayout1403` | The LCD as the library's `shell::DotMatrixLayout`, in the units of the LCD rectangle: the dots centred where the generator draws them, a box per core indicator (its caption stretched across its box, M inverted, the mode bars as bars), the glass clear so that the art's shows |
| `MediaKinds1403` | The PC-1360's RAM cards as the kind `ram-card` (docs/formats/media.md §5): held by the module slots `slot-1` and `slot-2`, its templates the bundled empty cards of `frontends/qt6/resources/cards/`, from which `addRamCards` also makes the catalogue's peripherals `RAM-2K` … `RAM-32K` (each host's own copy, `Machines1403`), a saved card plugged as the card of its size with its bytes; the codec of `.ramcard.yaml`. Registered by `librarySetup` beside the library's floppy disk and cassette |
| `Loader1403` | The library's `opening::ProgramLoader` over the core's loader (`core/Program/`: `ProgramFile` asks libsharpdx what a file is, `ProgramLoader` writes it into the RAM through the capability `c1403.program-memory`), and with it the library's file kinds of `open`, the session's program requests and commands, the GUIs' program flows and the preset section `program:`. A file opens by its name and content: a header decides under any name (a tape image, a CE-140F disk file); without one `.bin` is machine code, `.bas`, `.tap`, `.img` BASIC, other names neither; a `.tap` holds one program. An assembly source (`.asm`) is the library's file kind: the loader assembles it with libsharpdx's cuasm (`assemble`) and loads it as machine code, and a source whose `.machine` names other models only is refused. Machine code without a header asks its address (hex: `E030`, `&E030`, `$E030`, `0xE030`); the plan names where it goes or the core's refusal (outside the model's RAM); loaded code is not started, its reply gives the `CALL` of the header's start address as the starting command (`load-code … run`, a preset's `program:`); it advises how to keep BASIC off the code and start it (a source's `.usage` lines, else `program::codeAdvice`: in RUN mode `POKE` the BASIC start pointer, FF01 or 46E1, with the address after the code, then `NEW` in PRO mode; none for code in the PC-1403's RAM base + 00–2F, below the BASIC start, or reaching the variables, or while the pointers frame no BASIC area; `CALL` its start). The machine's program memory names its system RAM and its BASIC (the PC-1403's or the PC-1401's keywords and characters), which the loader tokenizes and de-tokenizes with. Also the program area as listing lines (`docs/developer/Harness.md`) |
| `PresetRules1403` | The presets' rules of every model, at its clock (`Models1403`): idle is key readiness held for 1/3 s of emulated time, `expect:` reads the display with the ROM set's font, `screenshot:` and the debugger's steps do not apply |
| `DriveLog1403` | The drive's lines (an error and its meaning, a refused `INIT`) into the session's log, a failure of the computer's files also into the app log |
| `WebPart1403` | The Web page's requests |

## The buzzer

The control port's BZ1-BZ3 (5F b4-b6) drive Xout, the buzzer's line
(`core/Board/Sc61860Buzzer`): low, high, the CPU's own 2 kHz or 4 kHz
tone, or Xin passed through. The ROM writes 5F once per tone and the tone
runs on the board's clock until the next write; `BEEP n` is n tones of
4 kHz, each about 203 ms, with as long a pause between. The library's
`machine::PiezoSampler` turns the line into the machine's sound at the
session's rate (48 000 samples per second, `Product1403::soundRate`),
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

## The Web page's requests

| Request | Reply |
|---|---|
| `c1403.shell-product` | `{product, chrome}`: the library's forms of `shellProduct()` and `chrome1403()` |
| `c1403.faceplate-map {model}` | the library's `shell::faceplateValue` of the model's faceplate, its POWER switch (`switches`) and LCD; refused for a name that is no model of the product |
| `c1403.display-text` | only with `CALCU_WEB_TEST_AIDS` (the Web tests; not in a release Web build, `frontends/web/build.sh --release`): `{on, rows, indicators}`, the display read with the ROM set's font (the harness's `display-text`) and the indicators that are on; refused without a machine |

The Web engine (`frontends/web/bindings.cpp`, CMake target `calcu1403_web`
in `build/web`, which `frontends/web/build.js` configures with
`CALCU_PRODUCT_1403`) builds the session on `AppPart1403` and this part,
with the ROMs of the page's bundle (`roms::DirectoryBundle`, model by
model). `frontends/web/dist/` has the library's layout: `wasm/`, `bundle/`
(the ROM files), the faceplates `img/pc1403h.png`, `img/pc1403.png`, `img/pc1401.png`, `img/pc1402.png` and the POWER switch's OFF overlays `img/pc1403h-power-off.png`, `img/pc1401-power-off.png`, `presets/` (`examples/bundle.yaml`),
the demo page `index.html` (`?model=`, `?preset=`, `?width=`, `?height=`,
`?mobile=1|0`) and the installed app `app/` (not locked to an orientation;
its icon the Qt app's, `frontends/qt6/resources/linux/calc-u-1403.png`, drawn by
`tools/gen_icon.py` and written by `tools/gen_qt_icons.sh`).
