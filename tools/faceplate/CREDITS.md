# What the faceplates were drawn after

The faceplates are drawn by the generators; no third-party picture is in this repository or in a product. These are the pictures
and manuals the generators' geometry, colours and print were measured on or compared with. Thanks to everyone who scanned,
photographed and published them; the rights stay with them. What is guessed beyond them is in
`products/calc-u-1600/docs/developer/Faceplate-Guesses.md`.

A new model gets its row here with the generator, a picture its address or, for a private one, whose it is.

## Collections

| Short | Source | What |
|---|---|---|
| **PF** | [pocket.free.fr](http://pocket.free.fr/html/sharp/sharp_e.html) | flat scans, 640 pixels wide, most with a lit display: the main source of most models. Page `html/sharp/<model>_e.html`, picture `images/sharp/<model>.jpg` |
| **JB** | [jibunde.com](https://www.jibunde.com/pokecom/) (自分でドットコム) | front photos, about 2000 pixels wide: `https://www.jibunde.com/pokecom/gazo/max/<MODEL>_front.jpg` |
| **OH** | [retropc.net/ohishi/museum](http://retropc.net/ohishi/museum/) (シャープ博物館) | photos of the Japanese models |
| **DH** | [digihori.jimdofree.com](https://digihori.jimdofree.com/) | photos, key matrices and display memory of Japanese models |
| **RS** | [rswartz.blogspot.com](https://rswartz.blogspot.com/) | close photos of the PC-1100 and the PC-E200/G800 series |
| **SPC** | [sharppocketcomputers.com](https://sharppocketcomputers.com/) | photos, service manuals, operation manuals, brochures |
| **PE** | [pockemul.com](https://pockemul.com/) | service and operation manuals |
| **AL** | [albillo.hpcalc.org](https://albillo.hpcalc.org/) | photos (PC-1350, PC-1360), the PC-1211 manual |
| **MU** | [Ernst Mulder's Calculator Museum](https://calculator-museum.nl/) | flat scans of the PC-1350 and PC-1360 |
| **TH** | [thimet.de](https://www.thimet.de/CalcCollection/) | photos of the PC-1211 and PC-1360 |
| **WC** | [Wikimedia Commons](https://commons.wikimedia.org/) | photos, author and licence at the model |
| **Patrick Zumstein** | sent to the maintainer | photos of the PC-1475 and the Japanese PC-1350 |
| **own** | the maintainer | private scans and photos of the machines |

Manuals without an address are Sharp's own, from the maintainer's collection of scans.

## Calc-U-1600, `products/calc-u-1600/faceplate/`

| Generator | Models | Drawn after |
|---|---|---|
| `build_svg_1500.py` | PC-1500, 1500A | own: 600 dpi flatbed scans of both; the app's own earlier artwork (geometry) |
| | PC-1500J, 1501 | PF; [auction photo of a boxed PC-1501](https://auctions.yahoo.co.jp/jp/auction/x1237338312) |
| | PC-1500D | JB `PC-1500D`; [Wikipedia](https://en.wikipedia.org/wiki/Sharp_PC-1500) on the model |
| `build_svg_1600.py` | PC-1600 | own: 600 dpi flatbed scan; the app's own earlier artwork (geometry) |
| | PC-1600K | PF `pc-1600k`; two photos from www.casio880.com (`806-PC-1600K-1.jpg`, `846-PC-1600K-1.jpg`) |
| `build_svg_1211.py` | PC-1210, 1211, 1212 | PF; [PC-1211 manual](https://albillo.hpcalc.org/publications/SHARP%20Book%20-%20PC-1211%20Instruction%20Manual.pdf) p. 12 (AL); [photo](https://www.thimet.de/CalcCollection/Calculators/Sharp-PC-1211/Contents.htm) (TH) |
| `build_svg_5100.py` | EL-5100, 5100S, 5101, 5102 | PF; [EL-5100 manual](http://striegels.com/alan/sharp/Sharp%20EL-5100%20Instruction%20Manual.pdf) p. 71; WC [EL-5100](https://commons.wikimedia.org/wiki/File:Sharp_EL-5100_calculadora_cient%C3%ADfica_Museo_Pedag%C3%B3gico_Colombiano.jpg), MuseoPedagogicoUPN, CC BY-SA 4.0 |
| `build_svg_5103.py` | EL-5103, 5103S | PF; the EL-5100 manual for the indicators; [rskey.org](https://rskey.org) |
| `build_svg_1200.py` | PC-1200 | JB `PC-1200` |
| | PC-1201 | PF; [PC-1201 manual](https://archive.org/details/sharp_pc1201_instruction_manual) pp. 9, 28; for comparison [John Wolff's photos](https://johnwolff.id.au/calculators/Sharp/PC1201/PC1201.htm) |
| | PC-1300S | JB `PC-1300S`; [rskey.org](https://rskey.org); [manual, excerpt](https://www.manualslib.com/manual/3937133/Sharp-Pc-1300.html) |
| | PC-1300 | no picture: the PC-1300S |
| `build_svg_1246.py` | PC-1246, 1247, 1270 | PF; PC-1246/1247 service manual; SPC [PC-1270 service manual](https://www.sharppocketcomputers.com/4HK7JnFJDuVm/Service/pc1270_service_manual.pdf), [brochure](https://www.sharppocketcomputers.com/4HK7JnFJDuVm/Lit/pc1270_lit.pdf) |
| `build_svg_1248.py` | PC-1246S, 1248, 1246DB, 1248DB, 1150 | PF; PC-1246S/1248 operation manual pp. 8-12; PC-1248 service manual p. 1 |
| | PC-1140 | no picture: the PC-1150 and the PC-1246DB |
| `build_svg_1100.py` | PC-1100, PA-500 | PF; RS [PC-1100](https://rswartz.blogspot.com/2024/10/sharp-pc-1100-very-basic-pocket.html) |
| | EL-6300 | SPC [operation manual](https://www.sharppocketcomputers.com/4HK7JnFJDuVm/Op/el6300_op_manual.pdf), cover and p. 3 |
| `build_svg_e500.py` | PC-E500 (both), E500S, E550, E650, U6000 | PF; JB; PE [PC-E500 service manual](https://pockemul.com/wp-content/uploads/2019/10/pce500_service_manual.pdf) p. 13, [PC-E500S's](https://pockemul.com/wp-content/uploads/2019/10/pce500s_service_manual.pdf), [technical manual](https://pockemul.com/wp-content/uploads/2019/10/pce500_tech_manual.pdf) p. 35 |
| | PC-E500-BL, 1480U, 1490U, 1490UII | JB; PC-1490U also [auction photos](https://auctions.yahoo.co.jp/jp/auction/s1231237646) |
| `build_svg_g800.py` | PC-E200, E220, G801, G802, G803, G805, G820 | PF; JB (G802, G803, G805, G820); RS [G series](https://rswartz.blogspot.com/2024/11/sharps-g-series-end-of-line.html); PE PC-E220 [service manual](https://pockemul.com/wp-content/uploads/2019/10/pce220_service_manual.pdf) pp. 7, 9 and [operation manual](https://pockemul.com/wp-content/uploads/2024/10/PCE220_OM_EN_OCR.pdf) p. 10 |
| | PC-G811, G813, G815, G830 | JB; G815 also RS; G813 also [OH](http://retropc.net/ohishi/museum/pcg813.htm) |
| | PC-G820S, G830S | no picture: the PC-G820 and G830 |
| `build_svg_g850.py` | PC-G850, G850S, G850V, G850VS | PF (G850V); JB (all four); PE [PC-G850V manual](https://pockemul.com/wp-content/uploads/2019/10/PC-G850VOCR2.pdf) pp. 20-21; [Sharp's page of the PC-G850VS](https://jp.sharp/calc/product/pcg850vs/) |

## Calc-U-1600, `products/calc-u-1600/sc61860/faceplate/`

| Generator | Models | Drawn after |
|---|---|---|
| `build_svg.py` | PC-1401, 1402, 1403, 1403H | own: photos of the machines and close-ups of their displays |
| | PC-1403H, the 32KB badge | its shapes are adapted from "Sharp PC-1403H", an SVG by Rick Swartz (2026), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); recoloured after own photos |
| | PC-1421 | a photo (origin not recorded); PF for comparison |
| | EL-5500, 5500II, 5500III, 5510 | PF |
| `build_svg_1250.py`, `build_svg_1252.py` | PC-1245, 1250, 1250A, 1251, 1251H, 1252H, 1253, 1253H, 1255 | PF; SPC [PC-1245](https://sharppocketcomputers.com/images/pc1245_lg.jpg), [PC-1252H](https://sharppocketcomputers.com/images/pc1252h.jpg); WC [PC-1251](https://commons.wikimedia.org/wiki/File:Sharp_PC_1251.jpg), Mspecht, CC0, and [PC-1251](https://commons.wikimedia.org/wiki/File:Sharp_PC-1251_Tietokonemuseo.jpg), MKFI, public domain; PC-1250/1251 service manual p. 10, PC-1245 and PC-1251 operation manuals p. 11, PC-1251H/1252H supplement p. 6 |
| | PC-1252 | no picture: the PC-1252H and the PC-1253 |
| `build_svg_1261.py` | PC-1261 | own: photos of the front, the lit display and the SHIFT key |
| | PC-1260, 1261 (Japanese), 1262 | PF |
| | PC-1260 (Japanese) | JB `PC-1260`; the PC-1261 (Japanese) |
| `build_svg_1280.py` | PC-1280 (both), 1285 | PF; SPC [PC-1280 service manual](https://sharppocketcomputers.com/4HK7JnFJDuVm/Service/pc1280_service_manual.pdf) p. 10, brochures `Lit/pc1280_lit.pdf`, `Lit/pc1285.pdf`; [OH](http://retropc.net/ohishi/museum/pc1285.htm) |
| `build_svg_1360.py` | PC-1360 | [MU](https://calculator-museum.nl/calculators/sharp-pc1360-body.html) (the geometry); PF; AL [photo VA360](https://albillo.hpcalc.org/pictures/SHARP%20Picture%20VA360%20-%20SHARP%20PC-1360%20-%20DSC02356.jpg); [TH](https://thimet.de/CalcCollection/Calculators/Sharp-PC-1360/Sharp-PC-1360-M.JPG); [Centre for Computing History](https://www.computinghistory.org.uk/det/5004/Sharp-PC-1360/); [PocketGriffon](https://pocketgriffon.hatenablog.com/entry/2021/09/27/231341) (the lit display); operation manual (display figure) |
| | PC-1350 | [MU](https://calculator-museum.nl/calculators/pictures/sharp-pc1350.jpg); PF; [Crypto Museum](https://cryptomuseum.com/pc/sharp/pc1350/); AL photos VA355 to VA357; WC [PC-1350](https://commons.wikimedia.org/wiki/File:Sharp_PC-1350.jpg), Frcoe, public domain; [ht-deko.com](https://ht-deko.com/pc1350/); instruction and service manuals |
| | PC-1350 (Japanese) | Patrick Zumstein: a photo of the machine |
| | PC-1360 (Japanese) | PF `pc-1360k`, which shows this model; [DH](https://digihori.jimdofree.com/index/1360-1360k/) |
| | PC-1360K | [DH](https://digihori.jimdofree.com/index/1360-1360k/); JB `PC-1360K` |
| `build_svg_1365.py` | PC-1365, 1365K | PF; JB `PC-1365` |
| `build_svg_1430.py` | PC-1430, 1431, 1404G, 1405G, 1415G, EL-5400 | PF; OH (PC-1404G, 1405G, 1415G) |
| `build_svg_1440.py` | PC-1416G, 1417G, 1440, 1445 | PF; OH (PC-1416G, 1417G) |
| | PC-1416GS | OH, on its page of the PC-1416G |
| `build_svg_1450.py` | PC-1450, 1460 (both), 1425 (both), EL-5520 | PF; PC-1460 operation manual p. 23, PC-1425 manual (French) pp. 7-8 |
| `build_svg_1475.py` | PC-1475 | Patrick Zumstein: three photos, the front and the lit display |
| | PC-1475 (Japanese), 1470U | PF; [DH](https://digihori.jimdofree.com/index/1470u/) on the PC-1470U's display |
| `build_svg_2500.py` | PC-2500 | PF; service manual (August 1985) pp. 1, 12-13, 22, 24; instruction manual pp. 15-18 |
| | PC-2500 (Japanese), 2500S | no picture: the service manual's keyboard and the ROM's key tables |

The real headers of `--real` (`realname.py`) are measured on PF; on JB for the PC-1200, 1300S, 1360K, 1500D, G811, G813, G815, G830
and the G850 family without the G850V; checked on JB for the PC-1260 (Japanese), E500-BL, 1480U, 1490U and 1490UII.

## Calc-U-59, `products/calc-u-59/faceplate/`

| Generator | Models | Drawn after |
|---|---|---|
| `build_svg_ti59.py` | TI-59 | own: a picture of the machine; the app's own earlier artwork (layout, sizes, colours) |
| | TI-58, 58C | derived from the TI-59's picture; own: a photo of a TI-58C (type and signs of all three) |

## Fonts

TeX Gyre (GUST Font License) and [Noto Sans JP](https://github.com/notofonts/noto-cjk) (SIL Open Font License), see `fonts/`.
