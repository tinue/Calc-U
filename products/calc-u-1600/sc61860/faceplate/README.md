# The SC61860 models' faceplates (PC-1401 / PC-1402 / PC-1403 / PC-1403H / PC-1421 / PC-1360 / PC-1350 / PC-1261 / PC-1475)

`pc1401.webp`, `pc1402.webp`, `pc1403.webp`, `pc1403h.webp`, `pc1421.webp`: the faceplates
(2576 x 1150), LCD off, written by `build.sh` from `build_svg.py` and the kit
in `tools/faceplate/` into the product's `frontends/qt6/resources/faceplates/`,
which the frontends (Qt and Web) take. The five models share the panel; their differences are
listed in `MODELS`.

| Output | |
|---|---|
| `pc1401.webp` … `pc1403h.webp`, `pc1421.webp`, `pc1460.webp`, `pc1360.webp`, `pc1350.webp`, `pc1350jp.webp`, `pc1261.webp` | the faceplates, POWER at ON, the PC-1261's slide switch at RUN |
| `pc1403h-power-off.webp`, `pc1401-power-off.webp` | the POWER switch at OFF of each layout group (the PC-1403H and the PC-1403; the PC-1401 and the PC-1402): its frame (88 x 96 at 113, 246) cut out of a render with `--power off` (`overlay.py`, which stops if the two renders differ outside the frame), so that it covers the faceplate's switch pixel for pixel; `build.sh` stops if the group's other model's cut differs |
| `pc1403-segments.webp`, `pc1401-segments.webp`, `pc1421-segments.webp`, `pc1460-segments.webp`, `pc1360-segments.webp`, `pc1350-segments.webp`, `pc1350jp-segments.webp`, `pc1261-segments.webp` | each glass's segments' art: every indicator lit on a clear ground, the LCD rectangle at 3 px to a unit (`--segments-art`); a GUI cuts a lit indicator's box out of it |
| `app/Faceplate1403Layout.cpp` | one layout table per group and one each for the PC-1421, the PC-1460 (`build_svg_1450.py`, whose layout is the kit's), the PC-1360, the PC-1350, the PC-1350J and the PC-1261 (`keys.py`, which stops if a group's models differ in more than their print): image size, key wells by the core's key ids, the LCD rectangle and dot grid, the indicator boxes by the core's indicator names with their captions, the segments' art, the POWER switch (the core's control `power`, drawn ON, its overlay at OFF), the lit-LCD palette |

The faceplates are lossy WebP, the overlays and the segments' art lossless
(`tools/faceplate/webp.sh`). `build.sh` writes all of them; run it after changing the generator and commit
the outputs. `keys.py --check` (the CTest `CalcU1600Sc61860FaceplateKeys`) compares
the table with the generator without rendering.

## The other models

These generators draw machines no frontend shows, but for the PC-1460: only its pictures are written by `build.sh` and its
table by `keys.py`. They
are built on `tools/faceplate/platekit.py`; `tools/genfaceplate list` names the models, each generator's header says what was
measured and where. `docs/developer/Faceplate-Guesses.md` of the product lists what is guessed.

| File | |
|---|---|
| `build_svg.py` | beside the five models above the EL-5500, 5500II, 5500III and 5510 |
| `build_svg_1250.py`, `build_svg_1252.py` | the PC-1245, 1250, 1250A, 1251, 1251H and 1255; the run-time models PC-1252 to 1253H |
| `build_svg_1261.py` | beside the PC-1261 the PC-1260, 1262 and the Japanese PC-1260 and 1261 |
| `build_svg_1280.py` | the clamshells PC-1280 and 1285 |
| `build_svg_1360.py`, `build_svg_1365.py` | beside the PC-1360 and 1350 the Japanese PC-1360 and the PC-1360K; the PC-1365 and 1365K |
| `build_svg_1430.py`, `build_svg_1440.py` | the school models PC-1404G to 1417G, 1430, 1431, 1440 and 1445, and the EL-5400 |
| `build_svg_1450.py` | beside the PC-1460 the PC-1425, 1450 and the EL-5520 |
| `build_svg_1475.py` | beside the PC-1475 the Japanese one and the PC-1470U |
| `build_svg_2500.py` | the PC-2500 and 2500S |

## Geometry

The geometry is measured on a photo of a PC-1403H scaled to 2576 px width.
Each generation has its glass (`GLASSES`), measured on close-ups of the glass,
each tied to the dot grid seen in it (PC-1403-Ref `PC-140x/PC-140x-Display.md`,
glass geometry): the PC-1403H's 24 cells (the PC-1403's are the same) a cell
every 5.78 dot pitches, the print's parallax taken out; the PC-1401's 16 cells
(the PC-1402's are the same; the PC-1421 shares its dots and has a top row, bars and captions of its own, from the figure in its manual) every 6.35. Dots fill
their pitch but for thin gaps; the indicators' and captions' ink boxes, the
bars, the ticks, the bracket into the BASIC box are the glass's. Each glass has
its own ink and unlit hue: the PC-1401's unlit dots and indicators a faint
blue, the PC-1403H's not seen at all.

The indicators' letters are TeX Gyre Heros bold, each word's letters set the
glass's letter gap apart and scaled to fill the word's measured box; DE, G and
RAD are set as the one word they make lit together (DEGRAD, GRAD). The
parentheses are thin arcs, 小 its strokes, カナ Noto Sans JP. The indicator
boxes carry the names of the core's indicators (`Sc61860Lcd`): `(` and `)` are
two boxes lit by one indicator.

## Preview

A preview with a lit LCD:

```sh
uv run faceplate/build_svg.py --model 1403h --text 'PC-1403H' --cursor 8 --segments model -o /tmp/preview.svg
```

Options: `--model 1401|1402|1403|1403h|1421`, `--text`, `--cursor`, `--segments`
(indicator names, e.g. `SML,DE,G,PRO`; `all`; `model`: a typical set of the model), `--power on|off`, `--keep-svg`,
`--no-png`, `-o` (required; the PNG and `<name>-layout.json` go next to it).
The lit LCD's colours (the `LCD_*` constants) are the palette of the table.

The layers of the SVG are listed in the header of `build_svg.py`.

## PC-1360

`pc1360.webp` (2592 x 1048), LCD off, and `pc1360-power-off.webp`, written by `build.sh` from
`build_svg_1360.py` (its own generator: the PC-1360 shares nothing of the panel above); `keys.py` writes its
table beside the groups'. Its geometry is measured on a flat scan of a PC-1360, its dot grid
(150 x 32 square dots) and the indicators left of it tied to the glass on photos of lit displays: RUN and
PRO measured, SML, SHIFT and DEF placed from the operation manual's display figure. The glass shows no
DEG, RAD or GRAD. Its layout lists both SHIFT wells under the core's key `shift`, its LCD one cell of
150 x 32 dots, and the POWER switch's frame in whole pixels around the drawn one, so that its overlay fits.

```sh
uv run faceplate/build_svg_1360.py --text 'PC-1360|>' --cursor 1,1 --segments RUN -o /tmp/preview.svg
```

## PC-1350

`pc1350.webp` and `pc1350jp.webp` (the Japanese model), written by `build.sh` from the PC-1360's generator
(`--model 1350|1350jp`): both have its key wells and its glass, checked on photos rectified on the key wells
(a scan of the export model, a photo of the Japanese one) and on a photo of a lit display. `MODELS` holds what
is their own: the colours, the bezel with its silver ends, the tinted area and its white rules, the Japanese
print. The core's KANA is on the Japanese glass; its place between PRO and SML follows from the gap in the
manual's display figure, no photo shows it. RSV and PRINT are on neither glass.

Each has its own layout table (`pc1350`, `pc1350j`), switch overlay (around the switch it holds the panel, whose
colour differs) and segments' art. The Japanese model is the PC-1350J of the apps.

```sh
uv run faceplate/build_svg_1360.py --model 1350jp --text 'PC-1350|>' --segments RUN,KANA -o /tmp/preview.svg
```

## PC-1261

`build_svg_1261.py`, its own generator, draws the faceplate (2592 x 1368), the segments' art (`--segments-art`) and
the slide switch in each position (`--switch run|pro|rsv|off`; `overlay.py` cuts the others out of the frame,
110 x 208 at 2374, 156). `build.sh` writes `pc1261.webp` with the switch at RUN, an overlay for each other
position and `pc1261-segments.webp`, `keys.py` the table `pc1261`: two lines of character cells (`lines`,
`lineStride`) and a switch of four positions. The generator's `<name>-layout.json` has the keys by the core's key ids, the dot grid,
the indicator boxes and the switch's frame.

Its geometry is measured on photos taken from above, rectified on the key wells and scaled to the plate's
135 x 70 mm: the wells lie on an exact grid. The dots are fitted to a photo of 48 lit characters (a cell every
6.37 dot pitches, the lines 8.2 apart); SMALL, SHIFT, DEF, カナ and the seven bars are measured on photos at an
angle, which show the unlit ones, tied to the same cells. Seen from above nothing unlit shows. The mode is not on
the glass (the core's RSV, PRO and RUN): the switch shows it. The `-` key is on none of the photos: it is placed
by the grid, its `>` by the ROM's key table.

```sh
uv run faceplate/build_svg_1261.py --text 'PC-1261|>' --segments SHIFT,DEG --switch pro -o /tmp/preview.svg
```

## PC-1475

`build_svg_1475.py`, its own generator, draws the faceplate (2592 x 1048), the POWER switch at OFF (`--power off`) and
the segments' art (`--segments-art`). No core emulates the PC-1475 and no frontend shows it, so `build.sh` does not
write its pictures and `keys.py` no table.
The generator's `<name>-layout.json` has the keys, the dot grid, the indicator boxes and the switch's frame. The key
ids are the PC-1403's core's, with `del`, `bs`, `ins`, `updown` (the double arrow) and `shift-right` for the keys
that one does not have.

Its geometry is measured on a photo taken from above, rectified on the plate's edges and printed frames and scaled
to the plate's 182 x 72 mm: the wells lie on exact grids. The dots (a cell every 6 pitches, the lines 67.3 units
apart) and the 16 indicators above them are measured on a photo with every dot and indicator on, the seven bars
below on one taken nearly from above. How high the dots sit in the window is an estimate: every photo of the lit
display shows it with some parallax.

```sh
uv run faceplate/build_svg_1475.py --text 'PC-1475|>' --cursor 1,1 --segments SHIFT,DE,G,RUN -o /tmp/preview.svg
```
