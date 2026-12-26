# Keyboard map

How the keys of your computer's keyboard reach the machine's keys. The
map is the same on the desktop and in the browser. The first tables are for
the PC-1500, PC-1500A and PC-1600; the SC61860 models have
[their own](#the-sc61860-models).
Typing into the faceplate, Paste Text and a preset's typed text follow
the same character rules ([Getting started](02-getting-started.md),
[shared Getting started](../../../library/help/02-getting-started.md)).
"Shift+`X`" in a column of a model means that the machine's own
SHIFT is tapped first, then `X`.

The six-key block above the cursor keys of an extended (PC-style)
keyboard:

| | | |
|:---:|:---:|:---:|
| &nbsp;<br>▲▼ | `CTRL` ¹<br>`RCL` | `DEF`<br>`DEL` |
| `CA`<br>`CL` | `KB II` ¹<br>`SML` | &nbsp;<br>`INS` |

Top line: with Shift held on your keyboard; bottom line: plain.

¹ PC-1600 only; on the PC-1500 and PC-1500A Shift is ignored on this key.

**Tab** → `MODE` (RUN/PRO). **Shift** tapped on its own → `SHIFT` (latched).

**Holding a key.** A key you hold stays down on the machine until you
let go, so the ROM's own repeat works where the ROM has one (on the PC-1500
and PC-1500A, the four cursor keys).

## Special keys

| Key | PC-1600 | PC-1500 / 1500A | Notes |
|---|---|---|---|
| Return / Enter | `ENTER` | `ENTER` | |
| Space | `SPACE` | `SPACE` | |
| ↑ ↓ ← → | `↑` `↓` `←` `→` | `↑` `↓` `←` `→` | Shift ignored |
| Backspace | `BS` | `←` | Shift ignored |
| Tab | `MODE` | `MODE` | |
| F1 – F6 | `F1` – `F6` | `F1` – `F6` | Shift ignored |
| Forward Delete | `CL` | `CL` | Mac laptop: fn+Delete |
| Shift+Forward Delete | Shift+`CL` | Shift+`CL` | |

## Navigation cluster (external / PC-style keyboard)

Calc-U-1600's own choice; the real models have no such keys.

| Key | PC-1600 | PC-1500 / 1500A | Notes |
|---|---|---|---|
| Scroll Lock | `RSV` | `RSV` | macOS: matched by virtual key 0x6E (Mac-layout keyboard) |
| Insert | `RSV` | `RSV` | Windows/Linux only; on macOS Insert arrives as Help and is unmapped |
| Home | `RCL` | `RCL` | |
| Shift+Home | `CTRL` | `RCL` | PC-1500 has no CTRL key |
| End | `SML` | `SML` | |
| Shift+End | `KB II` | `SML` | PC-1500 has no KB II key |
| Page Up | Shift+`←` | Shift+`←` | |
| Shift+Page Up | `DEF` | `DEF` | |
| Page Down | Shift+`→` | Shift+`→` | |

## Characters

Taken from the character a key of your keyboard types, so they follow
your keyboard layout.

| Typed character | PC-1600 | PC-1500 / 1500A |
|---|---|---|
| `a`–`z`, `A`–`Z` | letter key (case ignored) | letter key (case ignored) |
| `0`–`9` | digit key | digit key |
| `+ - = * / ( ) .` | same key | same key |
| `!` | Shift+`F1` | Shift+`F1` |
| `"` | Shift+`F2` | Shift+`F2` |
| `#` | Shift+`F3` | Shift+`F3` |
| `$` | Shift+`F4` | Shift+`F4` |
| `%` | Shift+`F5` | Shift+`F5` |
| `&` | Shift+`F6` | Shift+`F6` |
| `<` | Shift+`(` | Shift+`(` |
| `>` | Shift+`)` | Shift+`)` |
| `?` | Shift+`/` | Shift+`/` |
| `:` | Shift+`*` | Shift+`*` |
| `,` | Shift+`-` | Shift+`-` |
| `;` | Shift+`+` | Shift+`+` |
| `@` | Shift+`=` | Shift+`=` |
| `^` | Shift+`SPACE` | — |
| `'` | Shift+`1` | — |
| `[` | Shift+`2` | — |
| `]` | Shift+`3` | — |
| `` ` `` | Shift+`4` | — |
| `{` | Shift+`5` | — |
| `}` | Shift+`6` | — |
| `\` | Shift+`7` | — |
| `~` | Shift+`8` | — |
| `_` | Shift+`.` | — |
| `\|` | Shift+`0` | — |

## Accented characters (PC-1600)

The PC-1600's `KB II` key latches, and while it is on the letters and
`( )` give the characters below (ROM tables `KYCDKB2` / `KYCDSK2`, bank 6
9592H / 95E5H; CP437 codes). A character from this list, typed on your keyboard, is typed as
`KB II`, [`SHIFT`,] key, `KB II`.

| Key | KB II | SHIFT+KB II | | Key | KB II | SHIFT+KB II |
|---|---|---|---|---|---|---|
| A | á | á | | N | £ | ¥ |
| B | ù | û | | O | Ñ | ñ |
| C | ì | î | | P | Ç | ç |
| D | í | í | | Q | Ä | ä |
| E | ï | ï | | R | Ö | ö |
| F | ó | ó | | S | É | é |
| G | ú | ú | | T | Ü | ü |
| H | ¡ | ½ | | U | Æ | æ |
| I | Å | å | | V | ò | ô |
| J | ¿ | ¼ | | W | ë | ë |
| K | ª | ⌐ | | X | è | ê |
| L | º | ¬ | | Y | ÿ | ÿ |
| M | ¢ | ¢ | | Z | à | â |
| ( | ₧ | « | | ) | ƒ | » |

- **Your keyboard, Paste Text and a preset's typed text** all keep the case: `ä` gives
  `ä`, `Ä` gives `Ä`. This is unlike the plain letters, which your keyboard
  types in uppercase. An uppercase the PC-1600 lacks (`Ë`, `Û`) gives its
  lowercase.
- With `SHIFT` latched on the machine, it is released first and the
  character is typed as usual. With `KB II` latched, an accented key of
  your keyboard does nothing: press the letter itself instead (`R` gives `Ö`).
- `SML` doesn't change these characters.
- Dead keys compose as usual (`¨` then `U` gives `Ü` on a Swiss or German
  layout, Option-U then U on a US Mac): the product takes part in the system's input
  method and types the composed character.

## The SC61860 models

| Key | PC-14xx | PC-13xx | PC-1261 |
|---|---|---|---|
| Return / Enter | `ENTER` | `ENTER` | `ENTER` |
| ↑ ↓ ← → | `▲` `▼` `◀` `▶` | `▲` `▼` `◀` `▶` | `▲` `▼` `◀` `▶` |
| Backspace | `◀` | `◀` | `◀` |
| Tab | `BASIC` | `MODE` | the slide switch, RUN and PRO in turn; with Shift RSV |
| Esc | `BRK` | `BRK` | `BRK` |
| Forward Delete | `C·CE` | `CLS` | `CL` |
| Shift+Forward Delete | Shift+`C·CE` (`CA`) | Shift+`CLS` (`CA`) | Shift+`CL` (`CA`) |
| Insert (Windows, Linux) | — | `INS` | — |
| Home | — | `CLS` | — |
| Shift+Home | — | Shift+`CLS` | — |
| End | `SML` (PC-1403H, PC-1403, PC-1460, PC-1475) | `SML` | — |
| Page Up | Shift+`◀` (`DEL`); PC-1475 `DEL` | `DEL` | Shift+`◀` (`DEL`) |
| Shift+Page Up | `DEF` | `DEF` | `DEF` |
| Page Down | Shift+`▶` (`INS`); PC-1475 `INS` | `INS` | Shift+`▶` (`INS`) |

On the PC-1475 Backspace is `BS` and Insert `INS`.

Letters, digits, the space and `+ - * / = . , ( )` type their own keys. The
other characters:

| Typed character | PC-14xx | PC-13xx | PC-1261 |
|---|---|---|---|
| `!` `"` `#` `$` `%` `&` `?` | Shift+`Q` `W` `E` `R` `T` `Y` `U` | the same | the same |
| `@` | Shift+`I` | Shift+`P` | Shift+`3` |
| `:` `;` | Shift+`O`, Shift+`P` | `:`, `;` | Shift+`I`, Shift+`P` |
| `<` `>` | Shift+`*`, Shift+`-` | Shift+`(`, Shift+`)` | Shift+`*`, Shift+`-` |
| `^` | `yˣ` | Shift+`-` | Shift+`/` |
| `√` | `√` | Shift+`O` | Shift+`.` |
| `π` | Shift+`EXP` (not on the PC-1421) | Shift+`I` | Shift+`0` |

On the PC-1421 `(` and `)` are the keys `RM(` and `M+)`. On the PC-1261 `(`, `)`
and `,` are Shift+`1`, Shift+`2` and Shift+`O`.

A character that isn't listed has no key on these models and is ignored.
F1 to F6 stay your computer's keys.

## Modifiers

- **macOS:** anything held with Cmd or Control never reaches the
  machine (shortcuts). Option still types the character it produces.
- **Windows/Linux:** anything held with the Windows/Super key, or with
  Ctrl or Alt alone, never reaches the machine. Ctrl+Alt together
  (AltGr) still types the character it produces.
- **Shift tapped on its own** — pressed and released within 0.4 s,
  with no other key or mouse click in between — taps the machine's
  `SHIFT`, latching it for the next key. Shift held while typing another
  key only acts as a modifier.

## Mouse

- **Right-click on a key** (on a Mac also Control and a click) types
  Shift+key: a right-click on `F1` gives `!`. `SHIFT`, `ON`, `OFF`, `BRK`, `LOCK`
  and the slide switches have no such second function.
- **The wheel over the display** presses `↑` and `↓`, a trackpad's two-finger
  scroll too. Turn it faster than the machine takes the keys and the
  extra steps are left out. While text is being pasted the wheel does nothing.
  In the browser this works in the app, not in a calculator shown inside
  another page: there the wheel scrolls that page.

## Not mapped

`ON` and `OFF` have no key on your keyboard, nor has the POWER switch of the
SC61860 models or the OFF of the PC-1261's slide switch, nor `CAL`, nor the PC-1460's `LOCK` and the PC-1421's
financial keys; click them on the faceplate.
