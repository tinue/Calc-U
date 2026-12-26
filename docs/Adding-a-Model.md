# Adding a model

What one more SC61860 model of Calc-U-1600 needs when its hardware is of a
known kind. Paths are relative to `products/calc-u-1600/`. A model's facts
stand in one row; everything that can be derived from it is generated or
looped over.

## 1. Before any code

- **Facts:** memory map, key matrix, display and port wiring are in
  PC-1403-Ref, with their sources. A fact that is missing there is asked for,
  not guessed.
- **ROM listing:** the addresses of the row (key scan, key-held flag, system
  RAM, font) come from the listing in PC-1403-ROM-Dev.
- **ROM images:** `roms/fetch_roms.sh` downloads them from the public
  PC-1403-ROM (`dumps/<model>/`). Until they are published there, a fresh
  clone and the CI cannot fetch them: copy them into `roms/` by hand and hold
  the push back.

## 2. The model in the harness (`gui` false)

| What | Where |
|---|---|
| The model's row | `sc61860/core/Machine/Models1403.cpp`, its id in `Models1403.hpp` |
| The key matrix and the LCD panel | `sc61860/core/Board/Sc61860Keyboard.cpp`, `Sc61860Lcd.cpp`; a model that shares them points to the existing ones |
| The font, characters on other keys, and, with ROM banks, the ROM code the debugger's steps pass through (the far calls and each bank's stubs, from the listing) | `sc61860/core/Machine/ModelTables.cpp`; shared the same way |
| The board: the row names one of the wirings; address map, key strobes, port lines and card slots of a new one | `sc61860/core/Board/BoardSpecs.cpp`; a new kind of card slot is a layout of `RamCards` |
| The BASIC dialect | `sc61860/core/Program/ProgramMemory.hpp`; the device itself is libsharpdx's |
| The ROM files: a line each with the MD5 and the dump | `roms/fetch_roms.sh` |
| The names of its ROM listings in PC-1403-ROM-Dev | `IMAGES` in `sc61860/tools/read_trace.py` |
| A golden run, recorded once the model runs right | `sc61860/tests/golden-runs/basic-<model>.run` |
| Tests of what only this model has | `sc61860/tests/` |

Fields of the row that are easy to get wrong:

- `trace`: the next free number, never one used before.
- `keyScan`: the address that *every* key scan passes, `keyScanReturn` its
  RTN. With another one the machine never says that it takes keys; the tests
  end at once and name the field.
- `ramBesideCards`: for a model with card slots, the bytes of its RAM beside
  the cards.
- `coldStartAnswer`: the key that answers the ROM's question at a cold start;
  it also needs a startup preset.

## 3. The model in the apps (`gui` true)

| What | Where |
|---|---|
| The faceplate: its entry, and a generator if none draws the model (`tools/genfaceplate list`) | `sc61860/faceplate/faceplates.json` ([README](../products/calc-u-1600/sc61860/faceplate/README.md)) |
| The cross-check list: one line by hand, in the catalogue's order | `tests/EveryModel.hpp` |
| A calendar on the CE-126P, and a startup preset if it asks at a cold start | `examples/<group>/printer/calendar.<group>`, `examples/<group>/startup/`, `examples/bundle.yaml` |
| Help: only what differs in behaviour, such as keys, addresses, settings lines and card slots | `help/`; the lists and tables of the models, the ROM banks' among them, are generated |
| One line for the users | `CHANGELOG.md` |

Then one command writes everything else, in the right order. A new model is
named, which renders its art; after a change of a row alone, no name is needed:

```sh
products/calc-u-1600/tools/update_models.sh PC-1475
```

It writes the art and the layout table, `models.json`, the lists that cannot
read C++ (packaging, the Web's lists, `models.cmake`, the ROM table, the
help's lists, the tables of `examples/README.md`) and the settings keys of the help, and names what is still
missing in the lists kept by hand. The CTests `CalcU1600CoreTests`,
`CalcU1600ModelLists` and `CalcU1600HelpCheck` fail while something is stale.

The tests loop over the catalogue, so a new model is in them by its row: boot,
keys, characters, faceplate, calendar, ROM lookup, debugger. A test that is
skipped for want of a ROM proves nothing.

## 4. The programmer's tools

Each in its own repository, by its own rules, on its development branch:

| Repository | What |
|---|---|
| PC-1403-ROM-Dev | the machine's block in `disasm/tools/export-inc.py`, its listings and include in `export-asm.py`; run both: they write the listings into PC-1403-ROM and Calc-U-SDK and the include into Calc-U-Asm |
| Calc-U-Asm | the include in `builtin.rs`, the machine and its RAM cards in `machine.rs`, the machine lists in `docs/` and in `tests.rs` |
| Calc-U-SDK | the model in `vscode/calcu-debug/models.json` and `package.json`, its clean start in `presets/`, a template and a README in `machines/<model>/`, the test kit's `_MODELS`, the manuals; `tools/check` names what is missing |

## Several models at once

Models on known boards are done in a batch, on one branch:

- Per model: its commit, the build and the tests it touches.
- Once at the end: the generators, the help, `CHANGELOG.md`, the wide run
  of [the test groups](test-groups.md) and the Web builds.
- A model with something new (a kind of board, a display, a kind of key) gets a branch of its own,
  before the batch that builds on it.
