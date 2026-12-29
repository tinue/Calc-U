# Web client

The browser frontend: the same `core/` + `app/` as the desktop app,
compiled to WebAssembly, with a React page that looks like the Qt window.
One build (`frontends/web/dist/`) serves the library's three kinds of page
(`docs/formats/web-embed.md` §6):

- the **full app** (`dist/app/` in a desktop browser's tab, with the paper
  in a window of its own);
- the **demo**, embedded in a web page as a component;
- **mobile**: the installed offline app (`dist/app/`, a PWA) and the
  mobile site.

It is made for landscape screens and tablets; a phone works (touch takes
the nearest key, the menus are taller on touch screens) but gets the
calculator alone in landscape. The view is the library's rule
(`calcuShellView`, as the Qt window's `shell::view`, on app/'s chrome
`SharpChrome`): the faceplate is as large as the client allows, and the
panels (inspector, paper, printer) appear only when the room left below it
is at least `panelsMinHeight` (200 px) -- in tall windows, not on a phone
in landscape or in a wide, short window, where the calculator is alone (it
has no panels beside it). The installed app is not locked to an
orientation: in landscape, its natural orientation, the faceplate is
always shown; upright, a faceplate narrower than `faceplateUsableWidth`
(678 px, a phone) gives way to the panels alone, a tablet keeps it with
the panels below. The paper panel is the library's (`CalcuPaperPanel`)
and is always there, named after the printer plugged in; a printer taken
out leaves its paper under its name, dimmed (the control state keeps it
as the panel's owner while the model has a place it fits).
Which panels show is the library's panel row (`shell::panelRow`, in JS
`calcuShellPanelRow`): the inspector sits beside the paper where the view
rule's debugger fits (`debuggerMinWidth`, 700 px across the window);
narrower, the paper shows while a plotter owns it (also one taken out),
the CE-158's output while the CE-158 is plugged in, and the inspector
only when neither does. The panels alone (mobile, upright) are the paper,
with its hint "No printer attached." while it has no owner, and the
CE-158's output, never the inspector.
The panels are in the library's frame (`ShellPanel`, `ShellPaperDock`,
`library/web/components/Panels.jsx` and `panels.css`). The inspector is
the library's `ShellInspector` (its pills from the session's
`inspector-menu`, a view's text from `inspector-view`) with the product's
Module YAML (`c1600.module-yaml`) before Clear (`src/Panels.jsx`).

The page is desktop or mobile (the library's `calcuShellMobile`,
`library/web/components/useShell.jsx`; `?mobile=0|1` in a
test): mobile for the installed PWA and for a browser that asks for the
mobile site. Desktop has the menu bar, mobile none; the control bar ends
with More on both (Load Preset… and Settings… in it). The mobile bar
keeps the model, the slots and the disk controls (`mobileBarMedia` of
`app/SharpShellProduct`): the peripherals are in More ▸ Peripherals ▸, the
cassette in More ▸ Cassette ▸ (its entries, then Name & Save…). The bar
is fitted under the faceplate by the library's rule (`useShellBarFit`,
`calcuShellBarFit`, as on Calc-U-59): the labels "Cassette:" and "X:"
only where the whole bar fits the faceplate's width with them; as wide as
the faceplate, wider where the controls need more, never wider than the
window. Upright, where the faceplate would be narrower than
`faceplateUsableWidth` (a phone in portrait), the panels alone are shown,
without the faceplate.

```mermaid
flowchart LR
    Page["Page (main thread)<br/>React: menu bar, faceplate, LCD canvas,<br/>control bar, panels, dialogs"]
    Worker["library worker (Web Worker)<br/>WorkerHost: the library's app session<br/>with SharpAppPart and SharpWebPart, 60 Hz host call"]
    FS["Emscripten FS<br/>/bundle /presets /uploads<br/>/persist = IndexedDB (IDBFS)"]
    Page -- "command / request / answer" --> Worker
    Worker -- "state, stream, reply,<br/>ask, sound messages" --> Page
    Worker --- FS
```

The messages are the session protocol's
([`docs/formats/session-protocol.md`](../../../../docs/formats/session-protocol.md)
at the repository root).

## Layout of `frontends/web/`

| File | What it is |
|---|---|
| `bindings.cpp` | The product's factory of the library's app session (`CALCU_WEB_PRODUCT(CalcU1600Host, …)`): the library's `SettingsPart` and `ControlPart` (no host folder in a browser and the uploads folder for the files of Load Preset…, `SharpAppPartOptions`), `SharpAppPart`, `SharpWebPart` (app layer) and the session; the library's `WorkerHost` translates its messages |
| `src/CalcU1600.jsx` | The page, put together from the React set's shell by the library's `useShellClient` and `ShellClient` (`library/web/components/ShellClient.jsx`, the library's: `useCalcuShell` over `useShell()`, the keyboard, the focus, the paste, the drop, the view rule; the faceplate `ShellFaceplate` with the model's art and its aspect, a host SHIFT tap drawn pressed for a moment): `ShellMenuBar`, `ShellControlBar` (the slot picker `ShellSlotPicker` with Name & Save, the library's `ShellTapeControl` for the cassette, its counter the media part's `tape-counter`, lit by the tape's motor in `media-activity` (`useCalcuMediaLamp`), and the library's `ShellDiskControl` for the CE-1600F, its lamp from `media-activity`: the bar's own controls of those medium kinds), the shell's dialogs (Saved Media… `ShellSavedMedia`; Name & Save of a module, the disk and the cassette with the prompts of `SharpShellProduct`'s `nameAndSave`, which the worker serves by place in `web.shell`), notices, "Loading…" and "ROMs missing"; the menus, the bar, the settings dialog, About and the Name & Save prompts from the worker's topic `web.shell` (the library's models, `SharpWebPart::shellSetup`), the product's data (help address, the uploads' accept list) and chrome from the request `c1600.shell-product` through the library's `useShellProduct`, the faceplate's hit map and LCD layout from `c1600.faceplate-map {model}` through `useFaceplateMaps`; File ▸ Load Program… (its one file sent as the session's `open`, way `dialog`, `program`: a preset refused) and an opened program file (the stream `program-opened`) are the library's program flows (`library/web/components/useProgramLoading.jsx` with the dialogs of `CodeAddressDialog.jsx`, which `ShellClient` wires by the product's `programSuffixes`; the file picked by those suffixes; a refusal is the shell's notice); Load Preset… (the files of the product's `presetUploads`: the preset with the files it names) and the drop through `calcuOpenFiles` and `calcuFileDrop` (a drop of exactly one file); the page's glue is the library's (`library/web/components/useShellProduct.jsx`, `ShellMedia.jsx`; `calcImage`, `sizeCanvas` in `library/web/src/canvas.js`). The loaders: the library's `program-kind`, `load-basic`, `code-plan` (asked again per keystroke in the address dialog), `load-code`, each carrying the file's bytes (`opening/ProgramPart` over `app/SharpProgramLoader`) |
| `src/*.jsx`, `src/*.js` | The client, compiled with the library's page side (`library/web/src/`) into one `dist/calc.js` (one global, `CalcU1600`) |
| `calc.css` | Styles, all under `.calcu-client`, on custom properties only: app/'s `SharpChrome` (`c1600.shell-product`'s `chrome`, light or dark with the system, set on the root by `calcuChromeStyle`), neutral system colours for its own names until the engine answers (the common ones and `shell::shellColourNames()` are the library's `shell.css`, as are the control bar's pickers and actions, the pickers' arrow in the chrome's dim text) |
| `app/` | The installable app's page and manifest; its stylesheet, app page, service worker and worker entry are the library's (`library/web/app/`) |
| `build.sh`, `build.js` | The build (below): `build.js` names what is the product's (the engine, the worker's configuration with the mount `/persist` and the lock `calcu1600-storage`, the files, the sources), the library's `library/web/build/product.js` does the steps |
| `tests/`, `run-tests.sh`, `playwright.config.js` | Playwright tests; the servers and the shared configuration are the library's (`library/web/tools/playwright.sh`, `playwright-config.js`) |

## Build and test

```sh
frontends/web/build.sh        # emcmake build of the calcu1600_web target, then dist/
frontends/web/run-tests.sh    # Playwright on ports 8160 and 8161: root, sub-path (@subpath), offline (Chromium, WebKit), prerender
```

`build.sh` needs `emcmake` (the emsdk release the workflows pin, as for the
[WebAssembly check](../../../../docs/Building.md#the-web-clients)), node and the ROMs. The
engine is the CMake target `calcu1600_web` of the repository's root project,
built in its `build/web` tree
(`calcu1600-core.js` / `.wasm`): no `-pthread`, native wasm exceptions,
`IDBFS`. `build.js` hands the product's values (engine, worker
configuration, the files of `dist/`, sources, component) to the library's
Web build (`library/web/build/product.js`, the same steps for Calc-U-59;
`CALCU_WEB_DIST` names another output folder, `CALCU1600_ROMS_DIR` another
ROM folder), which builds the engine, copies the files, writes
`calc-engine-worker.js` and runs the library's product build
(`library/web/build/dist.js` `buildProduct`, which the library's test
product uses too): it compiles the JSX with the library's vendored Babel (`library/web/vendor/`, also React 18, ReactDOM and ReactDOMServer; no npm
runtime dependencies), fails on a `calc.css` selector outside `.calcu-client`, copies
[`examples/bundle.yaml`](../../examples/bundle.yaml) and exactly the files it
lists (each preset and the files it names; nothing else of `examples/`) into
`presets/` (the page's Examples come from the session's `preset-list`
request), writes `files.json`, stamps
the service worker's precache list and writes `MANIFEST.json`; the version
is the one `release.yaml` names (the Qt app's `APP_VERSION`, as ReleaseIt
and the help tool read it). `run-tests.sh` serves `dist/` with the
library's `library/web/tools/serve.py` (started by `library/web/tools/playwright.sh`); the offline and prerender tests use
`library/web/tests/dist-helpers.js`. `build.sh` makes the test build (the
CMake option `CALCU_WEB_TEST_AIDS` ON in `build/web`: the session answers
the Web tests' `c1600.upload` and `c1600.display-text`); `build.sh
--release` the release build, without them (the option OFF; only
`app/SharpWebPart.cpp` is compiled again). CI's `web` job
builds the test build and tests it, then builds `--release`, checks it
(`tests/web_no_test_aids.sh frontends/web/dist`) and uploads that one as
`Calc-U-1600-web-<version>.zip`; a release attaches it as
`Calc-U-1600-web.zip`.

## The `dist/` contract

- **Location independent.** Every URL is relative to `calc.js`
  (`document.currentScript`), so `dist/` works under any path. The tests
  serve it at a root and under `/anything/calc/`.
- **Embedding.** A page loads React 18, then `calc.css` and `calc.js`
  (classic scripts), and renders
  `React.createElement(CalcU1600, props)`:

  The props are the family's shared ones (`docs/formats/web-embed.md`
  §1.1 at the repository root); Calc-U-1600 has none of its own.
  `paperWindow` (the app page passes `true`) gives on a desktop page the
  paper panel's button that opens the paper in a window of its own
  (`useCalcuPaperWindow`, `library/web/components/PaperWindow.jsx`).
  `layout` takes only `"auto"`, the default; `model` takes a model's name
  (`PC-1500` … `PC-1350J`); without `width` and `height` the client fills
  its parent.

- **Prerender-safe.** Rendering has no side effects: the worker, fetches
  and listeners start in effects (`tests/prerender.spec.js`).
- **Scoped.** Styles are scoped to `.calcu-client`; `calc.js` adds only
  the `CalcU1600` global.
- **Test hooks.** `.calcu-client[data-ready=true]` once the session's
  start is over; the root element's `calcuShell` is the library's shell
  (`createShell`: `send`, `request` by the session's names, e.g. the
  request `c1600.display-text` (test build only), `ticks`); `.calcu-face[data-model=<model ID>]`
  (`PC-1600`), the shell's `data-calcu` names (`menu-file`,
  `item-<id>`, `control-bar`, `bar-model`, `bar-place-<place>`,
  `settings-dialog`, `notice`, `loading`, `roms-missing`; library
  `shell/ObjectNames.hpp`), helpers in `tests/helpers.js`,
  `.calcu-key[aria-label=<key>]`, `[data-panel=inspector|paper|printer]`
  (`data-empty`; the paper panel's own names are `[data-calcu=paper-owner]`,
  `paper-copy`, `paper-cut`, … of `library/web/components/PaperPanel.jsx`),
  the shell's `name-and-save`, the program flows' dialogs (`machinecode`, `loaded`, `choice`;
  `library/web/components/CodeAddressDialog.jsx`). `pause` and `resume` are the library's run control;
  the title follows the `run-state` topic.
- **Same origin.** The worker and the service worker must come from the
  page's origin.

## Storage

- Settings: `Calc-U-1600.ini` at `/persist/settings/Calc-U-1600/`, in the
  same IDBFS mount as the save folder (the keys of `app/Settings.hpp`, the
  same as Qt6's; the ones the Web has no use for are kept and ignored).
  Nothing is kept in `localStorage`.
- The save folder (`AppPaths` home `/persist`): saved modules, disks, cassettes.
  It is an IDBFS mount with `autoPersist`, so every write, rename and
  delete reaches IndexedDB without help. The embedded client and the app
  on one origin share it.
- **One writing tab.** The worker takes the Web Lock `calcu1600-storage`.
  A tab that doesn't get it reads the storage once, keeps its changes in
  memory and shows a banner and the library's notice (`web.storage`).
- Hidden, the page sends the session `suspend` and the worker stops
  calling it; shown again, `continue`.
- File ▸ Import Media… / Saved Media… reach the save folder through the
  library's media part (`media.import`, `media.export`, `media.delete`; the
  dialog is the library's `CalcuSavedMediaDialog` in `ShellSavedMedia`).

## What the web client leaves out

Things that are only in the Qt app, or that a browser can't do:

- the DAP debugger (the library's `dap/` is not in the Emscripten build);
- serial ports (PC-1600 RS-232C, CE-158 serial: host PTYs);
- the host drive S3: (Host Drive…);
- Machine ▸ Trace and Run Log ▸ (`SharpShellProduct`'s `withTrace`): the page cannot
  reach the trace file and shows no log. The items are the model's (they
  follow the topics `trace` and `log-level` and send their commands), so
  the page would draw them as they are;
- Quit, window size, folder settings.

## Input

- **Pointer.** One key per pointer, so a tablet can hold SHIFT and a
  key with two fingers. Holding the LCD runs at full speed.
- **Keyboard.** `KeyboardEvent.code` / `.key` go to
  the library's `host-key-down` / `host-key-up` (the library's
  `components/hostKeys.js` turns the event into the command's fields and
  keeps the keys held; the product's keyboard map in the
  engine decides). A bare Shift tapped within 400 ms is one screen press
  of SHIFT.
  Auto-repeat is ignored and held keys are released on blur. The web keeps
  no hold of its own: the typing engine holds every key at least 4
  emulated frames and a following press waits for it, so a press and
  release in one frame are still scanned. Faceplate keys are
  `screen-key-down` / `screen-key-up`, a right-click `screen-key-shifted`;
  the wheel over the display is `wheel`, in the full app only: around the
  demo it scrolls the page.
- **Clipboard.** ⌘/Ctrl+C copies the screen (not on the SC61860 models); ⌘/Ctrl+V pastes text (the
  browser's paste event).
- **Drag and drop.** One file, sent as the session's `open` (way `drop`, an
  upload): the session refuses a file over 1 MiB, decides what
  it is, imports a medium first and keeps a file that comes while busy; a
  program file comes back as the topic `program-opened` and runs the
  flow of its kind. Load Program… sends its one file the same way (way
  `dialog`, `program`: a preset refused); Load Preset… sends
  its files the same way (way `dialog`; several are one folder in
  `/uploads`, the preset among them opened).
- **Audio.** The AudioContext starts on the first key or click (a browser
  rule); the session sends the sound at regular speed only,
  and the library's `audio.js` plays it through its AudioWorklet.
- **Keys during an operation** (a preset, a reset, a model switch) are
  dropped, not pressed after it.
