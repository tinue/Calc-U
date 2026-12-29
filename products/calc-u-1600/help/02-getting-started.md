# Getting started with Calc-U-1600

The window, the control bar, the menus and the settings dialog are the
family's; the [shared part of this chapter](../../../library/help/02-getting-started.md)
describes them ([the window](../../../library/help/02-getting-started.md#the-window),
[the menus](../../../library/help/02-getting-started.md#the-menus),
[desktop and mobile](../../../library/help/02-getting-started.md#desktop-and-mobile),
[the control bar](../../../library/help/02-getting-started.md#the-control-bar)). This part shows what they hold on the models of
Calc-U-1600, and how the keyboard and the faceplate work on them.

Calc-U-1600 starts straight into BASIC on the model you used last (the
PC-1500A the first time), with its startup preset if you set one
([Presets](06-presets.md#startup-presets)). There is no separate power-on
step.

## The first steps on an SC61860 model

[Some of these models](09-models.md#the-sc61860-models) ask a question after a Cold boot, and
the bundled startup presets answer it for you. The PC-14xx then start as a
calculator, in CAL mode. To run a line of BASIC on a PC-1403H:

1. Choose **PC-1403H** in the model picker. The display shows `0.` and the
   sign `CAL`.
2. Press **BASIC** on the faceplate, or **Tab** on your keyboard. `CAL`
   goes out and `RUN` lights.
3. Type `6*7` and press Enter. The display shows `42.`

**BASIC** switches between RUN and PRO, the mode for entering a program;
**CAL** goes back to the calculator. The PC-13xx have no calculator mode:
they start in RUN, and their **MODE** key switches between RUN and PRO. The PC-1261
starts in RUN too; its slide switch chooses the mode ([below](#the-power-switch-and-the-slide-switch)).

On the PC-1421, a business computer, each press of **CAL** also goes on to the
next kind of calculation: normal, financial (`FIN`), statistics (`STAT`).

If you removed the startup preset, you see the question itself:

| It asks | Your answer |
|---|---|
| `MEMORY ALL CLEAR O.K.?` | Enter or Y |
| `RAM CARD S1 CLEAR O.K. ?` (PC-1360, PC-1475) | Y |

A model with no memory of its own shows only `*` without a RAM card. Put a card into slot 1 ([RAM cards](04-media.md#ram-cards)).

## The control bar and the Machine menu

![The open model picker, with the models of the PC-1403H's group](images/02-model-picker.png)

The control bar starts with the model picker, which shows the running
model. Models with the same ROM form a group and share one entry in its
list, named after the group's default model:

- **Click the entry** to start the default model.
- **Rest the pointer on it** for half a second, or point at its **›**, to
  see all models of the group; click one to start it. On a touch screen, tap
  the **›**.
- With the list open, **↑** and **↓** move, **Enter** starts the default
  model, **→** opens the group, **←** closes it and **Esc** closes the list.

Which model is the default is a setting
([Default models](08-settings.md#default-models)).
**More ▸ Model ▸** is the same list; in the web app and on a touch screen,
the **▸** opens and closes a group there. **Machine ▸ Model ▸** in the menu bar
has the same groups as submenus, and a click on a group only opens it.

After the model picker come the memory slots, as many as the model has
([The slot pickers](04-media.md#the-slot-pickers)), and the peripherals:

- **PC-1500, PC-1500A, PC-1500D and PC-1501:** the buttons **CE-150** and **CE-158**.
- **PC-1600:** a printer picker (No printer, CE-150, CE-1600P) and the
  button **CE-158**.
- **SC61860 models with a disk drive port:** the button **CE-140F**.

The button of the CE-126P on the SC61860 models is not in the bar
but at the left of the paper panel's header ([The CE-126P](05-peripherals.md#the-ce-126p)).

While a printer or plotter with a cassette recorder is plugged in, the bar
has the cassette controls ([BASIC programs](09-basic-programs.md)). While
the CE-1600P or the CE-140F is plugged in, it has the disk controls
([Media](04-media.md#the-floppy-disk-pc-1600)): **X:**, and with the
CE-140F also **Y:**. The **More** button (⋯)
is at the right edge.

Where the window is too narrow for the whole bar, the bar first leaves
out its labels ("Cassette:", "X:", "More"), then the controls the
menus also have: the peripherals' buttons and the printer picker, from the
right, then the model picker. They are still in **Machine ▸ Peripherals
▸** and **Machine ▸ Model ▸**, and come back as the window grows
([the control bar](../../../library/help/02-getting-started.md#the-control-bar)).

On mobile (the browser version installed on a phone or tablet, a browser that
asks for the mobile site) the bar keeps the model, the memory slots and
the disk controls. The peripherals are in **More ▸ Peripherals ▸**, and
the cassette in **More ▸ Cassette ▸**: its cassettes to choose, then
**Name & Save…**.

The bar of a PC-1600 with the CE-1600P, a module in slot 1 and a disk:

![The PC-1600 control bar: model, two slots, printer, cassette and disk](images/02-control-bar-pc1600.png)

And of a PC-1403H with the CE-140F, a disk in X: and none in Y::

![The PC-1403H control bar: model, CE-140F and its drives X: and Y:](images/02-control-bar-pc1403h.png)

The **Machine** menu holds the ROM choices of the running model and of the
plugged-in peripherals:

- **PC-1500:** **ROM Revision** A01, A03 or A04 (the default). The
  PC-1500A, PC-1500D and PC-1501 always run their one ROM.

  ![The PC-1500 ROM Revision menu](images/02-rom-menu-pc1500.png)

- **PC-1600:** **ROM Version** New (the default) or Old: the BASIC ROM.
- **SC61860 models with several ROMs:** **ROM Version**, by its number
  ([the versions of each](09-models.md#the-sc61860-models)).
- **CE-1600P ROM**, while the CE-1600P is plugged in: New (the default) or
  Old ([The plotters](05-peripherals.md#the-plotters)).

A model with one ROM has no choice here.

![The Machine menu](images/02-machine-menu.png)

Reset, Cold boot and the model switch are the family's
([Models and machine control](../../../library/help/03-models-and-machine-control.md#reset-and-cold-boot));
what each keeps on these models is in [What differs by model](09-models.md).

## The keyboard

Your computer's keyboard drives the faceplate directly:

- **Letters, digits, `+ - * / ( ) . =`**, **Space**, **Enter/Return**
  (ENTER) and the **arrow keys** type as you'd expect.
- **Backspace** is BS on the PC-1600 and the PC-1475 and ← on every other model.
- **F1–F6** are the six function keys of the PC-1500, PC-1500A,
  PC-1500D, PC-1501 and PC-1600. The other models have none, and there the keys stay your
  computer's.
- **Tab** is MODE (RUN/PRO), on the PC-14xx the BASIC key. On the PC-1261
  it moves the slide switch between RUN and PRO, and **Shift+Tab** to RSV.
- **Delete** is the clear key: CL, on the PC-14xx C·CE, on the PC-13xx CLS;
  **Shift+Delete** is SHIFT and that key. **Page Up** is DEL and **Page Down** INS.
- **Esc** is BRK on the SC61860 models.
- A punctuation character that the faceplate has as a second legend
  (`!`, `#`, `@`, …) types directly; you don't press SHIFT first.
- **Shift tapped on its own** taps the faceplate's SHIFT, for the next
  key.
- A key held down stays down until you let it go, so the ROM's own
  auto-repeat works.
- Anything held with **⌘/Ctrl** (on Windows and Linux: Ctrl, Alt, the
  Windows key) is a shortcut and never reaches the faceplate.

The complete table, with the keys that exist only on an external PC-style
keyboard, is the [keyboard map](10-keyboard-map.md).

**Accented characters (PC-1600).** The PC-1600 types its international
characters with the latching **KB II** key: KB II, the letter, KB II
again. Pressing `ü` on your keyboard, pasting it, or using it in a
preset's `type:` step does that for you and keeps the case you typed. If
you have latched KB II yourself, accented keys of your keyboard do
nothing; type the plain letter instead.

## The faceplate

You can also click or touch the faceplate. A key stays pressed while you
hold it and lights up; a click in the gap next to a key, within 24
pixels, presses that key. Below, SHIFT is held and the LCD shows the SHIFT
symbol:

![The PC-1500A faceplate with SHIFT held](images/02-faceplate-shift.png)

**LOCK**, on the PC-1460 and only on its faceplate, holds SHIFT for every key
until you press it again.

**The PC-1350J** types katakana: its key カナ (the **End** key of your keyboard)
lights カナ on the display, and the letter keys then type the characters
printed to their right, with SHIFT the red ones. SHIFT and カナ switch to small
letters (`SML`).

**The PC-1500D and the PC-1501** have the key カナ (**End**) in place of SML.
Plug in the [CE-157 kana module](04-media.md#the-slot-pickers) first. カナ then shows
カナ on the display, and the keys type the katakana printed to their right,
with SHIFT the red ones. Press カナ again to go back to letters. Without the CE-157
the key does nothing. These models have no key that locks small letters: press
SHIFT before each one.

### The POWER switch and the slide switch

The **POWER switch** of the PC-14xx and the PC-13xx is on the faceplate:
click it to switch the computer off, and again to switch it on. The memory
is kept.

The PC-1261 has a **slide switch** with four positions instead: OFF, RUN, PRO
and RSV. Each click on it moves it one position on; at RSV and at OFF it turns
back. OFF switches the computer off, and the memory is kept.

## Copy Screen and Paste Text

Calc-U-1600 has the **Edit** menu, after File: **Copy Screen** and
**Paste Text**.

**Edit ▸ Copy Screen** works on the PC-1500, PC-1500A and PC-1600. On the
SC61860 models it is disabled, because the real size of their
displays is not known. It puts the LCD's dots on the clipboard as a picture
at the real display's size. Here is a PC-1600 LCD, as it gets pasted:

![The picture Copy Screen puts on the clipboard](images/02-copy-screen.png)

It also puts the screen on the clipboard as **text**, so a text editor
pastes the characters and a picture editor the dots. The text is readable
Unicode: the PC-1600's international and box-drawing characters and the
PC-1500's π, √ and ¥ appear as themselves. Graphics (`LINE`, `GPRINT`,
characters you defined) become blanks, and a screen with no text gives no
text. A graphic cell whose dots match a character, a block like `█` for
one, is copied as that character. In a browser that does not take a
picture on the clipboard, the text alone is copied; otherwise the picture
is offered as a download.

On the desktop, while text is selected in the INSPECTOR, the same item reads **Copy Log
Selection** and copies that text instead.

**Edit ▸ Paste Text** types the clipboard's **first line** into the
computer, key by key. It stops at the line break and doesn't press ENTER,
so you can check the line before you run it. Paste Text after Copy Screen
types the screen's first line back in. Each character is typed as the
keys the keyboard map gives for it; a character for which the computer
has no key is left out, and a key you press while the text is being
typed stops it. For whole programs, see
[Loading a BASIC program](09-basic-programs.md).

Presets type text too, with `type:` and `key:` steps
([Presets](06-presets.md)).

## The browser version

The same emulator runs in the browser at
[calc-u.org/1600/play](https://calc-u.org/1600/play/), and on its own at
[calc-u.org/1600/calc/app](https://calc-u.org/1600/calc/app/), compiled to
WebAssembly, with the desktop program's faceplate, menus, control bar and
panels. It is made for tablets and desktop browsers; a phone works:
installed on the phone or asking for the mobile site, it shows in portrait
the panels alone, the paper (and the CE-158's printer output while a
CE-158 is plugged in), without the faceplate (its keys would be too
small), its control bar and the INSPECTOR; in landscape it shows the
faceplate with its bar. In the browser as in the desktop
program, the panels are below the faceplate where the window leaves them
room; in a wide, low window the calculator is alone. The INSPECTOR sits
beside the paper in a window at least 700 points wide; narrower, the row
shows the paper while it holds a plotter's paper (also one taken out)
and the CE-158's printer output while a CE-158 is plugged in, and the
INSPECTOR only when neither shows. The control bar is as wide as the
faceplate, and leaves out what does not fit
([above](#the-control-bar-and-the-machine-menu)). The browser can install
it as an app, which then runs offline. A new release takes over at the next start,
or at once with **Reload** in the banner "A new version is ready.".

A link can choose the model by its name (`model=PC-1500`, `PC-1403H` and
so on) and a bundled preset to start with:
`https://calc-u.org/1600/play/?model=PC-1600&preset=pc1600/plotter/lissajou-1600.pc1600`.

| | Desktop | Browser |
|---|---|---|
| Models, modules, RAM cards, printers, plotters, floppy drives | yes | yes |
| Presets: the examples, your own | **File ▸ Examples**, **File ▸ Load Preset…** | **File ▸ Examples ▸**, **File ▸ Load Preset…** |
| Saved modules, disks and cassettes | files in the Calc-U folder | kept in the browser; **Import Media…** brings files in, **Saved Media…** downloads or deletes them; only one tab saves, a second tab says so |
| Shortcuts for menu items | yes ([Shortcuts](../../../library/help/02-getting-started.md#shortcuts)) | none: they are the browser's; pasting still types |
| The debugger (VS Code) | yes | no |
| The serial ports (CE-158, the PC-1600's RS-232C) | yes | no |
| The host drive (**File ▸ Host Drive…**) | yes | no |
| **Machine ▸ Trace** and **Run Log ▸** | yes | no |
| [Devices of your own](09-devices.md) | yes | no |
| Quit, the window size, the folder settings | yes | no |

## Opening files

A file you drop on the window, or open with Calc-U-1600 from your file
manager, is opened as what it is; the family's rules are in
[Media](../../../library/help/04-media.md), and the kinds of file
Calc-U-1600 opens are in [this product's media part](04-media.md#opening-a-file).
