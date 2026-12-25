"""The Sharp faceplates' real headers, for the generators' option --real: the maker's name and the machine's, as printed on
the machine, in the place of the Calc-U name. For looking at and comparing; the emulators show the Calc-U name.

HEADERS holds them in pixels of flat scans 640 wide (the few without a scan: their sister's, the comment says so). A
generator calls draw() where it draws its own name and draws that only when draw() returns False.
"""
from platekit import label, path, rect
from svgkit import ink_text

wanted = None        # the model whose real header is drawn (--real), else None

POCKET, SCIENTIFIC, PORTABLE = "POCKET COMPUTER", "SCIENTIFIC COMPUTER", "PORTABLE COMPUTER"
FINANCE = "Business/Financial Computer"
ASPECT = 6.9         # the maker's name: its width to its height


def line(maker, y, *texts, cap=5.9, k=4.05, **more):
    """A header in one line: the maker's name (x0, x1, y of its middle), then texts (text, x0, x1), their middle at `y`,
    their capitals `cap` high; `k` canvas units to a pixel."""
    return dict(maker=maker, texts=[(t, a, b, y, cap) for t, a, b in texts], k=k, **more)


HEADERS = {
    # the PC-1401's body
    "1401": line((85, 161, 21.5), 24, (POCKET, 174, 256), ("PC-1401", 263, 294), k=4.025),
    "1402": line((85, 161, 20.5), 22, (POCKET, 174, 257), ("PC-1402", 262, 295), k=4.025),
    "1403": line((84, 160, 21), 23.5, (POCKET, 173, 255), ("PC-1403", 261, 292), k=4.025),
    "1403h": line((84, 160, 22.5), 24, (POCKET, 174, 256), ("PC-1403H", 260, 299), k=4.025),
    "1421": line((86, 161, 22.5), 24, (FINANCE, 174, 305), ("PC-1421", 317, 352), k=4.025),
    "el5500": line((86, 161, 21.5), 23.5, (SCIENTIFIC, 175, 263), ("EL-5500", 273, 305), k=4.025),
    "el5500ii": line((85, 160, 20), 22.5, (SCIENTIFIC, 174, 262), ("EL-5500II", 272, 313), k=4.025),
    "el5500iii": line((84, 160, 22.5), 24.5, (SCIENTIFIC, 172, 261), ("EL-5500III", 270, 307.5), k=4.025),
    "el5510": line((86, 162, 22.5), 24, (FINANCE, 174, 305), ("EL-5510", 317, 350), k=4.025),
    "1430": line((84, 160, 24), 26.5, (POCKET, 173, 255), ("PC-1430", 267, 299), k=4.025),
    "el5400": line((85, 160.5, 25), 28, (SCIENTIFIC, 174, 265.5), ("EL-5400", 270.5, 303), k=4.025),
    "1431": line((84, 160, 25), 26.5, (POCKET, 173, 255), ("PC-1431", 267, 297), k=4.025),
    "1404g": line((84, 160, 20.5), 23, (POCKET, 173, 256), ("PC-1404G", 260, 297), k=4.025),
    "1405g": line((84, 160, 24.5), 27, (POCKET, 173, 255), ("PC-1405G", 267, 306), k=4.025),
    "1415g": line((84, 160.5, 24.5), 26.5, (POCKET, 174, 256), ("PC-1415G", 269, 307.5), k=4.025),
    "1416g": line((85, 161, 21.5), 24, (POCKET, 174, 256), ("PC-1416G", 260, 298), k=4.025),
    "1416gs": line((85, 161, 21.5), 24, (POCKET, 174, 256), ("PC-1416GS", 260, 300), k=4.025),   # the PC-1416G's
    "1417g": line((66, 141.5, 20.5), 22.5, (POCKET, 155, 232), ("PC-1417G", 236, 272), k=4.025, cap=5.6),
    "1440": line((84, 160, 22), 25, (POCKET, 174, 255), ("PC-1440", 261, 293), k=4.025),
    "1445": line((66, 141.5, 20), 22, (POCKET, 155, 232), ("PC-1445", 236, 269), k=4.025, cap=5.6),
    # the PC-1450's, the PC-1475's and the PC-1360's
    "1450": line((100.5, 171, 24.5), 27, (POCKET, 185, 258), ("PC-1450", 267, 297.5), cap=5.4),
    "el5520": line((99, 170, 25), 27, (SCIENTIFIC, 184, 267), ("EL-5520", 275, 307), cap=5.4),
    "1460": line((98, 169, 22), 24.5, (POCKET, 183, 260), ("PC-1460", 268, 299), cap=5.4),
    "1460j": line((98, 168.5, 22), 24, (PORTABLE, 183, 268), ("PC-1460", 277, 307.5), cap=5.4),
    "1425": line((100, 170.5, 21), 23.5, (POCKET, 183, 260), ("PC-1425", 264, 296), cap=5.4),
    "1425j": line((99, 170, 21.5), 23.5, (POCKET, 182.5, 259), ("PC-1425", 264, 296), cap=5.4),
    "1475": line((83.5, 154, 17.5), 20, (POCKET, 168, 244), ("PC-1475", 252, 282.5), cap=5.4),
    "1475j": line((83.5, 154, 17.5), 20, (POCKET, 168, 244), ("PC-1475", 252.5, 283), cap=5.4),
    "1470u": line((83, 153, 22), 25, (POCKET, 167, 242.5), ("PC-1470U", 250.5, 286), cap=5.4),
    "1350": line((39, 109.5, 23), 26, (POCKET, 123, 200), ("PC-1350", 208, 239), cap=5.4),
    "1350jp": line((39, 109.5, 23), 26, (POCKET, 123, 200), ("PC-1350", 208, 239), cap=5.4),        # the PC-1350's
    "1360": line((38, 108.5, 23), 25.5, (POCKET, 122, 199), ("PC-1360", 204, 235.5), cap=5.4),
    "1360jp": line((37, 107, 23), 25, (POCKET, 121, 198), ("PC-1360", 203, 235.5), cap=5.4),
    "1360k": line((37, 107, 23), 25, (POCKET, 121, 198), ("PC-1360K", 203, 240), cap=5.4),
    "1365": line((34, 105.5, 23), 25, (POCKET, 118, 194.5), ("PC-1365", 203.5, 235.5), cap=5.4),
    "1365k": line((33, 103.5, 23.5), 25.5, (POCKET, 117, 193.5), ("PC-1365K", 202, 239.5), cap=5.4),
    # the PC-1250's, the PC-1246's and the PC-1248's
    "1250": line((42, 138.5, 25.5), 27.5, (POCKET, 157, 257.5), ("PC-1250", 267.5, 310), cap=7.3),
    "1250a": line((39, 135, 25.5), 27, (POCKET, 154, 255), ("PC-1250A", 264.5, 315), cap=7.3),
    "1251": line((42, 137.5, 28), 28.5, (POCKET, 156.5, 257), ("PC-1251", 266.5, 308), cap=7.3),
    "1251h": line((40, 136.5, 27), 28, (POCKET, 155.5, 256.5), ("PC-1251H", 265.5, 315), cap=7.3),
    "1252": line((39, 135, 27), 29.5, (POCKET, 154.5, 256), ("PC-1252", 264, 307), cap=7.3),         # the PC-1252H's
    "1252h": line((39, 135, 27), 29.5, (POCKET, 154.5, 256), ("PC-1252H", 264, 315), cap=7.3),
    "1253": line((38.5, 134.5, 27), 28.5, (POCKET, 153, 254.5), ("PC-1253", 264.5, 307.5), cap=7.3),
    "1253h": line((39, 135, 27.5), 29, (POCKET, 154.5, 256), ("PC-1253H", 264, 315), cap=7.3),
    "1255": line((41.5, 137.5, 26.5), 27.5, (POCKET, 156, 258.5), ("PC-1255", 269.5, 312.5), cap=7.3),
    "1245": line((39.5, 135, 26), 28, (POCKET, 153.5, 256.5), ("PC-1245", 268, 310), cap=7.3),
    "1260": line((39, 134, 27.5), 28.5, (POCKET, 152.5, 254.5), ("PC-1260", 269.5, 308), cap=7.3),
    "1260j": line((38.5, 133.5, 27.5), 28.5, (POCKET, 152, 254.5), ("PC-1260", 266.5, 305), cap=7.3),
    "1261": line((38.5, 134, 27.5), 28.5, (POCKET, 152.5, 254.5), ("PC-1261", 269.5, 306), cap=7.3),
    "1261j": line((38.5, 133.5, 27.5), 28.5, (POCKET, 152, 254.5), ("PC-1261", 266.5, 303.5), cap=7.3),
    "1262": line((40, 134.5, 27), 28.5, (POCKET, 153, 255), ("PC-1262", 269.5, 307.5), cap=7.3),
    "1246": line((40.3, 136.7, 37.7), 40.3, (POCKET, 152.7, 258), ("PC-1246", 269, 313), cap=7.6),
    "1247": line((40.5, 136.5, 36.5), 39.5, (POCKET, 153, 258), ("PC-1247", 269.5, 313.5), cap=7.6),
    "1270": line((33.7, 129, 32.7), 35.3, (POCKET, 143.3, 260), ("PC-1270", 268.3, 314.3), cap=8),
    "1246s": line((29.3, 126, 36.3), 39, (POCKET, 143, 248), ("PC-1246S", 269.3, 316.3), cap=7.6),
    "1248": line((28.7, 125.3, 39.7), 42.7, (POCKET, 144.3, 248.7), ("PC-1248", 260.7, 301.3), cap=7.6),
    "1246db": line((26, 122.3, 39.7), 42.7, (POCKET, 163.7, 259.3), ("PC-1246DB", 265, 318), cap=7.4, db=(139.3, 158.7, 40.3)),
    "1248db": line((28, 124, 39.7), 42.7, (POCKET, 162.3, 258.3), ("PC-1248DB", 265, 317.3), cap=7.4, db=(137.7, 156.7, 40.3)),
    "1150": line((25.3, 121.3, 40.3), 43.3, (POCKET, 160.3, 256), ("PC-1150", 262.7, 302.7), cap=7.4, db=(135.3, 154.7, 41)),
    "1140": line((25.3, 121.3, 40.3), 43.3, (POCKET, 160.3, 256), ("PC-1140", 262.7, 302.7), cap=7.4,
                 db=(135.3, 154.7, 41)),                                                             # the PC-1150's
    # the organizers; the EL-6300's is the PC-1100's
    "1100": line((40.5, 135.5, 32.5), 34, (POCKET, 147, 261.5), ("PC-1100", 269, 313.5), cap=8.2),
    "el6300": line((40.5, 135.5, 32.5), 34, (POCKET, 147, 261.5), ("EL-6300", 269, 313.5), cap=8.2),
    "pa500": line((35.5, 131.5, 33), 34.5, ("PA-500", 145, 183.5), cap=8.2),
    # the PC-E500 family; the PC-1480U and 1490U follow the Japanese PC-E500, as their photos do
    "e500": line((26, 107.5, 23), 26, (POCKET, 122.5, 206.5), ("PC-E500", 215.5, 252), cap=5.7),
    "e500j": line((30.5, 111, 15.5), 18.5, (POCKET, 125.5, 208), ("PC-E500", 216.5, 253), cap=5.7),
    "e500bl": line((30.5, 111, 15.5), 18.5, (POCKET, 125.5, 208), ("PC-E500", 216.5, 253), cap=5.7),
    "e550": line((26.5, 107.5, 16.5), 19.5, (POCKET, 123, 206), ("PC-E550", 215, 249.5), cap=5.7),
    "1480u": line((30.5, 111, 15.5), 18.5, (POCKET, 125.5, 208), ("PC-1480U", 216.5, 256), cap=5.7),
    "1490u": line((30.5, 111, 15.5), 18.5, (POCKET, 125.5, 208), ("PC-1490U", 216.5, 256), cap=5.7),
    "1490uii": line((30.5, 111, 15.5), 18.5, (POCKET, 125.5, 208), ("PC-1490UII", 216.5, 261), cap=5.7),
    "e500s": line((62.5, 136, 17), 19.5, (POCKET, 150, 225), ("PC-E500S", 234.5, 270.5), cap=5.3),
    "e650": line((65, 138, 21), 23.5, (POCKET, 152, 227), ("PC-E650", 236, 268), cap=5.3),
    "u6000": line((62.5, 136, 20.5), 23, (POCKET, 149.5, 224), ("PC-U6000", 233.5, 270), cap=5.3),
    # the PC-G800 family and the PC-G850
    "e200": line((57.5, 132, 32.5), 35, (POCKET, 145.5, 221.5), ("PC-E200", 232, 263.5), cap=5.5),
    "e220": line((54, 129.5, 39.5), 42, (POCKET, 144, 222), ("PC-E220", 231, 263.5), cap=5.5),
    "g801": line((59, 133.5, 33), 36, (POCKET, 147.5, 223.5), ("PC-G801", 232.5, 264.5), cap=5.5),
    "g802": line((56.5, 130.5, 32), 35, (POCKET, 144.5, 221), ("PC-G802", 229, 262.5), cap=5.5),
    "g811": line((54.3, 128.7, 31), 33.3, (POCKET, 142.7, 219.3), ("PC-G811", 228, 259.3), cap=5.5),
    "g803": line((41, 115.5, 37), 39.5, (POCKET, 124.5, 202), ("PC-G803", 211, 244.5), cap=5.5),
    "g813": line((41, 115.5, 37), 39.5, (POCKET, 124.5, 202), ("PC-G813", 211, 243), cap=5.5),
    # the EL-5103, a calculator upright
    "el5103": line((55.6, 242, 35.8), 66.8, ("EL-5103", 313, 424), k=2.0375, cap=18),
    "el5103s": line((53.4, 241.5, 35), 67.3, ("EL-5103S", 310, 437.5), k=2.0375, cap=18),
    # the PC-1280's lid
    "1280": line((50.4, 144.4, 265.6), 268.2, (POCKET, 163, 265.4), ("PC-1280", 271.2, 312), k=2592 / 640, cap=7.3),
    "1280j": line((52, 145.4, 254), 256.6, (POCKET, 163.7, 265.4), ("PC-1280", 271.7, 312), k=2592 / 640, cap=7.3),
    "1285": dict(maker=(49.4, 143.3, 22.3), k=2592 / 640, texts=[]),        # its name is on the lid's foot, see the generator
    "2500": dict(maker=(44.6, 121.5, 199), k=4.05, texts=[(PORTABLE, 44.6, 120, 211.7, 5.2), ("PC-2500", 124.7, 152.5, 211.7, 5.2)]),
}
HEADERS["2500jp"] = HEADERS["2500"]
HEADERS["2500s"] = HEADERS["2500"] | dict(texts=[(PORTABLE, 44.6, 120, 211.7, 5.2), ("PC-2500S", 124.7, 157, 211.7, 5.2)])
for _m in ("g805", "g815", "g820", "g820s", "g830", "g830s"):      # the machine's name in two lines
    HEADERS[_m] = dict(maker=(42, 116.7, 51), k=4.05, texts=[
        (POCKET, 127.3, 206.5, 46.3, 5.4), (f"PC-{_m.upper()}", 127.3, 161.5 + 4 * _m.endswith("s"), 54.4, 5.4)])
for _m, _x in (("g850", 257), ("g850s", 261.7), ("g850v", 261.7), ("g850vs", 266)):
    HEADERS[_m] = line((43, 124.7, 42.7), 45, (POCKET, 135.3, 218.7), (f"PC-{_m.upper()}", 221, _x), cap=5.6)
for _m in ("1211", "1210", "1212"):
    HEADERS[_m] = dict(maker=(512.4, 586.7, 46), k=4.05, badge=None if _m == "1212" else (465, 45, 22), texts=[
        (f"PC-{_m}", 533.4, 565.5, 57, 5.2), (POCKET, 512, 586.7, 64.3, 5.2)])
HEADERS |= {
    "el5100": dict(maker=(48.6, 123, 50.4), k=4.05, badge=(148.5, 44, 23), texts=[("EL-5100", 61.4, 110.6, 63.3, 6, 700)]),
    "el5101": dict(maker=(48, 121.8, 50.4), k=4.05, badge=(148.5, 44, 23), texts=[("EL-5101", 60, 110.6, 63.3, 6, 700)]),
    "el5100s": dict(maker=(60.4, 143.7, 43), k=4.05, texts=[("EL-5100S", 73, 131, 59, 7.6)]),
    "el5102": dict(maker=(48, 122.3, 50.4), k=4.05, badge=(150, 44, 23), texts=[("EL-5102", 50, 95, 68, 6, 700)]),
}
for _m, _name, _x in (("1500", "PC-1500", 0), ("1500j", "PC-1500", 0), ("1500d", "PC-1500", 0), ("1500a", "PC-1500A", 2.5),
                      ("1501", "PC-1501", 0)):
    HEADERS[_m] = dict(maker=(518, 600.8, 50.2), k=6.25, texts=[
        (_name, 542.3 - _x, 576 + _x, 66.6, 5.7), (POCKET, 518.5, 600.5, 77.5, 5.7)])
HEADERS["1600"] = dict(maker=(481.7, 564.5, 32.4), k=6.25, texts=[(POCKET, 461, 545, 71.7, 6.2), ("PC-1600", 554, 586, 71.7, 6.2)])
HEADERS["1600k"] = dict(maker=(481.7, 564.5, 32.4), k=6.25, texts=[
    (PORTABLE, 429.7, 522.6, 71.7, 6.2), ("PC-1600K", 526.3, 564, 71.7, 6.2)])
# ELSI MATE, the maker's calculators of the time: `mark` (x0, y0, x1, y1) the maker's emblem, `elsi` (x0, x1, y, cap)
HEADERS["1201"] = dict(maker=(397, 555.8, 59), k=2.03125, mark=(72.9, 197.4, 137, 249.2), elsi=(150.9, 279, 212.3, 18.7), texts=[
    (POCKET, 370.4, 556.3, 85.7, 13.2), ("PC-1201", 150.9, 249, 238, 15.5)])
HEADERS["1200"] = dict(maker=None, k=2.03125, mark=(72.9, 197.4, 137, 249.2), elsi=(150.9, 279, 212.3, 18.7), texts=[
    ("PC-1200", 150.9, 253, 238, 15.5)])
HEADERS["1300s"] = dict(maker=(53.2, 160.6, 378.5), k=2.03125, mark=(46, 132, 101.6, 177.5), elsi=(28.4, 118.7, 220, 14), texts=[
    (POCKET, 188.4, 343.3, 380, 11), ("PC-1300S", 31.7, 116, 242, 12)])
HEADERS["1300"] = HEADERS["1300s"] | dict(texts=[(POCKET, 188.4, 343.3, 380, 11), ("PC-1300", 36, 111.7, 242, 12)])   # the 1300S's


def option(parser):
    """The option --real of a generator with a command line of its own."""
    parser.add_argument("--real", action="store_true", help="the maker's name and the machine's in the place of the Calc-U name")


def choose(args):
    """Take in the command line's --real and --model."""
    global wanted
    wanted = args.model if args.real else None


def sharp(x0, x1, y, fills, rim=None):
    """The maker's name from x0 to x1, its middle at `y`: `fills` one over the other, `rim` (colour, width) under them."""
    h = (x1 - x0) / ASPECT
    if rim:
        ink_text(x0, x1, y - h / 2, y + h / 2, "SHARP", rim[0], stroke=rim[1])
    for fill in fills:
        ink_text(x0, x1, y - h / 2, y + h / 2, "SHARP", fill)


def el_badge(x, y, size, ground, ink="#28368c"):
    """The maker's blue sign for a calculator with a liquid crystal display: keys, and a tall figure beside them."""
    s = size / 22
    path("M0,4 H14.5 V0 H22 V22 H0 Z", fill=ground, at=(x, y), scale=s)
    path("".join(f"M2.6,{v} h3 v3 h-3 Z " for v in (6.2, 11.3, 16.4)), ink, 0.9, at=(x, y), scale=s)
    path("".join(f"M7.2,{v} h3.8 v3.8 h-3.8 Z " for v in (5.8, 10.9, 16)), fill=ink, at=(x, y), scale=s)
    path("M12.2,5.8 H16.8 V2 H20 V20 H12.2 V16 H16 V9.6 H12.2 Z", fill=ink, at=(x, y), scale=s)


def emblem(box, ink):
    """The maker's emblem: a filled box, its name in a gap below the middle."""
    x0, y0, x1, y1 = box
    h = y1 - y0
    rect((x0, y0, x1, y0 + 0.49 * h), fill=ink)
    rect((x0, y0 + 0.72 * h, x1, y1), fill=ink)
    sharp(x0, x1, y0 + 0.605 * h, [ink])


def draw(maker, text=None, at=None, rim=None, badge="#b9bfcb", panel=None, db=None):
    """The wanted model's header; False when it is not wanted. `maker`: the ink of the maker's name, or several, one over
    the other; `text` that of the other print; `at`: where the maker's name begins and its middle, on the canvas (default:
    as on the scan); `badge` the ground of the blue sign, `panel` the ink of the emblem and what stands by it, `db` of DB."""
    if wanted is None:
        return False
    h = HEADERS[wanted]
    k, m = h["k"], h["maker"]
    fills = [maker] if isinstance(maker, str) else maker
    text = text or fills[0]
    dx, dy = (at[0] - m[0] * k, at[1] - m[2] * k) if at else (0, 0)
    if m:
        sharp(m[0] * k + dx, m[1] * k + dx, m[2] * k + dy, fills, rim)
    for t, x0, x1, y, cap, *weight in h["texts"]:
        ink = panel if panel and t.startswith("PC-") else text
        label((x0 + x1) / 2 * k + dx, y * k + dy, t, cap * k, ink, width=(x1 - x0) * k, weight=weight[0] if weight else 400)
    if h.get("badge"):
        x, y, size = h["badge"]
        el_badge(x * k + dx, y * k + dy, size * k, badge)
    if "db" in h:
        x0, x1, y = h["db"]
        label((x0 + x1) / 2 * k + dx, y * k + dy, "DB", 13 * k, db, width=(x1 - x0) * k, family="cond", stroke=1)
    if "mark" in h:
        emblem([v * k for v in h["mark"]], panel)
        x0, x1, y, cap = h["elsi"]
        label((x0 + x1) / 2 * k, y * k, "ELSI MATE", cap * k, panel, width=(x1 - x0) * k, weight=700)
    return True
