# Solid State ROM modules

A **Solid State ROM module** holds a library of programs in its ROM, up
to 5,000 steps, which run straight from the module and leave your memory
free. Calc-U-59 has all fourteen modules Texas Instruments made; one goes
into the **module slot** of every model.

| ID | Module |
|---|---|
| ML | Master Library |
| ST | Applied Statistics |
| RE | Investment |
| SY | Surveying |
| NG | Marine Navigation |
| AV | Aviation |
| LE | Leisure Library |
| SA | Securities Analysis |
| BD | Business Decisions |
| MU | Math/Utilities |
| EE | EE Library |
| SE | Structural Engineering |
| AG | Agriculture |
| RP | RPN Simulator |

## Choosing a module

- **The module picker** on the control bar lists the fourteen modules by
  name, and the empty slot.
- **Machine ▸ Module ▸** holds the same list; in More it is under **Solid
  State Module ▸**.
- **A preset** names its module with `slot-1: { name: ML }`; a preset
  without `slot-1:` leaves the slot empty
  ([Presets of this product](06-presets.md)).
- Without a startup preset, Calc-U-59 starts with the Master Library.
  The module you choose is not remembered for the next start; set a
  startup preset to start with another one.

Choosing a module goes through a power cycle, as plugging in the real
module does: the TI-59 and TI-58 lose their program and data registers,
the TI-58C keeps its constant memory ([What differs by
model](09-models.md)).

## Using a module

**2nd Pgm** and a two-digit program number selects a program of the
module, as on the real calculator, and shows its cue card above the
keys, as Texas Instruments printed it ([Cue cards](09-cue-cards.md)).
The manual of the RPN Simulator prints none: the card of its program 01 is
written from the manual's instructions. The programs of Structural
Engineering and Agriculture show a plain card titled with the module's name.
Some modules also hold programs that are not meant for you: the other
programs of the RPN Simulator, which only converted programs call, program 08
of Structural Engineering, and the empty last programs of Investment,
Structural Engineering and Agriculture. Their card says **INTERNAL MODULE
USE**.
A library program's card and a fitted magnetic card lie on top of each
other, the one put there last on top: selecting a program brings its
card over yours, fitting a card brings yours back over it. **2nd Pgm 00**
goes back to your own program and your card.

**Machine ▸ Program ▸** (in More: **Solid State Module ▸ Program ▸**)
lists the programs of the module in the slot by number, with their
titles, the selected one marked. Choosing one presses 2nd, Pgm and its
number for you; **Unload Program**, the last entry, presses 2nd Pgm 00. A
click or tap on the cue card area of the calculator opens the same list,
while the area is empty or shows a module's card. In
LRN mode these keys become steps of your program, as when you press them.
A program whose card names only the module is listed by its number; one for
internal use is not listed.

Selecting the program that is already selected changes nothing: the
calculator does not tell it apart.

If the cue card or the programs look unexpected, check which module is
in the slot first.

The modules' ROMs come with the release; each is a Solid State ROM
module file (`.rom.yaml`, [Media files](10-media-files.md)), which you do
not open yourself: a module file opened or dropped is refused with a
notice.
