# Calc-U-1600 faceplates (PC-1500 / PC-1500A / PC-1600 / PC-1600K)

`build.sh` regenerates, from the generators in this folder and the kit in
`tools/faceplate/`:

| Output | |
|---|---|
| `frontends/qt6/resources/faceplates/pc1500.webp`, `pc1500A.webp`, `pc1500d.webp`, `pc1501.webp` | the PC-1500, PC-1500A, PC-1500D and PC-1501 faceplates (4000 x 1760), LCD off |
| `frontends/qt6/resources/faceplates/pc1500-segments.webp` | the indicators of these four, all lit on a clear ground (`--segments-art`); a GUI cuts a lit one's box (`app/LcdLayout.cpp`) out of it |
| `frontends/qt6/resources/faceplates/pc1600.webp` | the PC-1600 faceplate (4000 x 1777), LCD off |
| `frontends/qt6/resources/faceplates/pc1600-segments.webp` | the PC-1600's indicators, likewise |
| `frontends/qt6/resources/faceplates/pc1600K.webp` | the PC-1600K faceplate (4000 x 1777), LCD off; no app shows it, so it is git-ignored |
| `app/KeyLayout/PC1500KeyLayout.cpp`, `PC1600KeyLayout.cpp` | the key rectangles (`keys.py`; the PC-1500A, PC-1500D and PC-1501 share the PC-1500's, the PC-1600K the PC-1600's) |

The Qt and Web frontends both take the images from `frontends/qt6/resources/faceplates/`.

| File | |
|---|---|
| `build_svg_1500.py` | the PC-1500 / PC-1500A (`--model 1500|1500a`), the PC-1500D and PC-1501 (`1500d`, `1501`); also the Japanese PC-1500 (`1500j`), which no app shows |
| `build_svg_1600.py` | the PC-1600 / PC-1600K (`--model 1600|1600k`); shares keys, filters and legend placement with the 1500 |
| `keys.py` | writes the key tables from the faceplate SVGs: the product's tables and SVG ids for the kit's `tools/faceplate/keys.py` |

The other generators here draw machines no frontend shows, so `build.sh` does not write their pictures. They are built on the
kit's `platekit.py`, one file per body; `tools/genfaceplate list` names the models, each generator's header says what was measured
and where. `docs/developer/Faceplate-Guesses.md` lists what is guessed.

| File | |
|---|---|
| `build_svg_1211.py`, `build_svg_5100.py`, `build_svg_5103.py` | the PC-1210 to 1212, and the EL-5100 calculators |
| `build_svg_1200.py` | the PC-1200, 1201, 1300 and 1300S |
| `build_svg_1246.py`, `build_svg_1248.py` | the PC-1246, 1247 and 1270; the PC-1246S, 1248, 1246DB, 1248DB, 1140 and 1150 |
| `build_svg_1100.py` | the PC-1100, EL-6300 and PA-500 |
| `build_svg_e500.py` | the PC-E500 family with the PC-1480U, 1490U, 1490UII and U6000 |
| `build_svg_g800.py`, `build_svg_g850.py` | the PC-E200, E220 and G801 to G830S; the PC-G850 family |

Colours, key caps and printed details follow 600 dpi scans of a PC-1500, a
PC-1500A and a PC-1600 (not included); the PC-1600K's Japanese print follows
three photos of one (not included). The brushed aluminium takes about 3 MB as
PNG, so `tools/faceplate/webp.sh` writes the faceplates as lossy WebP (~0.35 MB).

A preview with a lit LCD:

```sh
uv run faceplate/build_svg_1500.py --text 'PC-1500' --cursor 7 --segments DE,G,RUN,BATT -o /tmp/preview.svg
uv run faceplate/build_svg_1600.py --text 'PC-1600' --text '>' --cursor 1,1 --segments RUN,BATT -o /tmp/preview.svg
```

Options: `--model 1500|1500a` (`build_svg_1500.py`), `--model 1600|1600k` (`build_svg_1600.py`), `--text`, `--cursor`,
`--segments`, `--keep-svg`, `--no-png`, `-o` (required; the PNG and
`<name>-layout.json` go next to it).

Each generator's header lists the layers of its SVG and what the key rectangles are.
