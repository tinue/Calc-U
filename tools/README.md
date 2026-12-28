# tools/

Tools of the source repository that belong to no one product. Each
product's own tools are in `products/<product>/tools/`.

## help: the help tool

`tools/help` checks a product's help and builds its help asset
(`docs/formats/help.md`). Python 3, standard library only; no install.

```sh
tools/help check calc-u-1600                 # the checks, no asset
tools/help build calc-u-1600                 # the checks, then build/help/Calc-U-1600-help.zip
tools/help check calc-u-59                   # Calc-U-59's help
tools/help build 59 --version 3.0.0 --out /tmp/help
```

The product is named by its name or short form, any case (`Calc-U-1600`,
`1600`, `Calc-U-59`, `59`). Each product's CTest entries
`<Product>HelpCheck` and `<Product>HelpBuild` run them in Frequent. The help's sources:

- `library/help/`: the shared parts, one file per chapter that has one;
  `help.yaml` lists the ten chapters, their parts and their shared
  files, the tool's one list of them;
  `anchor_cases.txt` the headings and anchors by GitHub's rule.
- `products/<product>/help/`: the product parts; `help.yaml` lists them per
  chapter, with the product's name, its version source (`version-from:`,
  read as ReleaseIt reads it: any of its presets `xcode`, `cmake`,
  `cargo`, `regex`) and `names:`, the words no shared part may
  use; `images/` the pictures; `downloads/` files the text offers;
  `settings-keys.txt` the settings keys the product declares (written by
  a product test).

A failure names the file and the line; the exit status is 0 without
failures, 1 with, 2 for a usage error. The checks: the ten chapters with
their parts; every relative link, anchor and picture leads somewhere;
every help file is in a manifest and every picture used; no shared part
names a product word or has a picture (Mermaid is fine); no help file
names a source path or a milestone (`M-<n>`); every settings key is
described in chapter 8; `chapter:<n>` links (a shared part's way to the product's part
of chapter n) resolve. The words the glossary lists under "Avoid" are
warnings (`--quiet-warnings` counts them only).

The asset holds `toc.json` (the product, the version, the chapters and
their files, each marked shared or not), `shared/`, `product/` with its
pictures and downloads; links are rewritten to their places in the zip,
and two builds of one tree give the same bytes.

Tests: `tools/helptool/tests/` (`python3 -m unittest discover -s
helptool/tests -t .` in `tools/`; CTest `LibraryHelpTool`), on the fixture
help tree `tools/helptool/tests/fixtures/good/`.

## genfaceplate: draw a faceplate

`tools/genfaceplate` is the entry point of every product's faceplate generators. It finds them by itself
(`products/**/faceplate/build_svg*.py`) and asks each for its models. Agents: read `tools/genfaceplate.md` before drawing or
changing a faceplate.

```sh
tools/genfaceplate list                                   # every model; `list 1360` those matching a word
tools/genfaceplate generate --model PC-1403H              # build/faceplates/1403h.webp, as the emulators show it
tools/genfaceplate generate --model 1450,1460 --format svg,png -o /tmp/faceplates
tools/genfaceplate generate --all
tools/genfaceplate generate --model 1450 --lit --segments DE,G,RUN   # the model's name on the display
tools/genfaceplate generate --model 1450 --switch power=off
tools/genfaceplate generate --model 1450 --real           # 1450-real.webp: SHARP POCKET COMPUTER PC-1450 instead of Calc-U-1450
tools/genfaceplate options --model 1450                   # what the model's generator takes
```

Formats: `svg`, `png`, `webp` (the default) and `layout`, the JSON of the keys, the LCD, the indicators and the
switches; `all` for the four. `--real` prints the maker's
name and the machine's as on the machine (`tools/faceplate/realname.py`): for looking at and comparing, never for the frontends;
the TI-58 and TI-59 faceplates have no name to replace. Options it does not know go to the generator. It needs `uv`; `png` and `webp` need Google Chrome,
`webp` also `cwebp`. It never writes the frontends' pictures: that is each product's `faceplate/build.sh`.

## faceplate/: the kit of the faceplate generators

The fonts, the SVG helpers and the rendering the products' faceplate
generators share (`tools/faceplate/README.md`). Each product's
`products/<product>/faceplate/build.sh` writes its faceplate images and key
table; the outputs are committed.

## run_tests.sh: a product's Frequent tests

```sh
tools/run_tests.sh calc-u-59           # every Frequent CTest entry of the product
tools/run_tests.sh calc-u-1600 ce158   # the TESTs whose name contains ce158, in each runner program
tools/run_tests.sh calc-u-59 --group longer   # the runner programs' Longer TESTs
```

Builds the product's runner programs (and `calcu`) in the repository's
`build/tests` tree, configured the first time as Debug without the Qt apps
(the cores and the test programs at `-O1`), and runs them from the product
directory. The product is `calc-u-59` or `59`, `calc-u-1600` or `1600`.

## fetch_roms_common.sh: the ROM download the products share

`products/<product>/roms/fetch_roms.sh` fetches a product's ROM files: it
is the product's fetch list (each file's name, md5 and source, and the
environment variable that overrides a source repository's base URL) and
sources `tools/fetch_roms_common.sh`, which downloads, joins the parts of
a file kept upstream per bank, checks the md5 and skips a file that is
already there. `ROMS_DIR=<absolute path>` puts the files into another folder:
CI's `fetch` job (`.github/workflows/fetch.yml`) downloads them once there, and
the other jobs take them from it.

## download_common.sh: every download, with retries

`download URL DEST [SHA256]` is the one download of the scripts that fetch
what the repository does not hold (the ROMs, libsharpdx, the AppImage tools
in `qt-desktop.yml`): curl retries what a server or CDN refuses for a
moment, with growing pauses of about two minutes in all, and DEST appears only whole and, given SHA256, checked. A CI step
cannot be restarted on its own, so a download never gets a single try.
`download_asset OWNER/REPO ID DEST [SHA256]` is the same for an asset of a
GitHub release, by its ID; it sends `GITHUB_TOKEN` if set.

## run_qt.sh: a product's Qt6 app, built and started

```sh
tools/run_qt.sh 59 [file.ti59]   # build build/app-59 (only that product on) and start the app
tools/run_qt.sh 1600 --build     # build only
tools/run_qt.sh 1600 --app-dir   # print the directory holding the built app
tools/run_qt.sh 59 --clean --build  # rebuild from scratch (every warning again)
tools/run_qt.sh 1600 --local --build  # with the local libsharpdx (sharpdx/, below), in build/local-1600
```

The local development build (Release, Ninja; configured the first time
only), the app's target alone: the tests are built in their own trees.
On macOS the `.app` is started through `open`, else the binary;
arguments after the product go to the app. `--clean` (right after the
product) cleans the tree first, so every source of the app compiles again
and shows its warnings. Before building it fetches what a clone does not
hold, skipping what is already there: the product's ROMs
(`roms/fetch_roms.sh`) and, off macOS, libsharpdx for Calc-U-1600
(`tools/sharpdx/fetch.sh`). Calc-U-1600's
`tools/make_screenshots.sh` builds through it.

## sharpdx/: libsharpdx, vendored

```sh
tools/sharpdx/fetch.sh               # off macOS: the release's library and header into vendor/sharpdx/
tools/sharpdx/fetch.sh --download    # only every platform's archive into build/fetched/sharpdx/, where fetch.sh looks first (CI)
tools/sharpdx/refresh.sh             # macOS: build the committed libraries from the commit in vendor/sharpdx/COMMIT
tools/sharpdx/refresh.sh --local <Sharp-Data-Exchange> [--wasm]  # the checkout as it is, into build/sharpdx-local/
tools/sharpdx/pin.sh <tag> <commit> [<from>]  # refresh.sh for another release, its archives checked
```

libsharpdx (Sharp-Data-Exchange) gives the program loaders of Calc-U-1600
their file formats, tokenizer and assembler, the debuggers
their disassembler (`vendor/sharpdx/README.md`).
`refresh.sh` builds the macOS and WebAssembly libraries that are committed;
`fetch.sh` downloads the Linux or Windows library of the same release,
which is not committed. `pin.sh` is what `release pin sharpdx` runs (its
`release.yaml`); `refresh.sh --local` with `run_qt.sh --local`
is the local build, never for a release (`release train --local`).

## dap_smoke.py: the DAP smoke test

```sh
uv run tools/dap_smoke.py --product c1600 --app <the app's program>   # or --harness <calcu>, or a running server's --port
```

Drives a product's DAP server (`docs/DAP.md`) as VS Code does, then the
product's scenarios (Calc-U-1600's `tools/dap_scenarios.py` for `c1600`,
`sc61860/tools/dap_scenarios.py` for its alias `c1403`); `dap_client.py` is their DAP client. With
`--app` only the scenarios of `APP_SCENARIOS` run: the app's own part, its
socket and its clock. Python 3, standard library only. CTests `CalcU1600DapSmoke`, `CalcU1600DapSmokeQt`,
`CalcU1600Sc61860DapSmoke`, `CalcU1600Sc61860DapSmokeQt` (Longer).

## check_toolchain_versions.sh: one version of each pinned toolchain

```sh
tools/check_toolchain_versions.sh   # exit 1 and the list of places when they differ
```

Checks that the pinned toolchains have one version everywhere:
Playwright in every `package-lock.json` (the Web frontends of Calc-U-59
and Calc-U-1600, `library/web/`), the Playwright container of
every product workflow's `web` job and the local CI's web image
(`ci/linux/Containerfile`), since the container's browsers belong to one
Playwright release; Emscripten in every `web` job's setup-emsdk, the local
CI's `EMSDK_VERSION` and the release `libsharpdx-wasm.a` was built with
(its README, `docs/Building.md`); Node's major version in every `web` job's
setup-node and the local CI's `NODE_VERSION`. Reads files only. CTest
`LibraryToolchainVersions` (Frequent; not on Windows).

## check_chrome_colours.sh: no colour literal in a frontend

```sh
tools/check_chrome_colours.sh <product folder | library folder>
```

The chrome's colours live in the product's `app/` (`TIChrome`,
`SharpChrome`) and the library's `shell/Chrome`, and every GUI reads them:
the script fails on a colour literal in a frontend's code or the library's
component sets, but where the folder's allow-list says why. CTests
`LibraryChromeColours`, `CalcU59ChromeColours`, `CalcU1600ChromeColours`
(Frequent).

## build-id.cmake: the build ID, the package and the build time

```sh
cmake -DPRODUCT=<product directory> -P tools/build-id.cmake   # prints the ID
```

The ID that About and the Settings' version line show after the version
(`<hash>`, `pre-<hash>`, `-dirty`; docs/Process.md, "What a build shows").
The builds call it with `HEADER` (`APP_BUILD_ID`, `APP_PACKAGE`: DMG,
AppImage, Windows installer, else self-built) and `TIME_SOURCE` (the
build's time in UTC, `calcuAppBuildTime()`), which About's Support
Information shows.
