# Third-Party Notices

## Qt6

Calc-U-1600's Qt6 desktop app (`frontends/qt6/`) is built on [Qt6](https://www.qt.io/), (c)
The Qt Company Ltd and other contributors. It uses the Qt Widgets, Qt Multimedia,
Qt Network and Qt Image Formats modules and their transitive dependencies (QtCore, QtGui,
QtDBus, and related platform-integration modules).

Qt6 is used here under the **GNU Lesser General Public License, version 3**
(LGPLv3) -- see [licenses/LGPL-3.0.txt](licenses/LGPL-3.0.txt), which
incorporates the [GNU General Public License, version 3](licenses/GPL-3.0.txt)
by reference. Qt is linked dynamically (as shared frameworks/libraries,
not statically), and unmodified -- no changes are made to Qt's own source.

Complete corresponding source for the exact Qt6 version used in each
release is available free of charge from The Qt Company:

- <https://www.qt.io/download-open-source>
- <https://download.qt.io/official_releases/qt/>

The macOS/Linux/Windows builds published by this project's CI record the
exact Qt version installed for that build in the GitHub Actions run log
(`.github/workflows/calc-u-1600.yml` and its desktop jobs, `qt-desktop.yml`, at
the repository root).

Qt Image Formats reads the faceplate art with
[libwebp](https://chromium.googlesource.com/webm/libwebp), (c) Google Inc.,
BSD 3-clause license. The packages carry it as Qt or the system's packages
supply it, together with the libraries of the module's other formats, among
them [libtiff](https://libtiff.gitlab.io/libtiff/) ((c) Sam Leffler and
Silicon Graphics, Inc., libtiff license).

## Web client (`frontends/web/`)

The web client bundles [React and ReactDOM](https://react.dev/) 18 (MIT
license, (c) Meta Platforms, Inc. and affiliates) from the repository's
`library/web/vendor/`, which `frontends/web/dist/vendor/` ships. That folder also holds ReactDOMServer (MIT, tests
only) and [Babel standalone](https://babeljs.io/) (MIT, (c) Sebastian
McKenzie and contributors), used only at build time to compile the JSX.
The tests use [Playwright](https://playwright.dev/) (Apache License 2.0),
a development dependency that isn't shipped.

## Fixed-width font

The desktop app and the web client carry the
[JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) font, its NL
cut (Regular and Bold), (c) 2020 The JetBrains Mono Project Authors, under
the SIL Open Font License 1.1: the app embeds it and ships the licence as
`licenses/JetBrainsMono-OFL.txt`, the web client serves it from its own
`fonts/` with `fonts/JetBrainsMono-OFL.txt`. Source: the repository's
`vendor/jetbrains-mono/`.

## Other bundled components

See `vendor/sharpdx/` for `libsharpdx`, vendored from the
sibling Sharp-Data-Exchange project (own license terms; not part of
this project's GPLv3 source).

ROM images under `roms/` are third-party copyrighted firmware belonging
to Sharp Corporation. They are **not** covered by this project's GPLv3
license -- see the `LICENSE` file (at the repository root, and beside this file in the packages) for Calc-U-1600's own code, and treat
`roms/` as a separate, unlicensed-by-us inclusion. They are not in this repository:
`roms/fetch_roms.sh` downloads them from the public ROM repositories
`roms/README.md` names.

The faceplate art of the SC61860 models
(`frontends/qt6/resources/faceplates/`) is drawn by the generators in
`sc61860/faceplate/` with the fonts of `tools/faceplate/fonts/` (see the licenses there); the pictures
contain no font files.

The same applies to ROM content bundled inside memory-module definitions
fetched into `roms/` with the dumps — `CE-502B.module.yaml`
(from tinue/PC-1500-ROM, `modules/`), Sharp's CE-502B Statistics module,
from Jeff Birt's dump (https://github.com/Jeff-Birt/PC-1500_ROM_Modules),
and `CE-157.module.yaml` (same place), Sharp's CE-157 kana module,
dumped by PockEmul (https://pockemul.com) and used with permission.

`examples/pc1600/dwx/files/dwx.bin`, also on the RAM card
`CE-1601M - Progs.module.yaml` next to it, is the PC-1600 DiskWorks 27.5.0 program by
Christian Becker -- see
[github.com/hzprky/DiskWorks](https://github.com/hzprky/DiskWorks) and
`examples/pc1600/dwx/DiskWorks.pc1600`. Required Notice: Copyright (c) 1992-2026
Christian Becker. Its license is the
[PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). `examples/pc1600/machine-code/CALCULAT.BIN` is
CalCula, a PC-1600 RPN calculator by the same author (KiKiSoft, 1993) --
see `examples/pc1600/machine-code/Calculat.pc1600`. Both are bundled with the
author's permission; not covered by this project's GPLv3 license.

`examples/pc1500/setup/util_15.bas`, `utilrm_15.bas`, `utilrm_20.bas`, and the
`firmware_bootstrap_util*.pc1500a` presets that load them are CE-163F
firmware-flashing utilities from [Soigeneris](https://www.soigeneris.com/sharp-pc-1500-memory-modules).
Bundled with permission; not covered by this project's GPLv3 license.

## Acknowledgments

**Jeff Birt** dumped the PC-1500 system ROMs (A01, A03, A04), the CE-158
ROM and the CE-502B module, and wrote the annotated
[PC-1500 ROM disassembly](https://github.com/Jeff-Birt/Sharp_PC-1500_ROM_Disassembly)
(for TASM). Its routine names are used throughout the PC-1500 docs, among
them [09-keyword-modules.md](help/09-keyword-modules.md).
`roms/README.md` lists which dumps come from him.

**[PockEmul](https://pockemul.com)** dumped the ROM of the CE-157 kana module and
allowed its use here. The ROM's code is Sharp's.

**Paul Chambre**'s analysis of how a PC-1500 ROM module adds BASIC keywords
was the starting point for [09-keyword-modules.md](help/09-keyword-modules.md)
and the RENUM template. The calling convention for keyword *functions*
there comes from that analysis and isn't checked against the ROM.

**MEP rev3, (c) spellbound, 2024.** The host-directory drive (**File ▸
Host Drive…**) is based on the MEP rev3 (Modular Extension Platform)
with its USB memory-stick application, a 60-pin bus module for the
PC-1600. The MEP provided:

- the idea of offering external storage as the PC-1600 file device `S3:`
  (alias `Y:`), through a ROM module in page-1 bank 7 with a controller
  behind I/O port 90H;
- the BASIC statements `CDIR` and `LDIR`, with the same keyword tokens, so
  tokenized programs run on both;
- the machine-code entry points CDIR (`&4020`), DIRMODE (`&4023`) and
  FILEMODE (`&4026`) in bank 7, and the CDIR prompt at `&FB10`, so software
  written for the MEP, such as FILEX, runs unchanged.

Calc-U-1600's driver ROM, its protocol to the host and the host side are
its own work, and no MEP code is included. The MEP rev3 manual served as
the reference for the public interface.

**superRAM r4, (c) spellbound, 2026.** The bundled module **superRAM r4**
(`frontends/qt6/resources/cards/superRAMr4.module.yaml`) emulates
spellbound's 1 MB RAM module for PC-1600 Slot 2. The module definition
is Calc-U-1600's own; the module, its manuals and its initialisation
program SRAMINIT.BIN are spellbound's and are not included. SRAMINIT.BIN
comes with the module.

**Automated tests, with spellbound.** Calc-U-SDK's test kit
`calcu-testkit` (`python/`, guide `docs/testkit/manual.md`) was
developed together with spellbound. Its run report is spellbound's, fitted
to the driver, and the guide's example tests are adapted from spellbound's
superRAM r4 regression suite.
