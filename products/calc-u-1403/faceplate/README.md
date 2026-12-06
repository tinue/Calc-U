# Calc-U-1403 faceplates (PC-1401 / PC-1402 / PC-1403 / PC-1403H / PC-1421)

`pc1401.png`, `pc1402.png`, `pc1403.png`, `pc1403h.png`, `pc1421.png`: the faceplates
(2576 x 1150), LCD off, written by `build.sh` from `build_svg.py` and the kit
in `tools/faceplate/`. The five models share the panel; their differences are
listed in `MODELS`.

| Output | |
|---|---|
| `pc1401.png` … `pc1421.png` | the faceplates, POWER at ON, next to the generator |
| `pc1403h-power-off.png`, `pc1401-power-off.png` | the POWER switch at OFF of each layout group (the PC-1403H and the PC-1403; the PC-1401 and the PC-1402): its frame (88 x 96 at 113, 246) cut out of a render with `--power off` (`overlay.py`, which stops if the two renders differ outside the frame), so that it covers the faceplate's switch pixel for pixel; `build.sh` stops if the group's other model's cut differs |
| `frontends/qt6/resources/faceplates/` | the faceplates of the PC-1401, PC-1402, PC-1403 and PC-1403H and the two overlays, which the frontends (Qt and Web) take |
| `app/Faceplate1403Layout.cpp` | one layout table per group (`keys.py`, which stops if a group's models differ in more than their print): image size, key wells by the core's key ids, the LCD rectangle and dot grid, the indicator boxes by the core's indicator names with their captions and the captions' font (each stretched to its box), the POWER switch (the core's control `power`, drawn ON, its overlay at OFF), the lit-LCD palette |

`build.sh` writes all of them; run it after changing the generator and commit
the outputs. `keys.py --check` (the CTest `CalcU1403FaceplateKeys`) compares
the table with the generator without rendering.

## Geometry

The geometry is measured on a photo of a PC-1403H scaled to 2576 px width.
Each generation has its glass (`GLASSES`): the PC-1403H's status segments were
mapped from an oblique close-up of the display through the 24-cell character
grid, which lies in the plane of the segments. The PC-1401's 16-cell glass
(the PC-1402's is the same; the PC-1421 shares its dots) is measured on
close-ups of the glass, each tied to the dot grid seen in it (PC-1403-Ref
`PC-140x/PC-140x-Display.md`, glass geometry): cells 6.35 dot pitches apart,
dots that fill their pitch but for thin gaps, the segments' and captions' ink
boxes, the bars, the ticks on the bars' centres, the bracket into the BASIC box.
Each glass has its own ink and unlit hue (blue-black and a faint blue on the
PC-1401's); the PC-1401's unlit segments and bars are drawn as faintly as its
unlit dots, and its segments' captions fill their boxes (the table's
`IndicatorFit::Box`) where the PC-1403H's are stretched across their width. The
segment boxes carry the names of the core's indicators (`Sc61860Lcd`): `(` and
`)` are two boxes lit by one indicator.

The PC-1403H photo shows the angle unit as one word, DEG; on the glass it is two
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

Options: `--model 1401|1402|1403|1403h|1421`, `--text`, `--cursor`, `--segments`
(segment names, e.g. `SML,DE,G,PRO`; `model`: the model's own), `--power on|off`, `--keep-svg`,
`--no-png`, `-o` (required; the PNG and `<name>-layout.json` go next to it).
The lit LCD's colours (the `LCD_*` constants) are the palette of the table.

The layers of the SVG are listed in the header of `build_svg.py`.
