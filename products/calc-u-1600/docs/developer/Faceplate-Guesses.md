# The guesses in the Sharp faceplates

What the faceplate generators draw without having measured it, for review. A row says what is guessed, from what, how sure it
is and what would settle it. Everything not listed was read or measured on a scan or photo of the machine itself; whose they are
is in `tools/faceplate/CREDITS.md`.

To look at a machine: `tools/genfaceplate generate --model 1450` writes `build/faceplates/1450.webp`; `--segments all` lights every
indicator. `tools/genfaceplate list` has the names. A correction goes into the generator named in the section's title, and
its row here goes out.

## To decide

1. **PC-1403, rule under the name**: a pale line on the scan of the plain PC-1403 (as on the EL-5500III), orange in our faceplate as on
   the PC-1403H.
2. **PC-1401, 1402, 1403, 1403H, 1421, DEL and INS above the keys**: brown on every scan, black in our faceplates.
3. **PC-1401, 1402, the window**: our glass lies about 28 units further right and 12 to 14 lower than on the flat scans of this body;
   probably parallax in a photo it was measured on. The 143x and 144x models follow the scans.
4. **PC-1285, the name**: on the machine it stands in red at the lower right, ours stands top left like every other.
5. **PA-500, "POCKET DB"**: kept, as a description and not a product name.
6. **PC-1260 to 1262, PC-1500 and PC-1600 families, "POCKET COMPUTER"**: kept beside our name; every other model leaves it out.
7. **PC-1500J and 1500D**: both machines say only PC-1500. The plates say "Calc-U-1500J" and "Calc-U-1500D"; the other Japanese versions
   carry the plain number, as the machines do.
8. **PC-1500J and 1501, the mark at the = key**: a Japanese comma 、; the sharper photo of a PC-1500D shows a Western one, and these two
   probably have it as well.

The first three concern faceplates the app shows: a change there means `sc61860/faceplate/build.sh` and new pictures.

## The real names (`--real`)

`tools/genfaceplate generate --model 1450 --real` draws the maker's name and the machine's in the place of ours
(`tools/faceplate/realname.py`). Places, widths and words are read off the scans; what is guessed:

| Model | Guess |
|---|---|
| all | the maker's name is set in a wide bold Helvetica stretched to its width, not traced: the real letters are a little heavier and the S flatter |
| PC-1500 family, PC-1210 to 1212, PC-1250 to 1255, EL-5100 to 5103 | the name is a metal relief on the machine; drawn flat with a dark rim |
| PC-1140, 1252, 1350 (Japanese), 1300, 1416GS, 2500 (Japanese), 2500S, EL-6300, G820S, G830S | no scan of the name: their sister's header with their own number |
| EL-6300 | "POCKET COMPUTER" as on the PC-1100; the machine may call itself something else |
| PC-1421, EL-5510 | "Business/Financial Computer" in Helvetica, an Optima-like face on the machine |
| PC-1200, 1201, 1300, 1300S | ELSI MATE in Helvetica; the machine's lettering is rounder |
| PC-1210, 1211, EL-5100 to 5102 | the blue calculator sign is redrawn from a picture 20 pixels high |

Other companies' logos (the university co-operative's, the insurance company's, the magazine's sticker) stay out with `--real` too.
"Left out" below is about our faceplates, without `--real`.

## The weakest guesses

| Model | Guess |
|---|---|
| PC-1140 | the whole machine, no picture found: the PC-1150 with the PC-1246DB's differences |
| PC-1300 | the whole machine, no picture found: the PC-1300S without its chime switch |
| PC-2500S | the whole machine, no picture found: the Japanese PC-2500, itself drawn from the service manual and the ROM's key tables |
| PC-1252 | the whole machine, no picture found: the PC-1252H with the PC-1253's bezel |
| PC-G820S, PC-G830S | no picture found: the G820 and G830 with another name |
| PC-1416GS | no flat scan: the PC-1416G with another name, which small photos support |
| PA-500 | its indicators: the PC-1100's English ones, though the Japanese glass may have its own |
| PC-1246DB, 1248DB | the two Japanese words at the left of the display, read as 演算中 and 機能 |
| PC-1360K, 1365K | the places of the indicators 平, 片 and S |
| PC-1417G, 1445 | the places of BUSY, DEF, SHIFT, HYP, RAD and E on their wide glass; M and ( ) |
| EL-5102 | 2nd F and BGN on the glass, and where |

Common to all: indicators that are not lit on a scan are placed by a manual's figure or a sister machine with the same glass; colours are
drawn between scans, which are dark, and photos. No picture of a machine is in this repository; the sources are linked.
The glass is measured in overcast daylight, against the plate, on the PC-1261, 1401, 1403H and 1600; their sisters with the same
glass follow them. The PC-1100, 1280, 1350, 1360, 1365, 1404G to 1417G, 1425, 1440 to 1475 and 2500 and the PC-E200/G800 families
have an estimated grey-green between those: their pictures, found online or sent, look yellower than the measured machines did in
ours. To check: a photo of the lit display in overcast daylight, with some of the plate.
"Left out" everywhere: the maker's name, "POCKET COMPUTER PC-..." (but see 6 above) and other companies' logos.

## PC-121x body: `build_svg_1211.py`

Models: 1211, 1210, 1212
Sources: pocket.free.fr scans; PC-1211 Instruction Manual, page 12 (https://albillo.hpcalc.org/publications/SHARP%20Book%20-%20PC-1211%20Instruction%20Manual.pdf); photo https://www.thimet.de/CalcCollection/Calculators/Sharp-PC-1211/Contents.htm
Measured: key grids, print, band, frame, glass and character cells on the PC-1211 scan; the same geometry fits the other two. Which indicators exist: the manual's figure (SHFT, DEG, RAD, GRAD, DEF, RUN, PRO, RESERVE, battery dot). Their places: the scan, where the unlit ones shine through.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| all | tone of plate, keys and glass | lighter than the scans, which are dark; between scan and photos | medium | a photo in daylight |
| 1212 | indicators the same as the PC-1211's | unlit ones visible on the scan at the same places | high | manual of the PC-1212 |

Left out: the maker's logo, the blue calculator badge (1210, 1211), "PC-121x POCKET COMPUTER".
Known differences from the real machine: legends stand in the middle of the cap (the scans show them a little to the right, by perspective); the 0 in a `--text` preview has a slash (shared dot font).

## EL-5100 calculators on that body: `build_svg_5100.py`

Models: el5100, el5100s, el5101, el5102
Sources: pocket.free.fr scans; EL-5100 Instruction Manual, page 71 (http://striegels.com/alan/sharp/Sharp%20EL-5100%20Instruction%20Manual.pdf); photo of an EL-5100: https://commons.wikimedia.org/wiki/File:Sharp_EL-5100_calculadora_científica_Museo_Pedagógico_Colombiano.jpg
Measured: key grids, print, windows, cells. The EL-5100's indicators are the manual's (2nd F, HYP, DEG, RAD, GRAD, left and right arrow) and the battery dot of the scan. EL-5101: all of them visible unlit on the scan.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| el5100, el5100s | places of 2nd F and HYP | not visible; spaced from DEG as on the EL-5101 | medium | a photo with 2nd F or HYP lit |
| el5100, el5100s | places of RAD and the arrows | faint traces on the EL-5100 scan | medium | a photo with RAD or an arrow lit |
| el5100s | battery dot | the scan shows none lit; taken from the EL-5100 | low | a photo with fresh batteries |
| el5102 | 2nd F and BGN exist, and where | no manual found; the machine has both keys; places of the EL-5101's 2nd F and HYP | low | EL-5102 manual, or a photo with BGN on |
| el5102 | right arrow and battery dot | arrows: faint traces on the scan; the dot as on the EL-5101, not seen lit | medium / low | same |
| el5102 | the three pointers under the ROUND squares mean up, 5/4, down | the first is lit on the scan, a trace under the third; order as printed above TAB | medium | press 2nd F TAB on a machine |
| el5102 | shape of the pointers (small up arrow) | on the scan a blurred lozenge | medium | sharp photo |
| el5100, el5100s | "1:" to "5:" above F to J | the second character is blurred even on the sharp photo, may be another sign | medium | manual, key figure |

Left out: the maker's logo, the blue calculator badge, "EL-51xx". The EL-5150 is another body and not in the database: not drawn.
Known differences from the real machine: key legends centred as above.

## PC-1500 body, Japanese models: `build_svg_1500.py`

Models: 1500j, 1500d, 1501
Sources: pocket.free.fr scans of the PC-1500J and the PC-1501; a photo of a boxed PC-1501 (https://auctions.yahoo.co.jp/jp/auction/x1237338312); photo of a PC-1500D, with flash (https://www.jibunde.com/pokecom/gazo/max/PC-1500D_front.jpg); https://en.wikipedia.org/wiki/Sharp_PC-1500 (PC-1500D: sold with the CE-157 kana module, 1984)
Measured: kana, the marks for SHIFT in red, the カナ key, and the label カナ表示（別売品必要） ("kana display: needs the part sold separately") on both scans; the boxed PC-1501 has the label too, so it is original. PC-1500D, on its photo: blue-grey band with dark print, no label at the カナ key, POWER with a line, the same kana and marks.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| 1500d | exact blue-grey of the band | the photo has a flash and a blue background; reckoned from the plate beside the band | medium | a photo in daylight |
| 1500d | letter keys and SPACE charcoal instead of brown | the same; nearly black away from the flash, bluish only where it reflects | medium | same |
| 1500d | tone of the key shelf, the red and the grey keys | the PC-1500's; the shelf looks paler and cooler on the photo, but the flash decides that | low | same |
| 1500j, 1501 | the red mark at the = key is the Japanese comma 、 | blurred on their scans; the sharper PC-1500D photo shows a Western comma, drawn there. Probably the same on these two | low | a sharp photo of either |
| 1500d | kana by the module, not built in | Wikipedia and the family database say CE-157 | medium | manual |
| all three | the indicators are the PC-1500A's, カナ among them | measured on a photo of a PC-1500A with every indicator lit; not readable on the scans of these | high | a photo in kana mode |
| all three | some kana and marks | blurred on the scans; read with the PC-1600K's layout, which agrees wherever it is legible | high | sharp photo |

Left out: logos. The machines called 1500J and 1500D both say only "PC-1500"; the plates say "Calc-U-1500J" and "Calc-U-1500D" to tell them apart.
Known differences from the real machine: the PC-1501's frame around the function keys is thinner than drawn (the PC-1500A's is used).

## PC-1600: `build_svg_1600.py`

Models: 1600, 1600k
Measured: the display (indicators, dots, margins) on nine photos of a PC-1600 with every indicator lit.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| both | lightness of the glass | the hue is measured on two photos in overcast daylight, against the metal frame; how light it looks depends on the light, and in shadow it is a deeper green | medium | the machine beside the screen |
| 1600k | the display is the PC-1600's | the same machine but for the print | high | a photo with the contrast turned up |

## PC-G850 body: `build_svg_g850.py`

Models: g850v (measured), g850vs, g850s, g850
Sources: flat scan of the PC-G850V (pocket.free.fr); front photos of all four, https://www.jibunde.com/pokecom/gazo/max/PC-G850_front.jpg (also PC-G850S, PC-G850V, PC-G850VS); PC-G850V operation manual pp. 20-21, https://pockemul.com/wp-content/uploads/2019/10/PC-G850VOCR2.pdf; https://jp.sharp/calc/product/pcg850vs/.
Measured: key grid, labels and dot grid on the PC-G850V's scan. The photos show the same layout on all four; the differences drawn (no ° ' " row and "D.MS" on the PC-G850, blue body and orange print on the VS) are read from them.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| all | Names and order of the indicators | The figure in the PC-G850V's manual; RUN, CAPS, DEG seen lit on the photos of the G850 and G850S | high | All indicators lit on a real machine |
| G850, G850S | Same indicators as the PC-G850V, CASL included | Same display; only RUN, CAPS, DEG seen lit, others faintly on the G850 | medium | Display figure in their manuals |
| all | Exact position of the unlit indicators | Faint traces on the scan, the rest on an even row pitch | medium | Close photo of the lit display |
| all | Colours of body and print | Photos with different light, compared with the scan | medium | Two machines side by side |
| G850, G850S, VS | Glass in the PC-G850V's colour | The photos' glass differs with the light only | medium | As above |

Left out: maker's name, "POCKET COMPUTER PC-G850x"; "Calc-U-G850x" stands there. "GRAPHIC C-LANGUAGE" is kept.
Known differences from the real machine: the panel's sheen is flat; BUSY is a little bolder than the right column.

## EL-5103 body: `build_svg_5103.py`

Models: el5103, el5103s
Sources: flat scans of both (pocket.free.fr); EL-5100 manual p. 71 for the indicators' names; https://rskey.org.
Measured: everything but the indicators, on 640-pixel scans: keys, labels, dot grid (13 characters of 5 x 7), DEG, switch.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| both | Indicators other than DEG: left arrow, 2nd F, HYP, RAD, GRAD, right arrow, battery dot | The EL-5101's, a sister with the same functions, at its distances from DEG | medium | Photo with 2nd F, HYP, RAD, GRAD on |
| both | A STAT indicator does not exist | The switch shows the mode; none on the sister | low | Display in the STAT position |
| both | Switch positions AER, COMP, STAT from top to bottom | Captions and the three ticks; both scans stand at the middle tick | high | The machine |

Left out: maker's name, the blue EL logo, "EL-5103"; "Calc-U-5103" stands in the maker's place.
Known differences from the real machine: the real dots are slanted parallelograms, here upright; the metal is brushed across, on the machine lengthwise.
The EL-5103S is not in Sharp-Family's database (`familydb.py show EL-5103S` fails).

## PC-1200/1201 body: `build_svg_1200.py`

Models: 1201 (measured), 1200
Sources: flat scan of the PC-1201 (pocket.free.fr); https://www.jibunde.com/pokecom/gazo/max/PC-1200_front.jpg; PC-1201 manual pp. 9, 28, https://archive.org/details/sharp_pc1201_instruction_manual.
Measured: keys, labels, switches and digit cells on the PC-1201's scan. The PC-1200's photo shows the same grids, no header, no captions beside the switches, grey and ivory keys, lighter blue memory legends.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| both | First cell is a normal seven segment cell; "-", "E" and the halt sign (lower half of a digit) are made of its segments | Manual p. 28 shows the signs, not how they are formed | medium | Close photo of an error and of HLT |
| both | Forms of 6 and 9 (with tail), 7 with its upper left segment | 7 and 9 read from the pictures, 6 from the PC-1200's photo | high | Display with 0123456789 |
| 1200 | The switches have the PC-1201's positions in its order | Same two sliders at the same places; the photo has no captions | medium | Manual of the PC-1200 |
| 1200 | No captions beside the switches | None on the photo, other print intact | medium | A second photo |
| 1200 | Positions taken from the PC-1201 without a check of each key | The photo is taken by hand; whole-plate comparison agrees | high | A flat scan |

Left out: maker's name and block, "ELSI MATE", "POCKET COMPUTER"; the PC-1201's name stands in the header, the PC-1200's in the panel. The power switch is on the case's side, not visible from the front.
Known differences from the real machine: the tube's glow is even; the sand-blasted plate is plain. The segments of the real tube have small gaps.

## PC-1300 body: `build_svg_1200.py`

Models: 1300s (measured), 1300
Sources: https://www.jibunde.com/pokecom/gazo/max/PC-1300S_front.jpg; picture on https://rskey.org (PC-1300S); https://www.manualslib.com/manual/3937133/Sharp-Pc-1300.html (excerpt only).
Measured: layout on rskey's flat picture (839 pixels wide); shift labels, colours and display text also on the photo.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| 1300 | The whole plate is the PC-1300S's | No picture found; same printer, card and modes in the manual's excerpt | medium | Any photo of a PC-1300 |
| 1300 | No chime switch, no note above the right arrow | rskey lists sound for the PC-1300S only | low | Keyboard figure of the PC-1300 manual |
| both | No indicators in the display | None visible on the lit photo, none in the sources | medium | Display figure in the manual |
| both | 16 characters | rskey; the lit characters' pitch fits 16 centred cells | high | A full line |
| both | Shift labels ; (A), ! (Y), small triangle (PRT), ≠ (*), ≧ (-) | Few pixels each on both pictures | medium | Keyboard figure in the manual |
| both | Colours of the big keys (ivory) and the letter keys (blue) | The two pictures differ (yellowed, darker); a middle was taken | low | A clean machine in daylight |

Left out: maker's name and block, "ELSI MATE PC-1300S", "POCKET COMPUTER". The card holder is empty and there is no paper, as on the photo.
Known differences from the real machine: the printer part is simplified; real dots are slanted, here upright.

## PC-1246 body: `build_svg_1246.py`

Models: 1246, 1247, 1270
Sources: the flat scans pc-1246, pc-1247, pc-1270 (pocket.free.fr/images/sharp/); PC-1246/1247 Service Manual (key layout, display figure);
https://www.sharppocketcomputers.com/4HK7JnFJDuVm/Service/pc1270_service_manual.pdf (LCD drawing with measures, LCD matrix, key matrix) and
https://www.sharppocketcomputers.com/4HK7JnFJDuVm/Lit/pc1270_lit.pdf (front view, use of IN and OUT).
Measured: key wells, frames, print, window, captions, the lit text, the RUN and DEG bars of the 1246/1247 and the DEG of the 1270, on the scans.
Certain: which indicators the glasses have (service manual figures of both machines).

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| 1246, 1247 | x positions and widths of BUSY, P, DEF, SHIFT, E | scaled from the display figures of the 1246 service manual and the 1246S/1248 operation manual, which differ from each other by up to 10 scan pixels | medium (names high) | photo with BUSY, P, DEF, SHIFT, E lit |
| 1246, 1247 | bars of PRO, RAD, GRAD | same distance to their caption as the lit bars of RUN and DEG | high | photo in PRO, RADIAN, GRAD |
| 1270 | DEG and RAD made of the parts DE, G, RAD (GRAD = G + RAD) | the drawing shows one word DEGRAD; the scan shows DEG alone | medium | LCD matrix in the service manual, photo in GRAD |
| 1270 | dots 3.35 scan pixels high | the drawing's 4.3 mm for 7 dots gives less than the scan shows; taken between the two | medium | sharper photo |
| 1270 | key names of the eight card keys: a b c d (upper row), j k l m (lower row), each left to right | the names are in the service manual's key matrix; their order on the plate is not | names high, order medium | PC-1270 instruction manual |
| 1270 | IN and OUT are keys (`in`, `out`) | the key matrix has them, the brochure says they are pressed after CA | high | - |
| 1246, 1247, 1270 | the POWER slider's shape, and that ON is at the right | the scans show a dark hole at the left of the slot; the print and the service manual's drawing agree | high | - |

Left out: SHARP logo, "POCKET COMPUTER PC-...", the 1270 card's text and company (the card is blank).
Known differences from the real machine: the sunk window has mitred corners, not rounded ones; the Q of the letter keys and the π have the shapes of our fonts and strokes.

## PC-1248 body: `build_svg_1248.py`

Models: 1246s, 1248, 1246db, 1248db, 1140, 1150
Sources: the flat scans pc-1246s, pc-1248, pc-1246db, pc-1248db, pc-1150 (pocket.free.fr/images/sharp/); PC-1246S/1248 Operation Manual p. 8-12 (keys, display with
all its indicators); PC-1248 Service Manual p. 1 (dots 0.5 x 0.55 mm, 0.04 mm apart).
Searched without result: a picture of the PC-1140, a manual of a DB model or of the 1140/1150.
Measured: one geometry for all six, the 1246S's; the scans of the others are shifted against it by 1 to 4 pixels by their position on the scanner.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| 1140 | the whole machine: the 1150 with two tables instead of eight, badge 2KB, no note sign (no BEEP), no stripes, grey instead of golden name, bars of the 1246DB | what tells the 1246DB from the 1248DB | low to medium | any picture of a PC-1140 |
| 1140 | the badge says 2KB | the 1246DB's; the pairing 1140 = 1246DB is itself only inferred in Sharp-Family, no source found gives the 1140's RAM | low to medium | same |
| 1246s, 1248 | positions of BUSY, P, DEF, SHIFT, E | operation manual p. 11; for DEF and SHIFT also faint shadows on the 1246S scan | names high, places medium | photo with them lit |
| 1246db, 1248db | プリンタ, シフト, カナ, エラー and the arrows left and right | visible as unlit shadows on the 1246DB scan | words high to medium, places high | photo with them lit |
| 1246db, 1248db | 演算中 and 機能 at the left | five shadows of kanji on the 1246DB scan, not legible; the words are guessed by their meaning (BUSY, FUNC) | low (word 1), medium (word 2) | Japanese manual of the 1246DB, a better scan |
| 1150, 1140 | BUSY, FUNC, P, SHIFT, SML, E, two arrows | the Japanese glass translated in the same order; shadows on the 1150 scan at FUNC, P, SHIFT, SML and the right arrow | medium; E's place low | photo of a 1150 with them lit |
| all four DB models | no DEG/RAD/GRAD indicator | no caption, no shadow | medium | manual |
| all four DB models | bars over DATA BASE and PRO | as the lit bar over RUN | high | photo in these modes |
| 1246s, 1248 | BRK ON, OFF in near black on black | so on both scans; the 1248 manual's drawing shows them light, perhaps only as a drawing | medium | look at a real machine: worn, or raised letters of the same plastic? |
| 1248 | darker foil than on its scan | that scan is brighter all over; between it and the 1246S | medium | photo |
| all | RESET is a key (`reset`); BRK/ON is `brk`, the mode key of the DB models `mode`, FUNC / 機能 `func` | it is on the front and does something | - | the maintainer's choice |
| 1246db ... 1150 | the F key's teal sign is a pointing hand | shape on the scans | medium | manual |

Indicator names: LEFT and RIGHT are the arrows, DATABASE, RUN, PRO the bars; the Japanese words have the English names (BUSY, FUNC, P, SHIFT, SML, E), so that a
model and its export twin have the same names.
Left out: SHARP logo, "POCKET COMPUTER PC-...", the grip of the hard case that looks out at the left on the DB scans.
Known differences from the real machine: the teal DB stands after our longer name, not after the logo, in an ordinary narrow face; the 10KB and 2KB badges are
simplified; スペース is set in one line of ordinary kana; a cursor key's rectangle covers the middle of its triangle, not its corners.

## PC-125x body: `build_svg_1250.py`, `build_svg_1252.py`

Models: 1250, 1250a, 1251, 1251h, 1255, 1245 (`build_svg_1250.py`); 1252, 1252h, 1253, 1253h (`build_svg_1252.py`)

Sources: flat scans of pocket.free.fr (all but the plain PC-1252); https://sharppocketcomputers.com/images/pc1245_lg.jpg (legible
memory table, BASIC words, switch) and .../images/pc1252h.jpg (thumbnail with a lit display);
https://commons.wikimedia.org/wiki/File:Sharp_PC_1251.jpg (close view of keys, print, switch),
https://commons.wikimedia.org/wiki/File:Sharp_PC-1251_Tietokonemuseo.jpg; PC-1250/PC-1251 service manual p. 10 (the glass's segments:
BUSY, P, DEF, DE, G, RAD, SHIFT, E, "8 symbols"); PC-1251 operation manual p. 11 and PC-1245 operation manual p. 11 (figures of the
display); PC-1251H/1252H supplement (Japanese) p. 6 (the PC-1252H's keyboard).

Measured: all scans fitted to one key grid (residuals up to 2 units, half a scan pixel); all print, windows, switches and areas by the
scans. The 24-character dot grid is fitted to five lit scans, the 16-character one to one. That DEG, GRAD and RAD are built of DE, G
and RAD is the service manual's drawing. The indicators' places agree between the PC-1251H's scan (unlit ones show) and the manual's figure.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| 1252 | The whole model: PC-1252H's keys and print, the PC-1253's lighter bezel, the name | no picture found | medium | a photo of a plain PC-1252 |
| 1252, 1252h, 1253, 1253h | The glass is the PC-1250's: 24 characters, the same dots, all eight indicators | same window; the supplement describes the display but does not list indicators; the scans show it off | dots high, indicators medium | a lit or tilted display |
| 1251h, 1252h, 1253h | A slightly darker sand bezel than the others | the three H scans are darker there, but 1252h and 1253h are darker as a whole: may be exposure | low | H and non-H side by side |
| 1253, 1253h | YEARS PROGRAM PROTECTION without a number | none is visible on either scan; perhaps a number in front is worn or was a sticker | medium | a sharp photo of the bezel |
| 1253h | Taken as identical to the 1252h but for the name and YEARS | its scan has exactly the same key wells as the 1252h's: probably one scan, retouched | medium | another photo |
| 1245 | No E indicator | neither the manual's figure nor its list has it | medium | the glass tilted, or an error on the real machine |
| 1245 | Places of BUSY, P, DEF, RAD, SHIFT | the manual's figure scaled to the dot grid; DEG checked on the scan | medium | a tilted display |
| 1245 | Plate silver, brighter than its scan and a little cooler than the others | the scan is grey-blue, the photo silver-white: between the two | medium | a photo by daylight |
| 1250, 1250a, 1251 | The same bezel and plate colours for all three | the scans differ by exposure only | high | |
| 1251h, 1255 | A yen sign above the 6, none on 1250, 1250a, 1251 | seen on the scans | high | |
| all | LCD colour lighter and greener than the scans | a scanner shows the glass dark grey | medium | taste, against the other faceplates |
| all | The switch's slider: a ridge at the mark of its position | the PC-1261's close-up; the scans show only black on black | medium | a close-up |
| 1252, 1252h, 1253, 1253h | IN and OUT are sunk buttons for a pen (cassette load and save), keys `in` and `out` | the PC-1270's service manual and retropc.net on the PC-1285, sister run-time machines | medium | the machine's manual, key matrix |

Left out: the maker's logo, POCKET COMPUTER PC-125x (the plate says Calc-U-125x), the module cover's dark edge at the left of the case,
the Tandy PC-3. Legends on worn or shifted keys are centred. Known differences from the real machine: the engraved name is printed;
the caps are drawn from straight above, as on the scans, without the sides that a photo from the front shows.

## PC-126x body: `build_svg_1261.py`

Models: 1261, 1260, 1262, 1261j, 1260j (the Japanese PC-1261 and PC-1260; their plates say PC-1261 and PC-1260)
Sources: http://pocket.free.fr/html/sharp/sharp_e.html (the four scans); https://www.jibunde.com/pokecom/gazo/max/PC-1260_front.jpg (a Japanese PC-1260).
Measured: the scans of all models fall on the PC-1261's key grid, window and dot grid; print, kana, frames, switch panels and
bezel edges are read off them.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| 1260 | is the PC-1261 with another name | the site's two scans show the same machine but for the name (they may even be one scan, retouched) | medium | a photo of a real PC-1260 |
| 1260j | is the 1261j with another name | the photo of a Japanese PC-1260 shows the same kana, colours and captions | high | - |
| 1262, 1261j | the glass is the PC-1261's: カナ, SMALL, SHIFT, DEF, seven bars | same window, same dot grid, DEG bar in the same place; nothing unlit shows | high (1262), medium (1261j) | photo at an angle, or POKE to the indicators |
| 1261j | the glass keeps a bar GRAD, though the window has no caption GRAD | same LCD assumed; the caption is certainly missing on the scan | medium | GRAD mode on a Japanese machine |
| 1262, 1261j | plate and glass colours toned towards the 1261's art, not the scan's brighter values | the scans are brighter than the photos the 1261 was made from | medium | by eye |

Left out: maker's name and "PC-126x"; "POCKET COMPUTER" stays on the variants, as on the 1261.
Known differences from the real machine: the bezel's lower lip and the switch's grip are simplified, as on the 1261.

## Clamshells: `build_svg_1280.py`

Models: 1280, 1280j, 1285 (drawn opened, 2592 x 2698)
Sources: the scans of http://pocket.free.fr/html/sharp/sharp_e.html ; PC-1280 service manual
https://sharppocketcomputers.com/4HK7JnFJDuVm/Service/pc1280_service_manual.pdf (p. 10: the LCD matrix with every indicator);
brochures .../Lit/pc1280_lit.pdf and .../Lit/pc1285.pdf ; http://retropc.net/ohishi/museum/pc1285.htm (the PC-1285 has the PC-1280's
LCD; IN and OUT are buttons behind holes, for CLOAD and CSAVE).
Measured: keys, print, window, dot grid. The indicators: names from the LCD matrix; its places, scaled to the dot grid, agree with the
unlit indicators that show on the scans and with the lit DEG, SML, RUN and CAL. No HYP, ( ), MATRIX or STAT, unlike the PC-1475.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| all | M and BATT are light letters in a dark box | the PC-1475's glass; the matrix drawing has all indicators boxed, the manual's text prints BATT inverted | M medium, BATT high | a lit photo |
| all | カナ and 小 drawn as on the PC-1475 | the matrix names them, their shape is too faint on the scans | high | a lit photo in kana mode |
| 1280j | the glass is the PC-1280's | one LCD part in the service manual for Japan and export; lit SML, DEG and RUN agree | high | - |
| 1280j | geometry taken from the PC-1280 (its scan is 3 % wider and slightly skewed) | same body; the narrowed scan fits within about 1 mm | high | a second scan |
| 1280, 1280j | the SHIFT symbol of `"` is an apostrophe in its character cell | read from 7 pixels on both scans | medium | the manual's key figure, or press it |
| 1280j | the signs beside `,` `(` `)` `.` `+` are 、「 」 。 ・ in their cells | read from the scan; the same signs are on the 1261j | high | - |
| 1285 | the name stands top left, where the maker's name is | the machine's red "POCKET COMPUTER PC-1285" at the lower right is left out, so only MEMORY SAFE GUARD / AUTO POWER OFF stands there | a choice | say if the name should stand there, in red |

Key ids worth a look: `brk` is the ON key (BREAK above it), also on the 1285; `pct` / `pct-right` and `eq` / `eq-right` are the
QWERTY block's and the right block's; 1280j: `kana` (SML with SHIFT), `dakuten` (the key ゛,゜), `chouon` (ー), no `sml`; 1285: `clear` is C
(as `c` is the program key), `ce`, `in`, `out`.

Left out: maker's name, "POCKET COMPUTER PC-128x". Known differences from the real machine: hinge, catch and side covers are
simplified; the LCD contrast dial and the 11-pin socket are on the side and not drawn. No slide switch on the front: power is the keys OFF and ON.

## PC-1475 body: `build_svg_1475.py`

Models: 1475j, 1470u
Sources: http://pocket.free.fr/html/sharp/pc-1475j_e.html, http://pocket.free.fr/html/sharp/pc-1470u_e.html (640 px scans);
https://digihori.jimdofree.com/index/1470u/ (the PC-1470U's display memory: its complete list of indicators; its key matrix)
Measured: both have the 1475's key wells (scan rectified on the wells, 1475j 1.8 units rms), frames and glass; the lit text of both scans
lies on the 1475's dot grid. The PC-1470U's list of indicators is the 1475's with AER for RSV, by digihori's table.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| 1475j | The same indicators as the export 1475 | same LCD; faint unlit ones on the scan are in the same places | high | photo of an all-lit display |
| 1470u | Places of the indicators | taken from the 1475; SML, DEG and the RUN bar are lit on the scan and fit | high | photo of an all-lit display |
| 1470u | BASIC in a light box with dark letters | the letters cannot be read on the scan, only the box; the 1475 has BASIC there | medium | close-up of the window |
| 1470u | Shades: dark areas, cream caps, orange-brown print | one scan only, white balance unknown | medium | photo in daylight |
| 1475j, 1470u | Kanji of the small print (演算, 回帰計算, 連立方程式, 残差, べき乗) | blurred at 640 px, read by shape and by what the keys do | high | sharper photo |

Left out: SHARP, POCKET COMPUTER PC-..., the logo of the university co-operative on the 1470U.
Known differences: the 1475j keeps the light silver window mask of the 1475's drawing (dark on the scan, which shows it in shadow);
lettering is the 1475's fonts, a little bolder than the print. The badge 倍精度 is a thickened regular weight.

## PC-1360 body: `build_svg_1360.py`

Models: 1360jp, 1360k
Sources: http://pocket.free.fr/html/sharp/pc-1360k_e.html; https://digihori.jimdofree.com/index/1360-1360k/ (a 4624 px photo of a Japanese
PC-1360 and a PC-1360K side by side, key matrix, display memory); https://www.jibunde.com/pokecom/gazo/max/PC-1360K_front.jpg (2027 px)
**The scan "PC-1360K" of pocket.free.fr is a Japanese PC-1360**: its bezel says PC-1360, and it lacks the K's keys 漢字, 平/片, ◇, 採用, 変換.
It is drawn as `1360jp`; `1360k` is drawn from the digihori photo, whose bezel says PC-1360K.
Measured: both on the photo rectified on 51 key wells each, 1 unit rms against the 1360's grid: panel, labels, brackets, badge.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| 1360jp | Indicator カナ exists; its place between PRO and SML | exists by digihori's table (bit 6 "片/カナ"); place as in 1350jp, no photo | low (place) | photo with カナ lit |
| 1360k | Indicators 平, 片 and a framed S exist | digihori's table ("K only" for 平 and S); "片/カナ" read as 片 on the K, カナ on the other | medium | photo, manual's display figure |
| 1360k | Their places: 平 片 side by side, S below, evenly between PRO and SML | the only gap in the column | low | photo with them lit |
| 1360k | S drawn in a thin frame | digihori's table writes it so; may be a light S in a dark box | low | same |
| 1360k | Neutral grey number keys, as on the 1360jp | grey on the jibunde photo; olive on the digihori one, taken as yellowed plastic | medium | a third K |
| 1360jp, 1360k | Tints of the green and blue fields | the two photos differ (white balance, glare); between them | medium | daylight photo |
| 1360jp, 1360k | Unlabelled print colour of the kana cells, tint of the band behind A and Z | photo and scan differ in white balance; between the two | medium | daylight photo |

Left out: SHARP, POCKET COMPUTER PC-1360(K). The badge 漢字 on the K's bezel stays.
Known differences: lit text sits up to 15 units left of where the scans show it (the export 1360's dot grid; the
scan sees the glass with parallax). The K's panel keys are drawn where the 1360jp has them (the photo: 2 to 4 units lower).

## PC-1365 body: `build_svg_1365.py`

Models: 1365, 1365k
Sources: http://pocket.free.fr/html/sharp/pc-1365_e.html, http://pocket.free.fr/html/sharp/pc-1365k_e.html (640 px scans, one each);
https://www.jibunde.com/pokecom/gazo/max/PC-1365_front.jpg (2087 px, 25 wells, 0.7 units rms);
two searches for manuals and other photos brought nothing.
Measured: the numeric block is the PC-1360's grid (0.7 units rms), window and glass, too; the other keys fit even grids.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| both | Indicators PRO, SML, SHIFT, DEF on the glass | only RUN is lit on the scans; the PC-1360's LCD assumed. The machine has no SHIFT, DEF or SML key | medium | photo at an angle that shows unlit ones |
| 1365k | Also 平, 片, S | the PC-1360K's glass (itself partly guessed, above) | low | same |
| both | IN and OUT are sunk buttons for a pen (cassette load and save), keys `in` and `out` | by the PC-1270's service manual and retropc.net on the PC-1285; the 1365's own manual was not found | medium | the machine's manual, key matrix |
| 1365k | Blank cream card around the program keys, without the lines between the fields | the scanned machine's lines and labels belong to the company's programs | medium | another PC-1365K |
| 1365k | No letters A to D, J to M | the card covers their places; they may be printed under it | medium | a machine without a card |
| 1365k | Program keys have the ids a b c d j k l m | as on the PC-1365 | medium | key matrix |
| both | The bright line left of YES is bare metal between two printed tints; the left one only a faint hairline | white (glare) on the photo, the plate's grey on the scan | medium | photo at another angle |
| both | Shades of YES/NO, C and ENTER | the scan shows teal, orange red, violet blue, the photo green, dark red, blue: drawn between them | medium | daylight photo |
| 1365k | Same shades as the 1365, the gap beside the card | no larger photo of the K | medium | photo |

Left out: SHARP, POCKET COMPUTER PC-1365(K); on the 1365K the insurance company's logo and all its labels.
Known differences: the ON key is a rocker with a lower front edge on the machine, drawn as an ordinary cap.

## PC-1401 body, simple keyboard: `build_svg_1430.py`

Models: 1430, el5400, 1431, 1405g, 1415g, 1404g
Sources: flat scans of http://pocket.free.fr (all six); photos of http://retropc.net/ohishi/museum/ (pc1404g.htm, pc1405g.htm, PC-1415G); Sharp-Family database. No service or operation manual of these models was found.
Measured: on the 640 px scans, warped onto the PC-1401's key grid: key wells (the PC-1401's within 2-6 units), print, tinted areas, window, captions; the text's dots, DEG and the RUN bar of the glass.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| 1405g | the glass has BUSY DEF SHIFT DEG RAD E and the bars RUN PRO STAT PRINT; no HYP, CAL, ( ), M | the unlit segments show faintly on the scan | high | photo with a slanting light |
| 1430, el5400, 1431, 1404g, 1415g | the same glass as the PC-1405G | same text dots, DEG, ticks and captions on the scans; no key needs another indicator | medium | the same photo, or the manual's display figure |
| all | exact width and letter shape of BUSY, DEF, SHIFT, RAD, E | faint on the scan; the PC-1401's style | medium | photo of a calculation in progress, and after SHIFT |
| 1430, el5400, 1431 | plate drawn as light aluminium (#d3d4d1 and similar) | the scans are almost white, the scanner's light; the PC-1401's drawing has #b9bec4 | medium | photo in daylight beside a PC-1401 |
| all | colours of tints, print and caps by eye from the scans; the glass drawn lighter than scanned, as on our PC-1401 | scans | medium | the same photo |
| 1404g | the STAT field and the print above the function keys are orange-yellow, the BASIC words brown-orange | scan | high | - |

Left out: SHARP logo, "POCKET COMPUTER PC-...", "SCIENTIFIC COMPUTER EL-5400" (the EL-5400 is named Calc-U-5400).
Known differences from the real machine: legends on the big right-hand keys sit up to 10 units left of the scan; brackets there are a little thinner.

## PC-1401 body, assembler school models: `build_svg_1440.py`

Models: 1440, 1416g, 1416gs, 1417g, 1445
Sources: flat scans of http://pocket.free.fr (all but the PC-1416GS); photos of http://retropc.net/ohishi/museum/ (pc1416g.htm, whose photos show a PC-1416GS; pc1417g.htm); Sharp-Family database.
Measured: as above. Two glasses, both with 24 characters: a narrow one (1440, 1416G/GS) and a wide one (1417G, 1445).

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| 1416gs | the PC-1416G in every detail but the name | eight photos show the same keys, print, SHIFT, HYP, DEG, RAD, E and bars; no flat scan exists; the tinted areas are hardly visible in the photos | medium | a flat photo: are the tinted areas there, is the colour the same? |
| 1416g, 1416gs | BUSY DEF SHIFT HYP DEG RAD E | faint on the scan, partly clear in a close-up of the GS | high; widths medium | photo with a slanting light |
| 1440 | the same row, and ( ) and M | the machine has a CAL mode with brackets and memory; places from the PC-1403 | medium; ( ) M low | photo in CAL mode with ( typed and a value in M |
| 1417g, 1445 | places of BUSY DEF SHIFT HYP RAD E on the wide glass | only DEG and the bars are measured; the rest scaled from the narrow glass | low | photo with these lit |
| 1417g | an M | the keyboard has R.CM and M+ | low | store a value with M+, look at the top row |
| 1445 | ( ) and M | LOGIC mode with brackets and x→M / RM / M+ | low | as for the PC-1440 |
| 1417g | not drawn: bars without a caption at the places of the PC-1445's LOGIC and "sign" | faint on the scan; the two share a glass | medium | photo with a slanting light |
| 1440 | sin⁻¹ cos⁻¹ tan⁻¹: the word dark, the ⁻¹ brown | the scan's colour is weak; fits "SHIFT gives the inverse" | medium | close-up of keys D, E, F |
| 1440 | the mark above 0 and +/- is a prime (x′, y′) | a small tick on the scan; the regression's estimates | medium | close-up |
| 1417g, 1445 | the sign above "," / above "+" is an apostrophe in an open box | read from the scan at 4 units a pixel | medium | close-up; the manual's CASL chapter |
| 1417g | ALL RESET is a hole in the plate; drawn as print, not as a key or switch | scan | high | - |
| 1440 | plate as light aluminium although the scan is almost white | scanner's light | medium | photo in daylight |
| all | colours by eye from the scans | scans | medium | the same photo |

Left out: SHARP logo, "POCKET COMPUTER PC-...". CAP-X and CASL stay: they name the machine's language. The CASL lettering is drawn by hand after the scan.
Known differences from the real machine: legends of the right-hand column sit up to 10 units left of the scan; the small star of "×∗" is a little thinner.

## PC-1401 body, names for the USA: `build_svg.py`

Models: el5500, el5500ii, el5500iii, el5510
Sources: flat scans of pocket.free.fr (EL-5500, EL-5500II, EL-5500III, EL-5510 beside PC-1401, PC-1402, PC-1403, PC-1421); Sharp-Family database.
Measured: the scans show the same key layout and print as the PC-1401 / 1403 / 1421; only colours, rule and name differ.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| el5500 | the PC-1401 in every detail but the name | scans side by side | high | a photo of an EL-5500 |
| el5500ii | the PC-1401's glass; cream plate #cbc7b8, grey POWER panel #a8a59c, neutral grey caps; colours by eye | scan; the scan may be yellowed | medium | photo in daylight: is the plate really cream? |
| el5500iii | the PC-1403 without badge, the rule pale instead of orange | scan | high | - |
| el5510 | the PC-1421 with yellower tints #dcc18c and a blacker bezel; the PC-1421's glass | scan | medium | photo of a lit EL-5510 / PC-1421 with BGN, FIN, STAT |

| 1421, el5510 | the places of the indicators | the figure of the display in the EL-5510's manual (p. 20), scaled to the PC-1401's glass; DEF, SHIFT, M, RUN and PRO agree with the glass and a photo to a few units | high | photo of a lit one with BGN, PRN, BAL |

Left out: "SCIENTIFIC COMPUTER EL-55xx".


## PC-1450 / 1460 / 1425 body: `build_svg_1450.py`

Models: 1450, el5520, 1460, 1460j, 1425, 1425j
Sources: flat scans of pocket.free.fr (all six); PC-1460 Operation Manual EN p. 23 (display figure) and PC-1425 Mode d'emploi FR p. 7-8 (display figure, symbols),
both in the SC61860 PDF collection; PC-1403-Ref PC-14x5-1475/PC-1450-ROM.md, PC-1425-ROM.md (status bits); the core's Sc61860Lcd (PC-1460 = pc1403()); build_svg.GLASSES.
Measured: key wells on exact grids (within 3 units on every scan), frames, tinted areas, print, window, ticks and captions, on the 640 px scans (4.05 units a pixel).
The dots' columns, SML, DEG and the RUN bar are measured across; their height in the window is not (see below).

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| all | height of dots and indicators in the window: about 13 units lower than on the scan | parallax of the scan; height taken from the PC-1401's / 1403's glass, scaled | medium | photo from straight above |
| all | lit bars stand 1 unit left of their ticks | the scan shows them a little right (parallax); PC-1403's rule | medium | same photo |
| 1450, el5520 | KANA, SMALL and SML are on the glass, between HYP and DEG | the ROM lights 703C b0-b2; the places and sizes are guessed from the gap | bits high, places low | photo with SML lit, or the manual's figure |
| 1450, el5520 | BUSY, DEF, SHIFT, HYP, ( ), M, E at the PC-1401's places | same 16 cells; DEG measured and matches | medium | photo of a calculation with ( |
| 1460, 1460j | the PC-1403's glass, with BAR1 and BAR5 (no caption) | the manual's figure shows the same row (without DEF); core uses the same symbol table; SML, DEG and the bars match the scan | high; KANA, SMALL, BAR1, BAR5 medium | photo with LCD at full contrast |
| 1425, 1425j | the PC-1403's glass under other captions: STAT = its BAR1, RUN = its PRO, PRO = its BAR5 | ROM bits, and the captions' places on the scan fit exactly | high | - |
| 1425, 1425j | uncaptioned bars BAR3, BAR6, BAR7 and HYP, KANA, SMALL exist on this glass | same glass; the names BAR3, BAR6, BAR7 are ours | medium | photo with LCD at full contrast |
| 1425j, 1460j | Japanese print read as ローマ字→カナ変換, 小文字, 削除 / 挿入, 分布関数, 実行, 乱数, ファイル, 印字, 合計/平均, 最小 / 最大, 偏差値, ソート, サーチ, 表, ↓入力, →入力, 欠測値, 入替 | read from the scan, checked against the export model's words | high; 偏差値, 削除, 欠測値, 入替 medium (small on the scan) | larger photo |
| all | small print above the function keys (sin⁻¹, ˣ√y, Δ%, →rθ ...) on the dark areas | blurred on the PC-1450's scan; read on the PC-1460's and as on the PC-1401 | high | - |
| 1450, el5520 | the dark areas are drawn paler than on the scan | brushed metal under the tint scans darker than it looks; as on the PC-1475 | medium | photo in daylight |
| all | plates, caps and glass brighter than on the scans | the scans are dark; brought to the level of the PC-1475's faceplate | medium | - |
| 1460, 1460j | bezel with horizontal ribs, every 12.3 units | measured; smooth field behind the name and MEMORY SAFE GUARD | high | - |

Key ids: the PC-1460's are the core's; beyond them `lock` (PC-1460), `shift-right` (PC-1450: the upper SHIFT; PC-1425: the one in the function block),
`kana` `dakuten` `chouon` (Japanese), and the PC-1425's `stat` (the mode key) `ins` `to-x` `stat-n` `sum-x` `sum-x2` `mean-x` `s-x` `sigma-x` `x-est` `y-est`
`rnd` `pct` `max` `sort` `srch` `table` `data-down` `data-right`. On the PC-1460 `shift` is the upper SHIFT. The core has no `lock` key yet.

Left out: SHARP, "POCKET / PORTABLE / SCIENTIFIC COMPUTER PC-14xx".
Known differences: no sockets or contrast wheel: not on the front.

## PC-2500 body: `build_svg_2500.py`

Models: 2500, 2500jp (the Japanese PC-2500), 2500s
Sources: scan of an export PC-2500 (pocket.free.fr); PC-2500 Service Manual, August 1985 (p. 1 keyboard and display figure, p. 12-13 key board, p. 22 parts guide with the Japanese and the export keyboard, p. 24 parts list); PC-2500 Instruction Manual EN (p. 15-18 keys, switches, display); the ROM's key tables (PC-1403-ROM-Dev, PC2500-R1, 851C-86A7).
Measured: body, windows, panel, keys and their print, dot grid (pitch 1.47 scan px = 0.68 mm, as the service manual says; text starts at dot column 6), CAPS and RUN as lit on the scan.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| all | Which indicators exist: BUSY, CAPS, カナ, DEF, RUN, PRO | Service manual p. 1 draws all six; the instruction manual's figure (export) omits カナ. One LCD part number for both markets, so カナ is on the export glass too | high | photo of a display with every segment on |
| all | Places of BUSY, カナ, DEF, PRO (about ±4 dots) | interpolated between the measured CAPS and RUN by both manuals' figures | medium | the same photo |
| 2500 | Paper-feed key's sign (torn paper with an arrow) | scan too coarse, drawn after the service manual's figure | high | close-up |
| all | LOW BATTERY lamp drawn unlit dark red, the lamps in CAPS and カナ unlit dark green | service manual: CAPS and カナ LEDs green; red seen on the scan | high | - |
| all | Faceplate positions: PRINT at the dot (off), REMOTE OFF, POWER ON | sliders not clear on the scan, chosen as the plain state | medium | taste |
| 2500s | The whole model: the Japanese PC-2500 with another name | No picture found (one eBay listing exists, 357699336742, it could not be opened). The database has only its year, 1985, and its body. What sets a 2500S apart from a Japanese PC-2500 is unknown | low | the eBay listing's pictures |
| 2500jp, 2500s | カナ key right of CAPS; switch names プリンタ, リモート, 電源; ローバッテリー | service manual p. 12 and p. 22, for the Japanese PC-2500 | high (for the Japanese PC-2500) | photo |
| 2500jp, 2500s | Signs and kana of each key | ROM tables for the Japanese model; they correct misprints of the manual's figure (S for $, フ for オ, カ for リ, 0 and . missing) | high (what the key types) | photo |
| 2500jp, 2500s | Small ァ ィ ゥ ェ ッ and ゛ printed on 3, E, 4, 5, Z and : | the ROM has them with SHIFT; the figure shows only those of 6-9 | medium | photo |
| 2500jp, 2500s | No @ on the ^ key and no ` on the ¥ key | the ROM gives them with SHIFT, the figure prints neither | medium | photo |
| 2500jp, 2500s | PROGRAM, WRITE, SYSTEM, ... and P / OFF / ON stay English; PLOTTER PRINTER too | the panel is a part of its own in Japan, its words are in no figure | low | photo |

Left out: maker's name, "PORTABLE COMPUTER PC-2500". The four-colour badge stays: it stands for the plotter's pens.
Known differences from the real machine: the plotter's inside is simplified; the CLS key's red print is drawn fresh (worn on the scan).

## PC-1100 body: `build_svg_1100.py`

Models: 1100, el6300, pa500
Sources: scans of the PC-1100 and PA-500 (pocket.free.fr); photos of a PC-1100 from near, 4096 px, unlit indicators visible: https://rswartz.blogspot.com/2024/10/sharp-pc-1100-very-basic-pocket.html ; EL-6300 Operation Manual (cover photo, p. 3 key layout): https://www.sharppocketcomputers.com/4HK7JnFJDuVm/Op/el6300_op_manual.pdf
Measured: all keys and print of the 1100 and the pa500; the glass with 5 x 7 cells, underline cursor in the 7th row, and the full row of indicators (left arrow, TEL, SCDL, NOTE inverted, SHIFT, SML, BUSY, M, E, right arrow), which the EL-6300's figure shows alike.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| 1100, el6300 | Black slightly violet, softer than on the scan | the scan has a strong violet cast, the photos show nearly neutral black | medium | daylight photo |
| el6300 | Same colours as the PC-1100 | the manual's cover photo is black and white, its grey values agree | medium | colour photo |
| el6300 | COMP in place of BASIC, all other print equal | figure and cover photo | high | - |
| pa500 | Same indicators as the PC-1100, in English | none is lit on the scan, nothing found online; the keys are 記号, スケジュール and 小文字, so the Japanese glass may well have other words, and one for kana | low | PA-500 with its display on, or its manual |
| pa500 | Same upper body, dot grid and window as the 1100 | the scans agree within 1 % | high | - |
| all | Faceplate positions: CAL·RUN and ON | as on the PC-1100's scan | high | - |
| all | Ids: the flap's ENTER is `enter-flap`, the upper cursor keys `up-panel` and `right-panel`, the PA-500's kana block `roman-a` ... | no key table exists | - | - |

Left out: maker's name, "POCKET COMPUTER PC-1100", "PA-500". POCKET DB stays on the pa500: remove it if you count it as a product name (one line in display()). pa500 is called Calc-U-500, el6300 Calc-U-6300.
Known differences from the real machine: the letters on the flap are Helvetica instead of an Optima-like face, the PA-500's fat outline letters are a slanted Helvetica; the leather's creases are left out; the scans' shear is taken out. The angled SHIFT and ENTER have the rectangle of their labelled part as hit area.

## PC-E500 family: `build_svg_e500.py`

Models: flat body: e500, e500j, e500bl (= PC-E500PJ), e550, 1480u, 1490u, 1490uii; hinged body: e500s, e650, u6000.

Sources:
- Flat scans, lit: pocket.free.fr (PC-E500, E500J, E500S, E550, E650, U6000).
- Photos from the front, about 2000 pixels wide, `http://www.jibunde.com/pokecom/gazo/max/<model>_front.jpg` with PC-1480U, PC-1490U, PC-1490UII, PC-E500-BL, PC-E500 (the Japanese one), PC-E500S, PC-E550, PC-E650, PC-U6000. The site's pages no longer show the pictures (their database is down), the files are still there; the names are from the pages' copies on web.archive.org.
- PC-1490U, eight photos: https://auctions.yahoo.co.jp/jp/auction/s1231237646
- LCD wiring diagram with every indicator: https://pockemul.com/wp-content/uploads/2019/10/pce500_service_manual.pdf (page 13) and .../pce500s_service_manual.pdf. Symbol table: .../pce500_tech_manual.pdf (page 35).

Measured: key grids, labels, bezel, window and dot grid on the scans (E500J for the flat body, E650 for the hinged one); the dot grid was fitted to the lit text. The indicators and their order are certain (service manuals). The labels of every model were read on its own picture.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| all flat | Exact places and widths of the indicators | The unlit ones show faintly on the E550 scan; カナ, 小文字, E and BATT are too faint there for their edges, spaced as in the service manual's drawing | medium | Photo with every indicator lit: display check of the service software (menu 1) |
| all hinged | Places of the indicators except DEG and RUN | The flat glass's places, scaled by 1.023 between the lit DEG and RUN of the E650 scan; CAPS agrees with a photo to about 12 units | medium | Same |
| all flat | Vertical dot pitch 6.73 | The fits on three scans gave 6.72 to 6.87 | medium | Photo of a full screen |
| all | LOGIC, ASMBL, TEXT and Sign left out | The service manuals call them "not used"; the glass may still have them | high | Same display check |
| all | Colour of the glass switched off | Between the photos (light green) and the scans (dark green); the scans' yellowish indicator strip over a bluish dot field, seen when lit, is not drawn | medium | Eye |
| 1480u | No captions above PF1 to PF5 | The one photo shows none, though all other print is readable | medium | A second photo; no 1480U scan was found |
| 1480u, 1490u, 1490uii | Colours of body, keys and print | The photos differ in white balance; body as the PC-E500's, function keys and side keys a lighter grey, rules beside the window dimmer | medium | A flat scan |
| 1480u, 1490u, 1490uii | x->M, RM and M+ in pale blue | They look between blue and white on the photos | low | A flat scan |
| e500bl | Body colour #3b4b4d, a dark blue-green | One photo, corrected by the same site's photo of the PC-E500; Wikipedia says "blue" | low | Another photo in daylight |
| e500bl | Name on the plate Calc-U-E500 | The machine says PC-E500 as well | high | - |
| u6000 | Body lighter and keys darker than on the PC-E650 | Its scan; the second photo is too dark to decide | medium | Two machines side by side |
| u6000 | ANS in the yellow of the shift symbols (white on the PC-E650) | The scan | medium | Photo |
| hinged | Catch at the upper left with a small outlined triangle | Seen on two pictures, its purpose is a guess (the lid's catch) | medium | A machine |
| all | Dots below the window: one per 5 columns, larger per 10 | Spacing measured on the scans, the first dot placed at column 1 | medium | Close-up |

Left out: maker's name, the "PJ" sticker (Pokecom Journal) of the E500-BL, the co-op logo with its UNIV of the 1480U and 1490U (another organisation's logo). UNIV. TOOL (1490UII, U6000) is drawn as a slogan.

Known differences from the real machine: the lid of the hinged body is only seen as a dark edge (open, it stands above the plate with a list of commands); ENTER's key rectangle is the box around its L, so its upper left corner is active too; the "64KB" and ENGINEER SOFTWARE lettering is a stretched Helvetica instead of the real wide square face.

## PC-E200 / PC-E220 / PC-G801 to G830S: `build_svg_g800.py`

Models: e200, e220, g801, g802, g811 (body 1: ribs on top, name panel); g803, g813, g805, g815, g820, g830, g820s, g830s (body 2: system bus lid at the right)

Sources:
- Flat scans: https://pocket.free.fr (e200, e220, g801, g802, g803, g805, g820)
- Photos of PC-E200, E220, G801, G815, G820: https://rswartz.blogspot.com/2024/11/sharps-g-series-end-of-line.html
- Front photos of PC-G811, G813, G815, G830 (and G803, G805, G820, G802 to compare): https://www.jibunde.com/pokecom/gazo/max/PC-G811_front.jpg, and so on for each model
- Small photo of the PC-G813: http://retropc.net/ohishi/museum/pcg813.htm
- PC-E220 service manual (display check p. 7, LCD diagram p. 9): https://pockemul.com/wp-content/uploads/2019/10/pce220_service_manual.pdf
- PC-E220 operation manual (display p. 10): https://pockemul.com/wp-content/uploads/2024/10/PCE220_OM_EN_OCR.pdf
- Sharp-Family database: languages and years

Measured: keys and print of all models but g820s and g830s; colours of e200, e220, g801, g802, g803, g805, g820 (scans); slogans and tags of g811, g813, g815, g830 (photos). The E220's
indicators are certain (service manual): BUSY CAPS カナ 小 2ndF DE G RAD CONST M E BATT / RUN PRO CASL TEXT STAT PRINT.

| Model | Guess | Why / derived from | Sure? | How to check |
|---|---|---|---|---|
| g820s, g830s | Same plates as g820, g830, only the name differs | No picture found; the database gives only a CPU revision | medium | any photo |
| g811, g813, g815, g830 | Body colours are those of the scans of g802, g803, g805, g820 | The photos agree in kind, but their light differs from shot to shot (the G820 looks blue-grey, the G830 beige) | medium | flat scan, or both machines side by side |
| g811 | Colour of the blue slogan; gold of the print as on the G802 scan | The photo is lighter and warmer than the scans | medium | flat scan |
| g813 | Orange-gold of print and slogan | Photo, darkened to match the G803 scan | medium | flat scan |
| g830 | Colours of the print as on the G820 | The photo is out of focus at the right and warm | medium | flat scan |
| e200, g801 to g830s but g815 | Indicators and their places are those of the E220 | Same LCD layout assumed; the scans confirm DEG and RUN, the photos of G803 and G830 also CAPS | medium | display check on a machine |
| g815 | Indicators of the E220 with RUN, PRO, PRINT a little aside | Read on the photo, where all segments show faintly | high | - |
| g801 | Faint line under the display "MEMORY SAFE GUARD / AUTO POWER OFF" | Barely legible on the scan | medium | close photo |
| all | Glass position, up to 8 units off | It lies deeper than the plate and moves between the scans; their mean is used | medium | photo straight from above |
| all | Colours of the LCD, lit and unlit | The scans are too dark | medium | photo in daylight |
| all but e220 | Shape of the small white marks beside keys: 「 」 、 。 ・ | Read on the E200 and G815 photos | high | - |
| all | Typefaces of the slogans; PROGRAM FILE and GRAPHIC are drawn as strokes | Nearest font, or by eye | high (text), medium (shape) | - |

Left out: maker's logo, "POCKET COMPUTER PC-...", the small battery nub on the BATT sign, the edge of the bus cover that
sticks out at the right of body 1.

Known differences from the real machine: RESET is a hole, not a key; the raised letters of CONTRAST are flat; the ribs are plain
stripes; the letters and digits on the keys are a little heavier and narrower than the real ones.
