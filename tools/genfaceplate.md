# genfaceplate: a guide for agents

`tools/genfaceplate` draws the front of a calculator (118 Sharp and TI models) as SVG, PNG or WebP, with a chosen display text,
indicators and switch positions, and the coordinates of every key as JSON. `tools/genfaceplate --help` has the common options; this
is what it does not say.

## Draw one

1. **Find the key.** `tools/genfaceplate list 1360` prints key, machine and generator of every match. The key is what `--model`
   takes and what the files are called: `1360jp` is the Japanese PC-1360, `el5500` the EL-5500.
2. **Read the model's own options**: `tools/genfaceplate options --model 1360`. They differ by generator (table below).
3. **Generate** into a scratch folder with `-o`; the default is `build/faceplates/`. The paths written are the output.
4. **Look at the picture** (`--format png` for a viewer without WebP). Exit status 0 means that a file was written, not that
   the display shows what was asked: see "Indicators".

```sh
tools/genfaceplate generate --model 1450 --lit --format png -o "$OUT"                     # the model's name on the display
tools/genfaceplate generate --model 1450 --text 'PRINT A' --segments DE,G,RUN -o "$OUT"
tools/genfaceplate generate --model 1360 --text 'LINE 1|LINE 2' --cursor 2,0 --segments RUN -o "$OUT"
tools/genfaceplate generate --model 1600 --text 'LINE 1' --text 'LINE 2' -o "$OUT"
tools/genfaceplate generate --model 59 --led 3.141592654 -o "$OUT"
tools/genfaceplate generate --model 1450 --format layout -o "$OUT"                        # coordinates only
```

Use `--lit` for any picture with a lit display that needs no particular text: the text is then the model's name, never a person's.

## Options that differ

The generator is in the last column of `list`.

| Generator | Text | Cursor | Switch | Indicators |
|---|---|---|---|---|
| the others | `--text`, lines separated by `\|` | `ROW,COL` | `--switch NAME=POSITION` | `all` |
| `build_svg_1261.py` | the same | `ROW,COL` | `--switch POSITION` | `all` |
| `build_svg_1360.py`, `build_svg_1475.py` | the same | `ROW,COL` | `--power on\|off` | `all` |
| `build_svg.py` (1401 to 1403h, 1421, el55xx) | one line | `COL` | `--power on\|off` | `model`: a typical set |
| `build_svg_1500.py` | one line, in capitals | `COL` | none | names only |
| `build_svg_1600.py` | `--text` once per line | `ROW,COL` | none | names only |
| `build_svg_ti59.py` | `--led`, digits | none | none | none |

Rows and columns count from 0. `all` lights every indicator of the glass; a machine never shows them all at once.

An option its generator does not have ends that model with exit status 1. So in one call with several models (`--model 1450,1403h`
or `--all`), give only options that all of them take; the other models are still drawn.

## Indicators

- `--segments` takes the names on the glass. They are the keys of `segments` in the layout JSON, so generate that first.
- **DEG, GRAD and RAD**: where the layout has `DE`, `G` and `RAD`, the words share parts: DEG is `DE,G`, GRAD `G,RAD`. Other glasses
  have `DEG`, `GRAD` and `RAD` whole.
- **A wrong name can pass unnoticed.** Most generators refuse it and list the right ones; `build_svg.py`, `build_svg_1360.py`,
  `build_svg_1500.py` and `build_svg_1600.py` ignore it. Check every name against the layout's `segments` there.

## The layout JSON

`<key>-layout.json`: `size` is the canvas, `keys` each key's box by its id, `lcd` the glass and its dot grid, `segments` the
indicators' boxes, `switches` (older generators: `power_switch`) the slide switches with their positions. All numbers are canvas
units, the SVG's `viewBox`; divide by `size` to place something on a scaled picture. The TI models have `led` and `card` instead
of `lcd`. In the SVG a key is the group `<g id="key-<id>">`.

## Real names

A faceplate says "Calc-U-1450". `--real` prints the maker's name and the machine's instead, into `<key>-real.*`: for comparing with
a photo. What the products show, help pages and store pictures included, uses the Calc-U name.

## Time

SVG and layout take about a second a model, WebP and PNG several: about 30 s and several minutes for `--all`. Ask for `svg` or
`layout` when no pixels are needed, and run `--all` with pictures in the background (`--jobs 5`).

## Change a faceplate

The generator's header says what was measured and the kit is described in
`tools/faceplate/README.md`. Before a change, generate every model of that generator as `svg,layout` into one folder, after it into
another: `diff -rq` must name exactly the models meant to change.

- **Shipped pictures and C++ key tables** come from `products/<product>/faceplate/build.sh` and
  `products/calc-u-1600/sc61860/faceplate/build.sh`, never from `genfaceplate`. Run the one of the changed generator.
- **A guess settled or a new one**: `products/calc-u-1600/docs/developer/Faceplate-Guesses.md`.
- **A new picture or manual used**: `tools/faceplate/CREDITS.md`. The picture itself stays out of the repository.
