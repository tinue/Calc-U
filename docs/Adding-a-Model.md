# Adding a model

What one more SC61860 model of Calc-U-1600 needs when its hardware is of a
known kind. Paths are relative to `products/calc-u-1600/`. A model's facts
stand in one row; everything that can be derived from it is generated or
looped over.

The hardware facts come first: memory map, key matrix, display and
port wiring are in PC-1403-Ref, with their sources, before any code. A fact
that is missing there is asked for, not guessed.

## Checklist

| What | Where |
|---|---|
| The ROM files: name, source and MD5 | `roms/fetch_roms.sh`, `roms/README.md` |
| The model's row | `sc61860/core/Machine/Models1403.cpp`, its id in `Models1403.hpp` |
| The key matrix and the LCD panel | `sc61860/core/Board/Sc61860Keyboard.cpp`, `Sc61860Lcd.cpp`; a model that shares them points to the existing ones |
| The font, characters on other keys, and the ROM code the debugger's steps pass through | `sc61860/core/Machine/ModelTables.cpp`; shared the same way |
| The board: the row names one of the wirings; address map, key strobes, port lines and card slots of a new one | `sc61860/core/Board/BoardSpecs.cpp`; a new kind of card slot is a layout of `RamCards` |
| The BASIC dialect | `sc61860/core/Program/ProgramMemory.hpp`; the device itself is libsharpdx's |
| The trace number: the next free one, never one used before | the row, `sc61860/docs/developer/Trace-Format.md` |
| The names of its ROM images in PC-1403-ROM-Dev, for the coverage summary | `IMAGES` in `sc61860/tools/read_trace.py` |
| The faceplate: its entry, and a generator if none draws the model (`tools/genfaceplate list`) | `sc61860/faceplate/faceplates.json` ([README](../products/calc-u-1600/sc61860/faceplate/README.md)) |
| The cross-check list: one line by hand | `tests/EveryModel.hpp` |
| A golden run | `sc61860/tests/golden-runs/basic-<model>.run`, recorded once the model runs right |
| An example, and a startup preset if it asks at a cold start | `examples/` |
| Tests of what only this model has | `sc61860/tests/` |
| Help: only what differs in behaviour, such as keys, addresses and settings lines | `help/`; the lists and the table of the models are generated |
| One line for the users | `CHANGELOG.md` |
| The SDK's own model list and include file | Calc-U-SDK, in its repository |

`ownRam` in the row is for a model with card slots: the bytes of its RAM
beside the cards. `gui` stays false until the faceplate is there.

Then run the generators once, `sc61860/faceplate/build.sh` first (it renders the
art and writes the layout table):

```sh
cmake --build build/groups
cd products/calc-u-1600
CALCU1600_MODELS_JSON=1 ../../build/groups/products/calc-u-1600/CalcU1600CoreTests models_json
python3 -B tools/gen_models.py
CALCU1600_HELP_KEYS=1 ../../build/groups/products/calc-u-1600/CalcU1600HelpTests
../../tools/help check calc-u-1600
```

The first writes `models.json` from the rows, the second everything that
cannot read C++ (packaging, the Web's lists, `models.cmake`, the help's
lists). The CTests `CalcU1600CoreTests` and `CalcU1600ModelLists` fail
while one of them is stale.

What is still missing, the tests that loop over the models name: the ROMs, the
line in `EveryModel.hpp`, the faceplate, a key that no code answers. A test
that is skipped for want of a ROM proves nothing.

## Several models at once

Models on known boards are done in a batch, on one branch:

- Per model: its commit, the build and the tests it touches.
- Once at the end: the generators, the help, `CHANGELOG.md`, the wide run
  of [the test groups](test-groups.md) and the Web builds.
- A model with something new (a kind of board, a display, a kind of key) gets a branch of its own,
  before the batch that builds on it.
