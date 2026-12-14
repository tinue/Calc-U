# Third-Party Notices

## Qt6

Calc-U-1403's Qt6 desktop app is built on [Qt6](https://www.qt.io/), (c) The
Qt Company Ltd and other contributors, through the repository's Qt6 component
set (`library/qt6/`): the Qt Widgets, Qt Multimedia and Qt Network modules
and their transitive dependencies (QtCore, QtGui, QtDBus, and related
platform-integration modules).

Qt6 is used here under the **GNU Lesser General Public License, version 3**
(LGPLv3) -- see [licenses/LGPL-3.0.txt](licenses/LGPL-3.0.txt), which
incorporates the [GNU General Public License, version 3](licenses/GPL-3.0.txt)
by reference. Qt is linked dynamically (as shared frameworks/libraries, not
statically), and unmodified -- no changes are made to Qt's own source.

Complete corresponding source for the exact Qt6 version used in each release
is available free of charge from The Qt Company:

- <https://www.qt.io/download-open-source>
- <https://download.qt.io/official_releases/qt/>

The macOS/Linux/Windows builds published by this project's CI record the
exact Qt version installed for that build in the GitHub Actions run log
(`.github/workflows/calc-u-1403.yml` and its desktop jobs, `qt-desktop.yml`, at
the repository root).

## Web client

The web client bundles [React and ReactDOM](https://react.dev/) 18 (MIT
license, (c) Meta Platforms, Inc. and affiliates) from the repository's
`library/web/vendor/`. That folder also holds ReactDOMServer (MIT, tests only)
and [Babel standalone](https://babeljs.io/) (MIT, (c) Sebastian McKenzie and
contributors), used only at build time to compile the JSX. The tests use
[Playwright](https://playwright.dev/) (Apache License 2.0), a development
dependency that isn't shipped.

## Fixed-width font

The desktop app and the web client carry the
[JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) font, its NL
cut (Regular and Bold), (c) 2020 The JetBrains Mono Project Authors, under
the SIL Open Font License 1.1: the app embeds it and ships the licence as
`licenses/JetBrainsMono-OFL.txt`, the web client serves it from its own
`fonts/` with `fonts/JetBrainsMono-OFL.txt`. Source: the repository's
`vendor/jetbrains-mono/`.

## ROM images

The ROM images under `roms/` are third-party copyrighted firmware belonging to
Sharp Corporation. They are **not** covered by this project's GPLv3 license --
see the `LICENSE` file (at the repository root, and beside this file in the
packages) for Calc-U-1403's own code, and treat `roms/` as a separate,
unlicensed-by-us inclusion. They are not in this repository: `roms/fetch_roms.sh`
downloads them from the public ROM repository
[tinue/PC-1403-ROM](https://github.com/tinue/PC-1403-ROM): the PC-1403H's CPU
mask ROM and its four banks, dumped from our own machine (`dumps/pc1403h/`),
and the CPU and BASIC ROMs of the PC-1401 (`dumps/pc1401/`) and the PC-1421
(`dumps/pc1421/`); their origin is in `roms/README.md`.

## Fonts of the faceplate

The faceplate art (`faceplate/*.png`) is drawn by `faceplate/build_svg.py`
with the fonts of `tools/faceplate/fonts/` (see the licenses there); the
pictures contain no font files.

## Other bundled components

See the repository's `vendor/sharpdx/` for `libsharpdx`, vendored from the
sibling Sharp-Data-Exchange project (own license terms; not part of
this project's GPLv3 source).
