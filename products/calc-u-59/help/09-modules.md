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
written from the manual's instructions. No manual of Structural Engineering
is known, so its cards are written from the programs themselves
([below](#structural-engineering)). The programs of Agriculture show a plain
card titled with the module's name.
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

## Structural Engineering

No manual of this module is known. The instructions here come from reading
its programs and from running them against textbook cases. Connect the PC-100C
first: the programs print their results and do not stop to show them.

Select a program, then enter the values of a key in the order its card shows:
the first with the key, each further one with **R/S**. For a beam of 10 m,
that is **10 A**, then **5 R/S** for the step. Use one system of units
throughout, such as kN and m.

| Program | Enter | Result |
|---|---|---|
| **02 Single span beam** | **A** span, step of the table. Then up to 7 loads: **B** full uniform load, **C** point load at a, **D** moment at a, **E** load from q₁ to q₂, from a over the length b | The key of the supports starts it: deflection times EI at midspan (at the free end of a cantilever), reactions, and moments at each step. Then type an x and press **R/S** for the moment there |
| **03 Continuous beam** | **A** number of spans, 2 to 7. For each span **B** its number, length, EI, then **R/S** once more, then its loads: **C** full uniform load, **A′** load that rises over the length a at both ends, **B′** uniform load from a over the length b, **C′** point load at a. **D** the moments at the two outer ends, 0 for a simple support | **E**: for each span the moments at its left end, its quarter points and its right end, then the reactions at both its ends |
| **04 Properties of sections** | **A** total height. From top to bottom, for each part: **B** width at its top, and at its bottom if that differs, **C** height, then **R/S**. **D** takes off n round holes of diameter D at the height y | **E**: area, centroid Z from the bottom, moments of inertia, section moduli (bottom; W.X′ top), radii of gyration, kernel. After **D**, the values about the Y axis do not count; they print with a question mark |
| **05 Truss beam** | **A** span, even number of panels up to 16, slope of the upper chord in degrees. **B** height at the end, at midspan | **C** with the load of one panel point: the forces in the upper and lower chord, the diagonals and the verticals of one half. Negative is compression |
| **06 Portal frame** | **A** number of spans, 1 to 6, then 1 if the frame can sway or 0 if it is held. For each span **B** its number, length, EI, then **R/S** once more, then its loads **C**, **B′**, **C′** as in program 03. For each column **D** its number, height, EI, type, then **R/S** once more | **E** with the horizontal load at the top, or 0: the joint rotations and the sway, the moments and shears at the beams' ends, and for each column the moments at the top (MS) and bottom (MI) and the reactions RH and RV |
| **07 Support moment** | **B** the left span, its dead load, its live load; **C** the same for the right span. Use **B′** and **C′** for an interior span, which counts with 0.8 of its length | **E**: the moment over the support by Caquot's formula, for both spans fully loaded, then with the live load on the right span only, then on the left span only |

- The column type has two digits, top and bottom: 1 is a rigid joint, 0 a
  hinge. 1.1 is rigid at both ends, 1.0 has a hinged foot.
- In program 02 the supports are **A′** two simple supports with the end
  moments MA and MB (0 for none), **B′** a cantilever, free at the left,
  **C′** fixed at the left, **D′** fixed at the right, **E′** fixed at both.
  **C′** and **D′** take the moment at the other end.
- In program 03 a new load case keeps the beam: **E′** with the number of a
  span, then its EI, then the new loads.
- In program 04 **A′** takes back a wrong width before its height is entered.
- **?!** on the paper means that an **R/S** is missing, or a width or height.
- **2nd Pgm 01**, **SBR =** checks the module: 13 is right.
