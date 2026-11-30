# Calc-U-1403 app layer

`app/` is everything above the core that is not drawing (namespace
`c1403`). Every host builds on the library's parts (`parts::LibraryParts`)
with the product's data, `librarySetup` in `app/Product1403`: the harness
(`app/HarnessProduct`, emulated time) and a GUI (`app/AppPart1403`).

| File | What it is |
|---|---|
| `Product1403` | The machines, typing (the profile and the host keyboard map `KeyboardMap1403`), the settings declaration (the family's keys, Load Preset…'s folder, the window's place), the ROM lookup by model, the display font, the trace recorder, the debugger, the preset suffixes `.pc1403h` `.pc1403`, `ProductData1403` and `librarySetup` |
| `AppPart1403` | A GUI's app layer: the library's parts on `librarySetup`, paced hosting, the models the GUI draws (`hostDraws`: those with a faceplate, the PC-1403H; the PC-1403 is left out of the model list, the start and `model`, which refuses it with "The PC-1403 has no faceplate here."), the bundle of `examples/`, the Web's upload folder and file cache; `make1403Session` builds the app session over `shell::makeHostSession` |
| `ShellProduct1403` | The family shell's data: no media, no product items, no help address (Help is shown disabled with the library's `kNoHelpYet`), the About texts, the presets' filter and uploads, the settings dialog (`familySections`), the faceplate of a model (`faceplateLayout`), its hit map, the Web's faceplate map |
| `Chrome1403` | The GUIs' look and layout values: light in the case's colours, dark in the bezel's, the LCD's from the generator's lit-LCD palette; the view rule's panels' row below the faceplate (200) and `faceplateUsableWidth` (634, the letter-key pitch at which Calc-U-1600's faceplate is still used) |
| `Faceplate1403Layout` | The PC-1403H faceplate table, written by `faceplate/keys.py`: the image, the LCD and the keys as the library's `shell::FaceplateLayout`, the dot grid, the indicators with their captions and font, the power switch (art only), the palette |
| `LcdLayout1403` | The LCD as the library's `shell::DotMatrixLayout`, in the units of the LCD rectangle: the dots centred where the generator draws them, a box per core indicator (its caption stretched across its box, M inverted, the mode bars as bars), the glass clear so that the art's shows |
| `ProgramLoading1403` | Program files above the core's loader (`core/Program/`: `ProgramFile` asks libsharpdx what a file is, `ProgramLoader` writes it into the RAM through the capability `c1403.program-memory`): the preset section `program:`, the harness's file kinds for `open`, the program area as listing lines (`docs/developer/Harness.md`) |
| `WebPart1403` | The Web page's requests |

## The Web page's requests

| Request | Reply |
|---|---|
| `c1403.shell-product` | `{product, chrome}`: the library's forms of `shellProduct()` and `chrome1403()` |
| `c1403.faceplate-map {model}` | the library's `shell::faceplateValue` of the model's faceplate, its POWER switch (`switches`) and LCD; refused for a model without a faceplate ("The PC-1403 has no faceplate here.") and for a name that is no model |
| `c1403.display-text` | only with `CALCU_WEB_TEST_AIDS` (the Web tests; not in a release Web build, `frontends/web/build.sh --release`): `{on, rows, indicators}`, the display read with the ROM set's font (the harness's `display-text`) and the indicators that are on; refused without a machine |

The Web engine (`frontends/web/bindings.cpp`, CMake target `calcu1403_web`
in `build/web`, which `frontends/web/build.js` configures with
`CALCU_PRODUCT_1403`) builds the session on `AppPart1403` and this part,
with the ROMs of the page's bundle (`roms::DirectoryBundle`, model by
model). `frontends/web/dist/` has the library's layout: `wasm/`, `bundle/`
(the five ROM files), `img/pc1403h.png` and the POWER switch's OFF overlay `img/pc1403h-power-off.png`, `presets/` (`examples/bundle.yaml`),
the demo page `index.html` (`?model=`, `?preset=`, `?width=`, `?height=`,
`?mobile=1|0`) and the installed app `app/` (not locked to an orientation;
its icon the Qt app's, `frontends/qt6/resources/linux/calc-u-1403.png`, a
placeholder cropped from the faceplate by `tools/gen_qt_icons.sh`).
