# TI-59 Printer Interrupt

## What the printer interrupt is

The PC-100 printer prints a line as 7 rows of dots, one stroke per 508
instruction cycles (36 ms on a TI-59), then advances the paper. It works on
its own: the calculator sends the line and goes on with the program. TI-59
users found a program step that stops the printer while it is still
printing. The line then appears with only its first rows of dots. Programs
use this for graphics with a finer vertical resolution than whole
characters (`examples/historic/texas-print.ti59`, the TI logo) or to show truncated
characters (`examples/historic/printer-quirks.ti59`).

`examples/printer-interrupt.ti59` is the smallest example. It prints "A0"
once in full and once cut off after 2 rows.

## The hack

The interrupt is a program step with the keycode 1F. Keycodes are two
decimal digits, so no key can record it. It has to be manufactured with a
firmware bug that leaves a hexadecimal digit in program memory.

When the program reaches 1F, the firmware turns its two digits into a jump
address without checking them. The jump lands three instructions before the
signal that tells the printer "line finished, advance the paper". The
printer is still busy with the line before, and the early signal stops it.

## Rules for using it

- Put it right after the print: `0 Op 05 1F`. The number of rows printed
  depends on the time between the two. With nothing in between, 2 of 7
  rows are printed; slower steps in between give more. A cut can also
  leave part of the next row: the head fires a row's 5 dot columns right
  to left, 64 instruction cycles apart.
- The display must be 0, with no EE mode and no error, when 1F runs.
- Step 000 must hold `INV SBR`, and the step after 1F must be RTN. After
  the interrupt the program continues at step 000. `INV SBR` there returns
  to the RTN, and the RTN returns from the subroutine that holds 1F.
- Call that subroutine with a label (`A` in the examples). All labels must
  come before 1F.
- 1F can only be made at a step divisible by 8, from 008 to at most 376.
- Cards recorded after 1F was made do not keep it. Record the program
  before making the code.

## Making the code

Both methods use LRN and Ins on a corrupted step buffer (see "How the code
is made" below). They differ in how they corrupt it.

- **The article's sequence** (PPX Exchange, March/April 1982;
  `examples/historic/texas-print.ti59` documents every step). Key `lnx (` at step
  008, then `GTO 008  9 Op 17  Pgm 12 SBR 444  R/S  P/R  LRN Ins LRN  CLR
  RST`. It needs the Master Library module and the partition 9 or 10 Op 17,
  and goes through four separate firmware bugs.
- **The fast-mode hack** (`examples/printer-interrupt.ti59`). Put St flg on
  step 8k+4, a 0 on 8k+6 and R/S on 8k+7, where 8k is the step for 1F. For
  1F at 008: key `lnx (` at 008, St flg at 012 and R/S at 015, then key
  `1 + 48 EE 12 +/- =  GTO 012 SST 0 STO  LRN Ins LRN  CLR RST`. No module
  and no special partition are needed.

The keys at 8k and 8k+1 must suit the ROM data used for that location.
The article's table lists them for 008–104; both methods use the same
table. For 008 they are `lnx (`, which become 1F and RTN.

Ins also moves every step after the location up by one, up to the end of
the partition. The last step of the partition is lost. The 6 steps after
the RTN get meaningless codes.

## How the interrupt works

**Dispatch.** A step whose first digit is 1 works like the label keys A–E.
The firmware pushes a return point and searches the program for a label.
No label matches, so the search walks on until it reaches the 1F itself.
To skip the operands of each step, the search splits the keycode into its
two digits and builds a jump address from them (ROM `0F53`). Legal digits
are 0–9. Nothing checks this, so the digit F builds an address too. For 1F
it is `0EF1`. All codes with a hex digit go wrong in similar ways
(`rom/TI59-ROM-Guide.md` § "Pseudo-keycodes").

**The landing.** `0EF1` is in the middle of the routine that prints a
number. Three instructions later that routine sends PRT.GO, the signal that
ends a printed line. With the display at 0, positive and without EE, the
branches in between skip everything else and go straight to PRT.GO. Other
display contents take other branches, which is why the article warns of
hangs.

**The printer.** Op 05 sent the line a moment before. The printer is still
printing its dot rows. PRT.GO while it is busy makes it stop. In the
example, 1020 instruction cycles have passed, two strokes of 508, so 2 of
the 7 rows are on paper. Each stroke fires the 5 dot columns of all 20
characters one after the other, right to left; the third row's rightmost
column would have started 14 cycles later. A later cut leaves the
rightmost columns of the row in progress, and a column cut in the first
few cycles of its heating leaves a faint dot. The timing was measured on
a real TI-58C + PC-100A with `examples/debug/printer-interrupt-sweep.ti58c`
(docs/developer/Core-Architecture.md § "Printer (PC-100C)", "Dot timing within a line").

**The way back.** After PRT.GO, execution continues at step 000, and the
step after 1F is left as a return point, as after a subroutine call. The
trace shows the steps 000, 009 and then the caller: `INV SBR` at 000
returns to 009, and the RTN there returns from the label subroutine.

## How the code is made

You need four facts about the calculator's internals. The register
contents shown below were read from the emulator, key by key, while it ran
the fast-mode hack of `examples/printer-interrupt.ti59`.

### 1. One register holds 8 program steps

A RAM register has 16 nibbles (4-bit digits). A keycode is two decimal
digits, so a register holds 8 steps. Step 8r + j lies in register r at
byte j: its tens digit is nibble 2j + 1, its units digit nibble 2j. The
register is step div 8, the byte is step mod 8.

![RAM register 1 with steps 008–015, and the step = 8 × register + byte rule](images/program-register.svg)

The step counter in the status register SCOM[0] is split the same way:
nibbles 7–5 hold the register (BCD), nibble 4 the byte, nibble 3 the
program source. After `GTO 012`, SCOM[0] ends in `…0140000`: register 001,
byte 4, source 0.

### 2. Only nibble 0 of a register is hexadecimal

The CPU adds and subtracts a register one nibble at a time, from nibble 0
up, and corrects each nibble before it goes on to the next:

- **Nibbles 1–15 are decimal.** A sum of 10 or more loses 10 and carries.
  A negative difference gains 10 and borrows. The result stays 0–9.
- **Nibble 0 is hexadecimal.** It wraps at 16, not at 10. In the number
  format it is not a digit but the sign bits, and the firmware keeps
  values up to 0xC there (the angle unit RAD is 0xC).

The same subtraction 3 − 4 gives 9 with a borrow in nibbles 1–15, and F
with a borrow in nibble 0. Nibble 0 is the units digit of step 8k and of no
other step. So only steps 008, 016, 024, … can get a hex digit, only in
their units digit, and the codes always look like `tX` with a decimal tens
digit t. The emulator does the same in `TMC0501::alu` (`core/TMC0501.cpp`).

Storing, copying and shifting only move digits; none of them turns a digit
into A–F. A hex digit needs an addition or subtraction that overflows in
nibble 0. Ins does such a subtraction, and it overflows when its buffer is
wrong (fact 4).

### 3. The step buffer, and where it is loaded from

The firmware keeps a copy of the current program register in SCOM[10],
with the current step in nibbles 1–0. On every step advance (`PRGREG_FETCH`,
ROM `08B2`) it decides whether to shift that copy or to load it again:

```mermaid
flowchart TD
    A["step advance<br/>PRGREG_FETCH 08B2"] --> B{"buffer stale?<br/>fB[11], set by GTO, RST, SBR, BST"}
    B -- no --> C{"byte < 7?"}
    C -- yes --> D["byte + 1<br/>shift the buffer down one step (0E1A)<br/>no memory read"]
    C -- "no: byte 7" --> E["register + 1, byte 0<br/>buffer stale (08C0)"]
    E --> F
    B -- yes --> F{"program source<br/>SCOM[0] nibble 3"}
    F -- "bit 0 set (1)" --> G["module (082B)"]
    F -- "bit 3 set (8)" --> H["ROM constant table<br/>row 16 + register (0B9D)"]
    F -- "otherwise (0)" --> I["RAM register (0B6A, 0EDB)"]
```

Source 8 belongs to the ROM's own keycode programs (Σ+, P→R, D.MS,
Op 11–15). They live in the constant ROM of the TMC0582/0583 chip, which
has 64 rows of 16 nibbles. Rows 0–15 are math constants (ln 10, π, the
CORDIC angles); rows 16–63 hold the keycode programs, 8 steps to a row,
384 steps in all (`rom/TI59-keycode-programs.asm`). The fetch turns
register r into row 16 + r (`0B9D`–`0BAD`). It never checks whether such a
program is really running: with source 8, moving to the next register
loads a ROM row, whatever RAM holds there. The same routine moves the step
in LRN mode.

**Why source 8 is needed.** Ins reads the RAM register itself, so RAM −
buffer is 0 whenever the buffer was loaded from that same register, which
is what source 0 does. A borrow needs a buffer that holds something else.
Source 8 gives one: at 8k the buffer holds steps 8k … 8k+7 of the keycode
programs, while RAM holds your program. For 008 that is row 17,
`5403435501436504`: the steps `04 65 43 01 55 43 03 54` (operand 04,
×, RCL 01, ÷, RCL 03, `)`), a piece of the least-squares code that Op 12,
14 and 15 share. Ins uses the row only as a number to subtract; it never
runs.

**Why 376 is the last step.** Row 63 is the last row of the table and
belongs to register 47, which starts at step 8 × 47 = 376. A register above
it would need a row beyond the table.

**No conversion.** Keycodes are two decimal digits in RAM and in the ROM
table alike: × is the nibbles 6 and 5, not the binary value 0x41. The load
is `D=0`, `C<>D`, `C=C+CON ALL`, `C<>D` (`0BAE`–`0BB1`): the row arrives
through an addition with 0, whose decimal correction changes nothing,
since every digit is 0–9 and nothing carries. It then takes the RAM read's
own tail (`0EE2`): shifted down by the byte count, 0 at step 8k, and stored
into SCOM[10] (`0C14`). From there the buffer looks the same whichever
source it came from.

### 4. Ins trusts the buffer

Ins (`INS_DEL`, ROM `0E5A`) reads each register from RAM again, but it
takes the buffer as it finds it (`1201`). For the register under the cursor
it computes, in ROM `1213`–`1217`:

    new register = (RAM − buffer) + (buffer shifted up one step)

With an honest buffer the difference is 0, nothing borrows, and the result
is the register moved up one step with 00 at the cursor. Two things keep
even a wrong buffer away from nibble 0 at the other steps: at byte j, Ins
first shifts the buffer up by j steps (`1209`–`120F`), so its nibble 0 is 0
and RAM − buffer cannot borrow there. Only at byte 0, step 8k, does the
buffer's units digit meet the units digit in RAM.

### Corrupting the buffer

Both methods stop a run just before step 8k, at byte 7 of the register
before it, with the source still 8. LRN then advances to 8k. That is the next register, so the
buffer is loaded again, and with source 8 it comes from ROM row 16 + k, not
from RAM. In LRN mode the buffer now disagrees with RAM. For 008 the
emulator shows:

| After | SCOM[0]: step, source | SCOM[10]: buffer | RAM register 1 (008–015) |
|---|---|---|---|
| `GTO 012` | reg 001 byte 4, src 0 | stale | `9100008600005323` |
| `SST` (St flg runs) | reg 001 byte 4, src 0 | `0000000091000086`: 008–015 from RAM, shifted to 012 | unchanged |
| `0 STO` | **reg 000 byte 7, src 8** | `0000000000000091`: three shifts on, R/S | unchanged |
| `LRN` | **reg 001 byte 0, src 8** | **`5403435501436504`**: ROM row 17 | unchanged |
| `Ins` | reg 001 byte 0, src 8 | unchanged | **`404012324221921f`** |
| `CLR RST` | src 0 | — | unchanged |

Ins then combines the two sources: the register that holds `lnx (`, read
from RAM, and the keycode-program row in the buffer.

![RAM register 1 and ROM row 17 combined by Ins into 1F, RTN and junk](images/ins-sources.svg)

At step 008, nibble 0 borrows and becomes F:

![The Ins arithmetic at step 008, nibble by nibble, with the borrows](images/ins-borrow.svg)

- step 008: 23 − 04 = 1F (units 3 − 4 = F with a borrow, tens 2 − 0 − 1 = 1);
- step 009: 53 − 65 + 04 = 92, the RTN.

The higher nibbles go on in the same way and give junk at 010–015
(`21 42 32 12 40 40`). The register's old top step, the R/S of 015, moves
to 016, and every later register moves up one step too.

This also gives the rule for the keys at 8k: the units digit in RAM must be
smaller than the units digit of the ROM row. Otherwise nibble 0 does not
borrow and the step gets a decimal code. For 008, lnx (units 3) under the
row's 04 (units 4) borrows.

**What breaks it.** A stop at a byte other than 7: LRN then only shifts
the buffer, which still holds RAM. Or a key that sets the source back to 0
before LRN, such as RST: LRN then loads RAM. Either way the buffer agrees
with RAM, and Ins works normally.

**Setting the source to 8.** The article's sequence gets there through a
failed module call (`Pgm 12 SBR 444`), whose cleanup is incomplete. R/S then
runs bytes of the module header. P→R finally writes source 8 and then gives
up because its own step lies outside the small partition. The fast-mode
hack writes the source directly: X = 1.000000000048 holds source 8 and step
004. A non-zero source starts a run. The buffer still holds the block with
St flg, so steps 005–007 run the three steps after St flg: the first is
swallowed, the 0 makes X displayable, and the R/S stops the run at step 007
with the source still 8.

## How we came to these conclusions

- **ROM reading.** The dispatcher at `0F53` and the print routine around
  `0EF1`–`0EFC` are annotated in `rom/TI59-commented.asm`. The four bugs of
  the article's sequence are traced in the header of
  `examples/historic/texas-print.ti59`.
- **Traces.** On the emulator, which runs the original ROM unmodified, the
  step fetches, the step buffer and the printer's busy signal were recorded
  around the 1F. They show the jump to `0EF1`, PRT.GO 1020 cycles into the
  print, and the steps 000, 009 and back to the caller.
- **Side-by-side runs.** Both methods give the same 1F and RTN.
  `examples/historic/texas-print.ti59` made with the fast-mode hack prints the same
  as with the article's sequence.
- **Real hardware.** A TI-59 and a TI-58C, each on a PC-100A, print the
  2 rows of `printer-interrupt.ti59` and `printer-quirks.ti59`.
  `examples/debug/printer-interrupt-sweep.ti58c` cut lines 16 cycles apart on
  the TI-58C; the scans gave the column timing.
- **Limits.** The article blames "the calculator-printer combination" for
  differences between machines. The printer runs on the calculator's
  clock, so the rows and columns depend on the cycles between print and
  cut, which only the ROM and the program decide; a drifting clock does
  not move them. How dark a cut-short dot comes out depends on the paper
  and the head. Only one PC-100A was measured, no PC-100C.
