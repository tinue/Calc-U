# Developer documentation

For people who build Calc-U-1600 from source or work on the emulator
itself. Using the emulator (including writing programs for the calculators
with its debugger) is covered by the help (below, "The help").

## Build and test

- [Building.md](../../../../docs/Building.md) (repository root) —
  prerequisites, `libsharpdx`, getting the ROMs, per-platform builds,
  CLion, running the tests, packaging.
- [roms/README.md](../../roms/README.md) — where each ROM image comes from
  and its checksum; `roms/fetch_roms.sh` downloads them: the full set that the one ROM lookup checks
  at every start (Building.md, "Get the source and the ROMs").
- [Cloud-Sessions.md](../../../../docs/Cloud-Sessions.md) (repository
  root) — how the repository is set up for Claude Code cloud sessions;
  [CLAUDE.md](../../CLAUDE.md) holds the project instructions for Claude
  Code.
- [macos-signing.md](../../../../docs/macos-signing.md) (repository root)
  — how the macOS apps are signed and notarized.
- [TODO.md](../../TODO.md) — known issues, open work and the code-cleanup
  backlog.
- [CHANGELOG.md](../../CHANGELOG.md) — what changed in each release.

## Repository map

| Folder | What's in it |
|---|---|
| `core/` | The emulator, free of Qt: CPUs, machines, connectors and cards, loaders, the debugger's targets and views (`core/Debug/`); `tests/` holds the test suite (presets are the library's; the resumable jobs the library's operations). The program loaders are `core/Loaders` (what a file is, BASIC, the one machine-code plan, its write and reply, one sentence per refusal), on the loader memory access kind (`c1600.loader-memory`, `core/Machine/SharpLoaderMemory`); `core/ProgramFile` and `core/MachineCodeFile` hold the classifier and the plan |
| `app/` | The app logic every frontend shares, free of Qt: the live machine and its operations, the media kinds of the library's media part, pacing, settings, paths, layouts ([App-Layer.md](App-Layer.md)); the program loader `app/SharpProgramLoader` under the library's program part (`program-kind`, `load-basic`, `code-plan`, `load-code`, commands of the harness too); `app/tests/` |
| `sc61860/` | The SC61860 models (PC-1403H, PC-1403, PC-1401, PC-1402, PC-1360, PC-1421, PC-1261, PC-1460, PC-1350, PC-1350J): `core/`, `app/`, `port11/` (the 11-pin port's devices), `faceplate/`, `tests/`, `tools/` and their documents ([App-Layer.md](../../sc61860/docs/developer/App-Layer.md)); `app/Families` joins them with the others |
| `frontends/web/` | The web client: WASM bindings, worker, React UI, installable app, Playwright tests ([Web-Client.md](Web-Client.md)) |
| `frontends/qt6/` | The desktop app (`frontends/qt6/app/`) and its bundled resources: cards, faceplates, platform files (`frontends/qt6/resources/`) |
| `firmware/` | Our own ROMs, e.g. the host-drive driver ROM (`firmware/pc1600-hostdrive/`) |
| `tools/` | Build scripts, `build_wasm_check.sh`, `dap_scenarios.py` (for the repository's `tools/dap_smoke.py`), `read_trace.py`, `make_screenshots.sh` |
| `examples/` | User-facing samples; the release bundles those `examples/bundle.yaml` lists ([README](../../examples/README.md)); `examples/pc1500/setup/` prepares memory modules ([README](../../examples/pc1500/setup/README.md)) |
| `dev/` | Developer material that is not shipped: hardware checks and their presets ([README](../../dev/README.md)) |
| `headless/` | Gitignored scratch output of `calcu` runs and ad hoc checks ([README](../../headless/README.md)) |
| `release.yaml` | The release settings (assets, signing certificates) for the ReleaseIt tool |

## How the emulator works

- [Faceplate-Guesses.md](Faceplate-Guesses.md) — what the Sharp faceplate
  generators draw without having measured it, for review.
- [App-Layer.md](App-Layer.md) — `core/`, the app layer `app/` and the
  frontends: the layering rules, the app session and `SharpAppPart`, resumable jobs, the
  WebAssembly check.
- [Web-Client.md](Web-Client.md) — the WebAssembly frontend: worker and
  bindings, the `dist/` contract for embedding, the installable app,
  storage, what it leaves out.
- [PC1600-Core-Limitations.md](PC1600-Core-Limitations.md) — the deliberate
  shortcuts, unmodelled parts and open assumptions in the PC-1600 core.
- [PC1600-Serial-Port.md](PC1600-Serial-Port.md) — the RS-232C port on a
  host pseudo-terminal: transport, line model, probe tooling.
- [PC1600-Host-Drive-Internals.md](PC1600-Host-Drive-Internals.md) — the
  host-drive ROM, its I/O protocol and FILE functions.
- [Debugger-Internals.md](Debugger-Internals.md) — how the DAP debugger is
  built: transport, run control, where the code is, design rules.
- The SC61860 models, in `sc61860/docs/developer/`:
  [App-Layer.md](../../sc61860/docs/developer/App-Layer.md),
  [Harness.md](../../sc61860/docs/developer/Harness.md),
  [Debug-Target.md](../../sc61860/docs/developer/Debug-Target.md),
  [Inspector.md](../../sc61860/docs/developer/Inspector.md),
  [CE-126P-Printer.md](../../sc61860/docs/developer/CE-126P-Printer.md),
  [CE-140F-Disk-Drive.md](../../sc61860/docs/developer/CE-140F-Disk-Drive.md),
  [ROM-Dev-Runs.md](../../sc61860/docs/developer/ROM-Dev-Runs.md),
  [Trace-Format.md](../../sc61860/docs/developer/Trace-Format.md).
- [LCD-Text.md](LCD-Text.md) — reading the display as text: the ROM fonts,
  the cursor, the encoding, and where to use it (the harness's `display-text`,
  `expect:`, `c1600/display-text`).

## Sources

Comments and docs cite the original sources: the Technical Reference
Manual (TRM), the Service Manuals, data sheets and the ROMs (by bank and
address). Hardware facts collected from these sources are written up in
the research repository
[PC-1600-Ref](https://github.com/tinue/PC-1600-Ref). Comments
cite it as `Ref/<path>`, a path inside that repository, e.g.
`Ref/Keyboard/PC-1600-Keyboard.md §5`.

## File formats

- The `*.floppy.yaml` Sharp pocket floppy format (the CE-1600F's and the
  CE-140F's disk), for other tools that read or write it: [docs/formats/media.md §2](../../../../docs/formats/media.md#2-floppy-disk).
- The harness commands: [Harness.md](Harness.md); the DAP server:
  [docs/DAP.md](../../../../docs/DAP.md).
- Memory modules (`*.module.yaml`) are user-level:
  [09-module-definitions.md](../../help/09-module-definitions.md) and
  [10-module-definition-format.md](../../help/10-module-definition-format.md).
- Presets are described in the help,
  [6 Presets](../../help/06-presets.md) and its
  [Sharp sections](../../help/10-preset-sections.md).

## The help

The user guide is the help (on the web at
<https://calc-u.org/1600/>), Markdown in the source repository:

- [help/](../../help/) holds Calc-U-1600's product parts, chapter by
  chapter (`help/help.yaml` lists them), with their pictures in
  `help/images/`; the family's shared parts are in
  [library/help/](../../../../library/help/) at the repository root.
  The ten chapters are the family's; developer documents
  stay here in `docs/developer/` and are not help.
- `tools/help check calc-u-1600` (at the repository root) checks it: the
  chapters, every link and anchor, every picture used, no product word in
  a shared part, every settings key described in chapter 8
  (`help/settings-keys.txt`, written by `CalcU1600HelpTests` with
  `CALCU1600_HELP_KEYS=1`). It runs in Frequent (`CalcU1600HelpCheck`,
  `CalcU1600HelpBuild`); `tools/help build calc-u-1600` writes
  `Calc-U-1600-help.zip` (`build/help/`), which the release carries (the
  workflow's `help` job). The glossary's "Avoid" words are warnings
  (`tools/help check calc-u-1600` without `--quiet-warnings` lists them).
- A user-visible change updates its chapter in the same step.
- [screenshots/README.md](screenshots/README.md): the scripted
  scenarios, one per help chapter, behind `help/images/` (through harness
  attach), and how to take them again with `tools/make_screenshots.sh`
  (Checkpoint `CalcU1600HelpPictures`).
