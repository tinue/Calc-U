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

## faceplate/: the kit of the faceplate generators

The fonts, the SVG helpers and the rendering the products' faceplate
generators share (`tools/faceplate/README.md`). Each product's
`products/<product>/faceplate/build.sh` writes its faceplate images and key
table; the outputs are committed.

## run_tests.sh: a product's Frequent tests

```sh
tools/run_tests.sh calc-u-59           # every Frequent CTest entry of the product
tools/run_tests.sh calc-u-1600 ce158   # the TESTs whose name contains ce158, in each runner program
```

Builds the product's runner programs (and `calcu`) in the repository's
`build/tests` tree, configured the first time as Debug without the Qt apps
(the cores and the test programs at `-O1`), and runs them from the product
directory. The product is `calc-u-59` or `59`, `calc-u-1600` or `1600`,
`calc-u-1403` or `1403` (the tree is configured with Calc-U-1403 on).

## install_vscode_extension.sh, package_vscode_extension.py: the VS Code extensions

```sh
tools/install_vscode_extension.sh products/calc-u-1600/vscode/calcu1600-debug   # package and install
tools/install_vscode_extension.sh products/calc-u-1403/vscode/calcu1403-debug
python3 tools/package_vscode_extension.py <extension folder> <file>.vsix        # package only
```

Each product's VS Code debugger extension (`products/<product>/vscode/`)
is plain JS without dependencies; what the extensions share (the debugger
glue, `calcuDebug.js`, and *Create Debug Project…*, `scaffold.js`) is in
`tools/vscode/`, and each extension's `extension.js` gives only what is its
own (machines, assemblers, commands, project templates).
`package_vscode_extension.py` zips the extension's folder and
`tools/vscode/` as one `.vsix` with the standard library alone, so packaging needs
no Node; `install_vscode_extension.sh` packages into a temporary folder
and installs with `code --install-extension`, as VS Code ignores extension
folders copied or symlinked into `~/.vscode/extensions`.

## fetch_roms_common.sh: the ROM download the products share

`products/<product>/roms/fetch_roms.sh` fetches a product's ROM files: it
is the product's fetch list (each file's name, md5 and source, and the
environment variable that overrides a source repository's base URL) and
sources `tools/fetch_roms_common.sh`, which downloads, joins the parts of
a file kept upstream per bank, checks the md5 and skips a file that is
already there.

## download_common.sh: every download, with retries

`download URL DEST [SHA256]` is the one download of the scripts that fetch
what the repository does not hold (the ROMs, libsharpdx, the AppImage tools
in `qt-desktop.yml`): curl retries what a server or CDN refuses for a
moment, and DEST appears only whole and, given SHA256, checked. A CI step
cannot be restarted on its own, so a download never gets a single try.

## run_qt.sh: a product's Qt6 app, built and started

```sh
tools/run_qt.sh 59 [file.ti59]   # build build/app-59 (only that product on) and start the app
tools/run_qt.sh 1600 --build     # build only
tools/run_qt.sh 1403 --app-dir   # print the directory holding the built app
tools/run_qt.sh 59 --clean --build  # rebuild from scratch (every warning again)
```

The local development build (Release, Ninja; configured the first time
only), the app's target alone: the tests are built in their own trees.
On macOS the `.app` is started through `open`, else the binary;
arguments after the product go to the app. `--clean` (right after the
product) cleans the tree first, so every source of the app compiles again
and shows its warnings. Before building it fetches what a clone does not
hold, skipping what is already there: the product's ROMs
(`roms/fetch_roms.sh`) and, off macOS, libsharpdx for Calc-U-1600 and
Calc-U-1403 (`tools/sharpdx/fetch.sh`). Calc-U-1600's
`tools/make_screenshots.sh` builds through it.

## sharpdx/: libsharpdx, vendored

```sh
tools/sharpdx/fetch.sh               # off macOS: the release's library and header into vendor/sharpdx/
tools/sharpdx/refresh.sh             # macOS: build the committed libraries from the tag in vendor/sharpdx/TAG
```

libsharpdx (Sharp-Data-Exchange) gives the program loaders of Calc-U-1600
and Calc-U-1403 their file formats and tokenizer (`vendor/sharpdx/README.md`).
`refresh.sh` builds the macOS and WebAssembly libraries that are committed;
`fetch.sh` downloads the Linux or Windows library of the same release,
which is not committed.

## check_toolchain_versions.sh: one version of each pinned toolchain

```sh
tools/check_toolchain_versions.sh   # exit 1 and the list of places when they differ
```

Checks that the pinned toolchains have one version everywhere:
Playwright in every `package-lock.json` (the Web frontends of Calc-U-59,
Calc-U-1600 and Calc-U-1403, `library/web/`), the Playwright container of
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
`SharpChrome`, `Chrome1403`) and the library's `shell/Chrome`, and every GUI reads them:
the script fails on a colour literal in a frontend's code or the library's
component sets, but where the folder's allow-list says why. CTests
`LibraryChromeColours`, `CalcU59ChromeColours`, `CalcU1600ChromeColours`,
`CalcU1403ChromeColours` (Frequent).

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
