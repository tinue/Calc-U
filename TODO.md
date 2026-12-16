# TODO

The backlog of the shared library and tools; each product keeps its own
in `products/<product>/TODO.md`.

## Harness

- **`calcu --help`** lists only part of the commands (no `peek`, `poke`, `reset`, `registers`, `break`, `pause`, `resume`, `profile`, `media`, `model`, `open`, …) and `--product` without `c1403`; `docs/formats/harness.md` says it lists every command's usage line. `cli/Cli.cpp` registers fewer than `Run.cpp`'s `addServeCommands`: build both from one registration.
- **Attach** refuses `--rom-folder`/`--roms` (`library/harness/attach/AttachClient.cpp`, `docs/formats/harness.md`), options `calcu` does not have.
- **`tape play <wav>`** for the harness; would replace the hand-written cassette YAML in the tests.
- **`asm` block mode** does not work through `serve`: the lines after `asm 0x8030` are unknown commands.

- **An attached `wait-finished`** answers `done` without ticks, seconds and hour reached (`library/harness/attach/AttachedHarness.cpp` knows only `wait`; read, not run): treat it like `wait`, idle.

## Protocol versions

- **A test that a change raises the version:** the commands, requests and reply fields against a checked-in list.

## Presets and file formats

Stricter checks, best before 1.0 is released: later they would break existing files.

- **A key given twice in a flow mapping** (`{ side: 0, side: 1 }`) is accepted, the last one wins (`library/formats/Yaml.hpp`, `parseFlow`); in a block mapping it is an error.

## Help

- **Glossary warnings** of `tools/help check` (822 for Calc-U-59, 960 for Calc-U-1600): the check takes every word after `_Avoid_:`, also words the glossary avoids only in one sense. Warn only on unqualified words, and qualify the sense-bound ones.
- **The settings chapter** names only the keys (`help/settings-keys.txt`), not the `KeyDecl::label`s the Settings show.

## Shell and bar

- **Module slots never drop from a narrow bar** (`shell/BarModel.cpp`: `droppable = !isSlot`); they need menu entries first (phase 2 of bar-drops-controls).
- **`panelsMinWidth` is 0** for the 1600 and the 1403 (`SharpChrome.cpp`, `Chrome1403.cpp`); the INSPECTOR's button row (386 px) holds the 1600 window, and the view rule doesn't know it.

## Debugger

- **A trace ended by a new machine**: Calc-U-59 writes a SESSION_END, against `docs/formats/trace-container.md` §3; Calc-U-1600 and Calc-U-1403 don't. Leave it out there too (`products/calc-u-59/app/TITraceRecorder.cpp`, `end` after `machineGone`).
- **`--dap <not a number>`** is logged as `--dap -1` (`library/qt6/DapHost.cpp`): log the text as given.
- **Calc-U-SDK's extension**, type `c1403` (`vscode/calcu-debug/package.json`): offers `program.bank`, which the app does not know, and lacks `program.cpu`.
- **`romSources` merged by name** in `DapConfig::effectiveConfig` (`DapConfig.cpp:70`), not by key kind; needs the key table passed in.
- **The DAP variables scheme `1000 * 4 + 1`** is spelled out in the 1403 and 1600 `dap_tests.cpp` and the 1403 `dap_scenarios.py`; name it.
- **The Qt Settings ▸ Debugger rows** are found by the group box's title in the tests.
- **`symbols` and cuasm's `.dbg.json`** (to decide; a spec change in `docs/DAP.md`, so a feature): the DAP/preset `symbols` key reads only `.SYMBOLS:` tables; should it also take a `.dbg.json` (Calc-U has a symbols-only reader, `cuasmSymbols`)?

## Code cleanup

- **The dot-matrix read** (`get_if<DotMatrixFrame>` + glyph read) is repeated in `products/calc-u-1403/app/Product1403.cpp:150`, the 1403 `QtFixture.cpp`, the 1600 `SharpDisplayLines.cpp`, `library/presets/tests/TestPresetRules.hpp`, `library/harness/tests/TestProduct.cpp`; one helper beside `harness/DisplayText`.
- **Small duplicates**: trim/trimmed five times (`formats/Yaml`, `debugger/TextFields`, `harness/Commands`, `opening/AssemblySource`, `presets/HostValues`); `hexAddress` (`harness/ProgramCommands`) beside `parseHexAddress` (`opening/ProgramLoader`); `referenceOf` only in the 1600 `SharpPresetKeys`.
- **Called too often**: `HostDriveRules::productEntries` on every flush; `FloppySideVolume` lists the FAT 2–4× per command; SET over k files does k+1 folder scans.
- **TapeDeck's own file I/O** (`loadForPlay(path)`, `m_path`, `takeLastError`) sits in the machine state record; only `PC1500Machine` uses it.

## CI

- **ccache steps** are copied into four workflows; the stapler retry loop is written twice in `.github/actions/mac-sign-dmg` (testable only on GitHub).

## Tools, tests and Web

- **`tools/run_tests.sh 1403`** leaves out `CalcU1403DapTests` (`RUNNERS`): it is not built, and a name filter misses it.
- **`tools/run_tests.sh`** configures `build/tests` as Debug; the documents' recipe is RelWithDebInfo.
- **Swift `xcodebuild`** fails from a worktree under `.claude/worktrees/`; it works from the main checkout.
- **The Playwright drag test** is flaky locally.
- **web-1403 Playwright `paper.spec.js`** "the INSPECTOR and the CE-126P" fails now and then when the whole suite runs (LPRINT prints nothing within 30 s; 1 run in 7 on 2026-12-14), never alone.
- **`tools/run_tests.sh … --group longer`** needs the full product name (`calc-u-1600`).
- **Flaky under load**: the CalcU1403QtTests SHIFT test (`window_tests.cpp`, fixed waits `run(1000/500/150)`; ~1 in 3 under `-j8`); `library/shell/tests/session_thread_tests.cpp` `ordered` (once under `-j8`); `CalcU59RomMissingBuild`; the Qt DAP smokes (lose the window focus while typing).
- **Calc-U-Site** still names the old Load BASIC Program… / Load Machine Code… items; it changes with the next Calc-U-1600 release.

## Release train

- **Pin sharpdx by commit** (ReleaseIt `read.commit`): with it `release train run --pre` can tell whether the
  emulators' pin on a re-cut Sharp-Data-Exchange `-pre` is still current. Without it, every `--pre` run re-runs
  `tools/sharpdx/pin.sh` for both emulators on this Mac (libsharpdx builds and archive downloads; only slower, no
  extra CI). `vendor/sharpdx/` records only `TAG`: have `pin.sh` take `{commit}` and write it (e.g.
  `vendor/sharpdx/COMMIT`), then add `commit: '^(\S+)'` and `commit_file: ../../vendor/sharpdx/COMMIT` to the
  sharpdx pin's `read` in `products/calc-u-1600/release.yaml` and `products/calc-u-1403/release.yaml`. Then
  `release pins` also flags a moved `-pre` as `MOVED`.
