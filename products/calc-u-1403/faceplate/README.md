# Calc-U-1403 faceplates (PC-1401 / PC-1402 / PC-1403H / PC-1421)

`pc1401.png`, `pc1402.png`, `pc1403h.png`, `pc1421.png`: the faceplates
(2576 x 1150), LCD off, written by `build.sh` from `build_svg.py` and the kit
in `tools/faceplate/`. The four models share the panel; their differences are
listed in `MODELS`.

| Output | |
|---|---|
| `pc1401.png` … `pc1421.png` | the faceplates, next to the generator |
| `frontends/qt6/resources/faceplates/pc1403h.png` | the PC-1403H faceplate the frontends (Qt and Web) take |
| `app/Faceplate1403Layout.cpp` | the PC-1403H's layout table (`keys.py`): image size, key wells by the core's key ids, the LCD rectangle and dot grid, the status segment boxes by the core's indicator names with their captions and the captions' font (each stretched to its box), the power switch (art only), the lit-LCD palette |

`build.sh` writes all of them; run it after changing the generator and commit
the outputs. `keys.py --check` (the CTest `CalcU1403FaceplateKeys`) compares
the table with the generator without rendering.

## Geometry

The geometry is measured on a photo of a PC-1403H scaled to 2576 px width; the
status segments were mapped from an oblique close-up of the display through
the 24-cell character grid, which lies in the plane of the segments. The
segment boxes carry the names of the core's indicators (`Lcd1403`): `(` and
`)` are two boxes lit by one indicator.

The photo shows the angle unit as one word, DEG; on the glass it is two
segments, DE and G (PC-1403-Ref `PC-140x/PC-140x-Display.md`, status symbols).
The generator draws each segment's letters stretched to its measured width, so
the measured DEG box is cut where the letters cut it: DE takes the share of
the word's advance that the letters D and E have in the segment font (TeX
Gyre Heros Cn bold), G the rest (`_split_deg` in `build_svg.py`).

## Preview

A preview with a lit LCD:

```sh
uv run faceplate/build_svg.py --model 1403h --text '10PRINT"Hello, World!"' --cursor 22 --segments model -o /tmp/preview.svg
```

Options: `--model 1401|1402|1403h|1421`, `--text`, `--cursor`, `--segments`
(segment names, e.g. `SML,DE,G,PRO`; `model`: the model's own), `--keep-svg`,
`--no-png`, `-o` (required; the PNG and `<name>-layout.json` go next to it).
The lit LCD's colours (the `LCD_*` constants) are the palette of the table.

The layers of the SVG are listed in the header of `build_svg.py`.
