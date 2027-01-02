# Third-Party Notices

## Qt6

Calc-U-59's Qt6 desktop app (`frontends/qt6/`, the macOS, Windows and Linux builds) is built on
[Qt6](https://www.qt.io/), (c) The Qt Company Ltd and other contributors. It
uses the Qt Widgets module and its dependencies (QtCore, QtGui and the
platform-integration plugins).

Qt6 is used under the **GNU Lesser General Public License, version 3**
(LGPLv3) — see [licenses/LGPL-3.0.txt](licenses/LGPL-3.0.txt), which
incorporates the [GNU General Public License, version 3](licenses/GPL-3.0.txt)
by reference. Qt is linked dynamically (shared libraries) and unmodified.

Complete corresponding source for the Qt6 version used in each release is
available free of charge from The Qt Company:

- <https://www.qt.io/download-open-source>
- <https://download.qt.io/official_releases/qt/>

The builds published by this project's CI record the exact Qt version in the
GitHub Actions run log (`.github/workflows/calc-u-59.yml` and its desktop jobs,
`qt-desktop.yml`, at the repository root).

The Swift app for iPhone and iPad does not use Qt.

## Web client

The web client (`frontends/web/`, released as `Calc-U-59-web.zip`) includes:

- [React](https://react.dev/) 18.3.1 (`react`, `react-dom`), (c) Facebook,
  Inc. and its affiliates, under the MIT license (notice kept in
  `vendor/react*.min.js`).
- The [Archivo](https://github.com/Omnibus-Type/Archivo) font, (c) 2020 The
  Archivo Project Authors, under the SIL Open Font License 1.1
  (`fonts/Archivo-OFL.txt`).

## Cue card font

Every app carries "Calc-U 59 Card", the font of the cue cards, made from
[Archivo](https://github.com/Omnibus-Type/Archivo), (c) 2020 The Archivo
Project Authors, and [Inter](https://github.com/rsms/inter), (c) 2016 The
Inter Project Authors, both under the SIL Open Font License 1.1, as is the
font itself. The licence ships with it as `CalcU59Card-OFL.txt`.

## Fixed-width font

The desktop app (Qt6) and the web client carry the
[JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) font, its NL
cut (Regular and Bold), (c) 2020 The JetBrains Mono Project Authors, under
the SIL Open Font License 1.1: the app embeds it and ships the licence as
`licenses/JetBrainsMono-OFL.txt`, the web client serves it from its own
`fonts/` with `fonts/JetBrainsMono-OFL.txt`. Source: the repository's
`vendor/jetbrains-mono/`.

## ROM images

The ROM images under `roms/` are firmware written by Texas Instruments. The
TI-58 and TI-59 ROMs were published in 1977, apparently without a copyright
notice, and are probably in the public domain in the United States. The status
of the TI-58C and module ROMs is less certain, and the status of all of them
may differ in other countries. This project claims no rights in them. They are **not** covered by this project's GPLv3
license — see the `LICENSE` file (at the repository root, and beside this file in the packages) for Calc-U-59's own code, and treat
`roms/` as a separate, unlicensed-by-us inclusion.
