# Calc-U

One repository for the Calc-U products: Calc-U-59 (TI-58/58C/59) and
Calc-U-1600 (PC-1500/1500A/1600), and Calc-U-1403
(PC-1401/1402/1403H/1421/1360, SC61860), which so far has its faceplates, its core
for the PC-1403H, PC-1403, PC-1401, PC-1402 and PC-1360 (its own board, RAM cards in two slots) with BEEP and a
program loader (and the PC-1421, in the harness only: no faceplate yet, its financial keywords not tokenized), its
app layer for a GUI (those five, each with its faceplate), its host drive (a CE-140F on the 11-pin port, its disk a folder) and CE-140F
floppy drive, alone or together (X: the floppy, Y: the folder), its CE-126P printer with its cassette (the library's
paper, beside the library's INSPECTOR with the PC-1403's and the PC-1401's views), its examples (two printer programs for the PC-1403H and the PC-1401, a ROM-Dev run),
its Qt and Web frontends (both load programs), its harness entry, its DAP server (for Calc-U-SDK's VS Code extension;
not on the Web) and its release workflow (`calc-u-1403.yml`); it has
no help yet (Help is disabled with its reason) and is built only with `CALCU_PRODUCT_1403` (off by default). Each product is released separately, with its own version and tags; all of them
build on one shared library.

calc-u.org is built from tinue/Calc-U-Site (`../Calc-U-Site`), by that
repository's own rules; it takes each release's help and Web assets.

Calc-U-SDK (tinue/Calc-U-SDK, `../Calc-U-SDK`) holds what programmers use with the apps: the VS Code extension
(debug types `c1403`, `c1600`), its presets and templates, the commented ROMs, the includes, the Python test kit and
`install.sh`, which builds cuasm. Its tests here (`CALCU_SDK_DIR`, default `../Calc-U-SDK`) are left out without it. The
extension's protocol is `docs/DAP.md`: a change there lands here first, then in the SDK.

## Layout

```
CMakeLists.txt          one root CMake project for every product
library/<area>/         the shared library, calcu_library
products/<product>/     everything of one product: release.yaml, CHANGELOG.md,
                        core/ app/ frontends/ tests/ examples/ roms/ help/ docs/
                        faceplate/ (generators of the faceplate art and key tables)
vendor/sharpdx/         libsharpdx (Sharp-Data-Exchange), the program loaders'
                        file formats and tokenizer (tools/sharpdx/)
vendor/jetbrains-mono/  JetBrains Mono NL, the fixed-width font bundled with
                        every Qt app and Web client
docs/                   formats/, GLOSSARY.md, Process.md, test-groups.md,
                        Building.md, Cloud-Sessions.md, macos-signing.md,
                        DAP.md
tools/  ci/  .github/workflows/
```

- `calcu_library` is one static C++20 library with one folder per area
  (`machine`, `sessions`, `presets`, `media`, …). Headers and sources sit
  together, file names in PascalCase, namespace `calcu::<area>`, includes
  rooted at `library/` (`"machine/Machine.hpp"`). Other targets: the
  `calcu` harness, `calcu_web_glue`, `calcu_qt6` (Qt builds only) and the
  attach endpoint (development builds only).
- Dependencies point one way: an area uses the standard library and areas
  of the levels below its own, never one of its own level or above. A new
  include against this order is a bug; tests and products may use any area.
  1. `applog`, `files`, `formats`, `machine`: the standard library only
  2. `settings` (on `files`); `pacing` (on `machine`), `roms` (on
     `machine`, `files`)
  3. `sessions`
  4. `typing`, `peripherals`, `shell` (its `SessionThread` uses `harness`
     only for attach, in `CALCU_ATTACH` builds), `testing`
     (the tests' runner and rigs, used only by tests)
  5. `startup`, `control`, `web` (only `applog`, `files`, `sessions`,
     `settings` and `shell`)
  6. `presets`
  7. `paper`, `debugger`, `media`: each adds its steps to the presets'
     vocabulary
  8. `opening` (calls the presets and media parts), `dap` (the DAP server
     for VS Code, on the debugger; not in Emscripten trees)
  9. `parts`, the composition root that builds and wires the parts
  10. `harness`
  11. `qt6` (`harness` for attach, in `CALCU_ATTACH` builds, and for the apps' `--serve`)
- Library code throws no exception across an interface and uses no RTTI,
  no threads and no locks; failures are return values. Sessions are
  single-threaded. The one exception are the host adapters at a
  session's edge, which may hold threads and locks and say so in their
  header: `shell/SessionThread`, `shell/HostAppLog`, `harness/attach/`, the harness's
  `serve` with add-ons (`harness/Run`, `harness/DapServeAddOn`), the pseudo-terminal link of
  `peripherals`, and `qt6`.
- `products/calc-u-1403/port11/` (`calcu1403_port11`) uses the standard library only, not even `calcu_library`:
  Sharp-Data-Exchange-Hardware builds its files into the firmware of a device for real Sharps.
- A product's code that implements a library interface stays in the
  product (`core/`, `app/`), in the product's style.
- Two logs, never mixed: the session's `log` says what the calculator
  ran (presets, elapsed time, register writes; the RUN LOG tab), the app log
  (`applog`, `SessionContext::appLog()`, each host's sink) how the app
  ran. A failure the app goes on after is an app log `warn` with its
  cause; an end or a start that fails is an `error` with all that is
  needed to find out why.

## The products must not drift apart

- Anything that is not truly specific to one machine belongs in the
  library. Only what is truly specific stays in a product (the TI-59's
  magnetic cards, the PC-1600's own peripherals).
- A change to shared behaviour (library, a frontend structure, harness,
  help, settings, formats) is carried to every product in the same
  branch. Every product builds and tests green on `main`.
- When in doubt, it is shared. A divergence that is found is a bug.

## No jumping controls (every GUI, every frontend)

- A control never moves because another control came or went. Bars,
  rows and dialogs keep their alignment (left stays left) whatever is
  shown.
- What the machine as configured can never have is not shown (no disk
  controls next to a CE-150, no card controls on a TI-58). Leave it out
  only where the controls around it stay where they are: such controls
  go at the end of their row, or after the controls that never change.
- What is only unavailable for now is shown disabled, with the reason
  as its tooltip.
- The one exception: the PC-1500/1500A and the PC-1600 differ too much
  for one layout; switching between them may reorder controls.

## Desktop, mobile and bars

The rules live in `library/shell/BarModel`, `library/shell/MenuModel` and
`library/shell/View`; the code is the rule. The Web page draws the models
its worker serves (`shell::ModelHost`); `library/web/components/shellModel.js`
mirrors only the rules that run on the page's clock and measurements (the
view, `barFit`, the paper row's compact rule, "Loading…", notices, the
pointer, About's page and display rows).

- Every window is desktop or mobile (`shell::Traits::mobile`). Desktop:
  Qt always, a Web page in a desktop browser's tab; it has a menu bar.
  Mobile: the iOS app, the installed Web app, a browser asking for the
  mobile site (`calcuShellMobile`); it never has a menu bar.
- The Web has three kinds of page: the full app (`dist/app/` in a
  desktop browser's tab: desktop, with all a desktop window offers, such
  as the paper in its own window, the `paperWindow` prop), the demo (the
  component embedded in another page, the website's demo: desktop, but
  nothing that opens windows of its own) and mobile (above: the installed
  app, the mobile site). Qt is always the full desktop window.
- More is on every bar, at the right edge (End pushed, More alone in it).
  Load Preset… and Settings… are inside More, never bar buttons.
- More holds every menu item, in menu order under a heading per menu
  (FILE, EDIT, MACHINE, HELP); submenus stay submenus. Cold boot asks
  first there.
- The mobile bar keeps what is used while the machine runs: the model
  picker, the module slots and the media of the product's
  `mobileBarMedia`. Places go to More ▸ Peripherals ▸; every other media
  place gets a submenu in File (so in More): its entries, then Name & Save….
- A bar below a faceplate too narrow for it drops its labels, then the
  controls a menu also has (`BarControl::droppable`: the places' controls
  from the right, then the model picker), by `shell::barFit`.
- A place picker's empty entry names its place ("No printer").
- Every calculator has its natural orientation, its faceplate's
  (Calc-U-59 portrait, Calc-U-1600 and Calc-U-1403 landscape). A window in it always shows
  the whole faceplate; no other rule takes it away. The panels get only the
  room left over. The other orientation has its own rule per product:
  Calc-U-1600 and Calc-U-1403 upright keep the faceplate where it is wide
  enough to use (the chrome's `faceplateUsableWidth`, a tablet), else the
  panels alone (a phone); with no panel to show the faceplate stays, as
  large as the window allows, never an empty window; Calc-U-59
  turned keeps the faceplate with the panels beside it.
- One view rule for every GUI, `shell::view` (`library/shell/View`, in
  JS `calcuShellView`): the faceplate as large as the window allows; the
  room left beside or below it picks the view (panels next to it or
  underneath) when it takes the panels' minimum (the chrome's
  `panelsMinWidth`/`panelsMinHeight`), else the product's fallback
  (Calc-U-59: its pages; Calc-U-1600 and Calc-U-1403: the calculator alone, or the panels
  alone by the rule of the other orientation, without the bar: the bar
  goes with the faceplate; never the panels alone when there is no panel
  to show, `ViewInputs::panelsToShow`). Desktop follows its window's
  size, mobile its rotation; where an app can lock its orientation it is
  locked to the faceplate's (Calc-U-59: portrait), Calc-U-1600 and
  Calc-U-1403 are not.
- Look and layout values live in the product's chrome (`app/TIChrome`,
  `app/SharpChrome`, `app/Chrome1403`, the library's `shell/Chrome`), read by every GUI: Qt
  builds its stylesheets of it, Swift reads it through the bridge, the Web
  gets it with the shell-product answer as CSS custom properties. Panels
  side by side share the header height, the button-bar height and the
  pill. The component sets draw the shell with the common colours and
  `shell::shellColourNames()` (menus, dialogs, banner, the control bar's
  pickers and actions, paper), which every
  product's chrome gives. A colour literal in a frontend or a component
  set fails the CTest `…ChromeColours` (the product's, the library's).

## Working

- Working language English, for documents, code, comments and commit
  messages. Use the terms of `docs/GLOSSARY.md`.
- Short feature branches from `main`, merged with `--no-ff`; development
  and releases follow `docs/Process.md`. Pushing is fine; force-pushing
  is not.
- A fresh worktree lacks the git-ignored ROM folders: copy them from the
  main checkout, never commit them.
- Tests: every test is in a group of `docs/test-groups.md` (Frequent on
  every change). Golden runs and reference runs are references: a
  difference is a finding to report, never a new reference.
- Code explains itself where it stands: a short comment that says why,
  not a pointer to another document.
- Help is Markdown in `library/help/` (shared parts) and
  `products/<product>/help/` (product parts), checked and built by
  `tools/help check|build <product>`. A user-visible change updates its
  chapter in the same branch.
- A product's `CHANGELOG.md` is for its users: the people who use the
  GUIs, presets and media files, the harness, the Python test API
  (Calc-U-SDK's test kit) or the debugger (DAP, VS Code), not those who work
  on the emulator. What they cannot see (structure, tests, build,
  developer documents, internal formats) stays out. Terse: one line per
  entry, related changes in one entry, an explanation only where a user
  has to act (a file to convert, a renamed command or key).
- The formal specifications are binding: the file formats in
  `docs/formats/`, and the product references next to the code
  (`products/calc-u-59/docs/developer/`, `products/calc-u-1600/docs/developer/`,
  `products/calc-u-1403/docs/developer/`).
  A change to a format, protocol or interface updates its specification
  in the same branch.
- Hardware and firmware facts come from the research skills (`sharp` for
  every Sharp machine, `ti-58-59`) and the research repository
  `~/Development/ti/TI-59/TI-59-Ref`. Don't invent facts
  (sizes, behaviour, limits); ask.
- A new TI-58/58C/59 hardware fact found here (a measurement, an
  observation in the emulator) goes into
  `~/Development/ti/TI-59/TI-59-Ref`, by its `CONVENTIONS.md`, and is
  cited here as `TI-59-Ref/<path>`; memory keeps only how the emulator
  uses it, with the pointer. ROM readings go into the listings in
  `~/Development/ti/TI-59/TI-59-ROM-Dev` (its `STATUS.md`), exported to the
  public TI-59-ROM and cited here as `TI-59-ROM/disasm/<file>`.
  TI-59-Ref is public; collected third-party material stays in the
  private `~/Development/ti/TI-59/TI-59-Material`.
- A new PC-1500/1500A/1600 hardware or firmware fact found here (a
  measurement, a ROM reading, an observation in the emulator) goes into
  the research repository `~/Development/sharp/PC-1600/PC-1600-Ref`, by
  its `CONVENTIONS.md`, and is cited here as `Ref/<path>`. It never lives
  only in agent memory: memory keeps how the emulator uses a fact, with
  the pointer. That repository is public; material not for publication
  (the superRAM r4 manuals, SRAMINIT/SRAMTEST, spellbound's test suite)
  stays in the private `~/Development/sharp/PC-1600/PC-1600-Material`, and Calc-U holds
  only the coded module and the acknowledgment.
- Agent knowledge follows the code: a rename also changes the skills,
  `CLAUDE.md` files and memory that use the old name.
- The code and these rules are the current state. Earlier decisions are
  not an argument. A change is proposed as "today it is X, proposed Y";
  once agreed, the code or the rule changes, without a log of decisions.
