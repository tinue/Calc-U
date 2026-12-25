# tools/faceplate: the faceplate kit

What the products' faceplate generators (`products/<product>/faceplate/`)
share. `tools/genfaceplate` lists and draws their faceplates (`tools/README.md`).

| File | |
|---|---|
| `svgkit.py` | the embedded fonts (`font_faces`, `face`) and their metrics (`font`, `advance`, `glyph_runs`), the SVG output buffer (`svg_open`, `emit`, `layer`, `end`), rich text and small vector icons, the key rectangles of a generated SVG (`svg_keys`, `keymap`), the layout JSON's one format (`layout`), the rendering (`render_png`, `finish`: SVG → PNG and layout JSON) |
| `keys.py` | the key tables from the SVGs: `rewrite` sets the x, y, w, h of every `{"<key>", x, y, w, h},` entry of a C++ table in place (entries of one name by occurrence, top to bottom), `main` is Calc-U-1600's `faceplate/keys.py DIR [--check]` with its tables and the SVG ids that differ from its key names |
| `platekit.py` | what a generator of a Sharp faceplate is built of: the glass (`Glass`: dots, cells, `Mark` indicators), slide switches (`Switch`), the plate, key caps in several styles, labels placed by their ink, the operator signs, and the command line with the layout JSON (`run`) |
| `realname.py` | the real headers of every Sharp model, measured on the scans, for the option `--real`: the generator calls `draw` where it draws its Calc-U name |
| `CREDITS.md` | the pictures and manuals each generator was drawn after |
| `cutfont.py` | `cutfont.py NotoSansJP-Regular.otf`: cuts the Japanese font to the characters the generators name; run it after adding one to a `KANJI` |
| `lcdfont.py` | the 5 x 7 LCD font of the Sharp faceplates' previews |
| `render.sh` | `render.sh in.svg out.png [scale]`: renders an SVG with headless Chrome (`CHROME` names another browser) |
| `webp.sh` | `webp.sh [--lossless] in.png out.webp`: a render as the WebP file Calc-U-1600's frontends show; needs `cwebp` (`brew install webp`) |
| `fonts/` | TeX Gyre Heros, Heros Cn, Adventor, Termes (GUST Font License); Noto Sans JP (SIL Open Font License), cut by `cutfont.py` to `svgkit.JAPANESE` and the `KANJI` of every generator |

Every key of a generated SVG is a group `<g id="key-<name>" class="key"
data-x=.. data-y=.. data-w=.. data-h=..>` in the faceplate's pixels; a
product's `faceplate/keys.py` writes its C++ key table from them: Calc-U-1600's
through `keys.py` (the table's types are the library's `shell::KeyRect` and
`shell::FaceplateLayout`), Calc-U-59 and the SC61860 models (`sc61860/faceplate/`) with scripts of their own.

A product's `faceplate/build.sh` renders its faceplates, copies the PNGs to
the frontends' resources and rewrites the key table. It is run by hand after
a generator changed, and its outputs are committed: no build renders. It needs
`uv` (the scripts declare their Python packages: fontTools, pyoxipng, Pillow) and
Google Chrome.

Every generator starts with the same header: what it draws, the coordinate
system and where it was measured, the sources of the look, its layers (bottom
to top, what `data-x/y/w/h` of a key is) and its usage.
