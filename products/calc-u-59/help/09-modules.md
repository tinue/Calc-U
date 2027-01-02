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
([below](#structural-engineering)). The cards
of Agriculture are written from TI's quick reference guide and the programs
([below](#agriculture)).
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

## Agriculture

The instructions follow TI's quick reference guide and the programs
themselves. Enter the values of a key in the order given here: the first with
the key, each further one with **R/S**. After a key that waits for a list
(**B** in program 08, for instance), enter the first value with **R/S** too.
The display counts the values. Where a key has several results, **R/S** shows
the next one. Weights are in pounds and "%" is a percentage, such as 12 for
12 %, unless a row says otherwise. DM is dry matter, CP crude protein, TDN
total digestible nutrients. The PC-100C prints most results, but is not needed.

"Store in 01" means the value, then **STO** **01**.

### General programs

| Program | Enter | Result |
|---|---|---|
| **01 Diagnostic** | | **SBR =** shows 12. **SBR CLR** prepares a linear regression |
| **02 Data storage** | **A** the values for the data registers from 01 on. To start at another register, store its number in 00, then **A′** | **B** shows the registers from 01 on, **B′** from the number in 00 on: first the number, then the value |
| **03 Metric conversions** | The value | **A** kg to lb, **A′** lb to kg, **B** °C to °F, **B′** °F to °C |
| **04 Batch mix** | Store the ingredients in 01, 02 and so on, as percent or pounds. **A** their total | **B** with the batch wanted: the amount of each ingredient |

### Rations

| Program | Enter | Result |
|---|---|---|
| **05 Beef cow ration** | In the last six months of pregnancy **A** weight of the cow, then 0 (middle three months) or 1 (last three). Otherwise **A′** weight, then milk: 1 average, 2 over 18 lb a day. **B′**, then for each feed: cost and weight of a unit, pounds a day, % DM, % CP, % TDN, % calcium, % phosphorus | **B** with the days times cows the feed lasts: DM eaten and its ratio to the need. **C** TDN, **D** CP, each with its ratio. **E** calcium, its surplus, phosphorus, its surplus. **E′** cost per cow. **D′** with the % CP of a supplement (**CLR** first): its amount per cow and for the herd. A flashing ratio is below the need |
| **06 Feedlot ration** | **A** weight of the animal, then for each feed: price and weight of a unit, pounds a day, DM as a fraction (0.9), net energy for maintenance and for gain (Mcal/lb), metabolizable protein, urea fermentation potential, % calcium, % phosphorus | **B** with the number of animals: ratio of DM eaten to expected, DM per head. **C** daily gain of steers, **C′** of heifers, then feed cost per pound of gain; enter the other cost per head for the total. **D** protein supplement (below). **D′** calcium and phosphorus surplus, their ratio. **E′** with % calcium and % phosphorus of a mineral supplement: its amount per head, then per lot |
| **07 MP and UFP** | **A** % CP, **B** % TDN, **C** % of the protein that is degraded | **D** metabolizable protein in g per lb, **D′** per kg, then the urea fermentation potential in g of urea. For a feed with non-protein nitrogen **A** % CP, then **E** (per lb) or **E′** (per kg) with the % CP from it |
| **08 Dairy ration** | **A** weight of the cow, pounds of milk a day, % milk fat, age in years. **B**, then for each forage: price and weight of a unit, pounds a day, DM as a fraction, net energy for lactation (Mcal/lb), % CP, % calcium, % phosphorus. **B′** adds forages | **C** grain mix for this cow, then its share of the DM, its % CP, calcium and phosphorus. **D** the mix for another amount of milk. **D′** pounds of 44 % protein supplement in the mix, then the mix for 10 lb more milk. **E** forage eaten as DM, as fed and as % of the ration. **E′** its cost. **C′** expected DM eaten, then as % of the weight; a factor corrects it |
| **09 Swine and poultry formulation** | Store the nutrients of feed 1 in 01 to 05 (% CP, % lysine, three more), of feed 2 in 06 to 10, and so on to feed 5 in 21 to 25. **E′**, then **C** and the % of feeds 3, 4 and 5 | **A** with the % CP wanted, or **B** with the % lysine: % of feed 1 and 2, then the nutrients. **E** with the batch: pounds of each feed. **D** with the % DM of feed 1: the percentages for the moist feed |
| **10 Swine and poultry analysis** | **E′**, then for each feed **A** its weight and seven nutrients (0 for none) | **B** total weight, then the average of each nutrient |
| **11 Value of feeds for swine** | **E′**, then the prices of corn, of 44 % soybean meal and of dicalcium phosphate | **C** value of lysine, **D** of fat. **A**, then energy (kcal/lb), % lysine and % phosphorus of a feed: its value per hundredweight. **B** the same for a stored feed: number n from 10 on, its three values in the registers 3n, 3n + 1 and 3n + 2 |

- In program 06 **D** takes the supplement fed so far (0 for none), then the
  DM as a fraction, metabolizable protein and urea fermentation potential of
  the supplement. It shows the pounds missing per head, then per lot.
- Program 06 also takes feeds from the registers. Store the weight of a unit
  in 30, DM in 31, net energy for maintenance in 32 and for gain in 33,
  metabolizable protein in 34, the urea fermentation potential in 35 (in 36 if
  it is negative), calcium in 37 and phosphorus in 38, both as fractions. After
  **A** with the weight of the animal, press **1** **B′**, then enter the price
  and the pounds a day. Feeds 2 and 3 are in 40 to 48 and 50 to 58. Press
  **A** first: it clears the registers up to 29.

### Animals

Enter dates as month.day: 3.15 is March 15.

| Program | Enter | Result |
|---|---|---|
| **12 Gestation management** | Store the days of gestation in 00. Store the days from breeding to four tasks in 01 to 04, and the days from birth to four tasks in 05 to 08, negative if before | **A** with the breeding date: date of birth, then **B** to **E** the dates of tasks 1 to 4. **A′** with the date of birth: breeding date, then **B′** to **E′** the dates of tasks 5 to 8 |
| **13 Weaning weight** | **2nd CMs**, then **E′** and the standard birth weights of male and female calves (0 and 0 to enter each calf's own), the weaning date. For each calf **A** sex (1 bull, 2 steer, 3 heifer), **B** date of birth, **C** age of the dam in years, **D** birth weight if it is its own | **E** with the weaning weight: the weight at 205 days, then adjusted for the sex |
| **13 Yearling weight** | **E′**, **R/S**, **R/S**, then the dates the test began and ended. For each animal **A′** date of birth, **B′** weight at the start, **C′** adjusted weight at 205 days | **D′** with the yearling weight: weight per day of age, daily gain, weight at 365 days |

The correction for the dam's age in program 13 is a weight that you store
before the first calf: for a dam of 2 years in 01 (bull), 02 (steer) and 03
(heifer), of 3 years in 04 to 06, of 4 years and from 11 years on in 07 to 09,
of 5 years in 10 to 12.

### Costs and loans

Programs 14, 15 and the land purchase of 16 take their data from the
registers. Press **2nd CMs**, select program 02, press **A** with the first
value and **R/S** with each further one, then select the program. Enter
rates as a decimal: 0.1 is 10 %.

| Program | Data, from register 01 on | Result |
|---|---|---|
| **14 Production work sheet** | Interest rate, labor, veterinary and operating costs, marketing, breeding stock investment, depreciation per animal, depreciation and other costs of equipment, death rate, replacement rate, weight of a cull, size of the animal crop, market weight, price of culls, market price, then quantity and price of up to five feeds | **A** selling price that covers the variable costs, **B** all costs. **C** profit. **D** return to labor and capital. **E** price for another animal crop, **E′** for another market weight. **A′** feed cost, other variable costs, fixed costs, culls. **B′** variable costs, **C′** total costs, both adjusted. **D′** weight sold, culls sold, both, production, gross income |
| **15 Cattle, pig, or lamb feeding** | Weight and price of the feeder, interest rate, days of feeding, labor, death loss, marketing, operating costs, fixed cost, market weight, selling price, return wanted, then quantity and price of up to four feeds | **A** selling price that covers the variable costs, **B** all costs. **C** profit. **D** price to pay for the feeder, per weight and per head. **E** price to pay for feed 1. **A′** feeder cost. **B′** feed cost, then per weight gained. **C′** other variable costs, cost per day without feed, fixed costs. **D′** total cost, then per weight gained. **E′** gross income |
| **16 Land purchase** | Interest rate, number of payments, acres, price, down payment rate, share of the loan left after the last payment, net cash flow per acre, or 0 and then debt repayment, taxes, yield, crop price, seed, machinery, other costs, acres of the crop, other cash flow | **B′** net cash flow from the crop: store it in 07. **A** loan, **B** payment. **C** with the number of a payment: principal, interest, principal left. **D** largest loan, **E** highest price that the cash flow repays. **A′** payments needed |

- Program 16 has up to four crops: the values of 10 to 15 for the second in 20
  to 25, for the third in 30 to 35, for the fourth in 40 to 45.
- **C′** in program 16 is the price that earns the rate of return in 18, if the
  land gains value at the rate in 17. **D′** finds the rate of return at the
  price in 04; it needs a first guess in 18.
- For equal payments of principal in program 16 press **2nd St flg 0** before
  **C**, for equal total payments **INV 2nd St flg 0**.
- A farm loan needs the interest rate in 01, the payments in 02 and the
  principal in 04, then **C**. For a loan repaid at once, store the yearly rate
  in 01, the principal in 04 and the days in 05 with 0 in 02, or the first day
  in 02 and the last in 03. **E′** is the interest.
- On a TI-58 or TI-58C press **5 2nd Op 17** before program 16.
- **INV 2nd Fix** ends the two decimals that the programs set.
