# The INSPECTOR's views of the PC-1403, the PC-1401, the PC-1350 and the PC-1261

The PC-1403H, the PC-1403 and the PC-1460 offer the library's capability `inspector`
(`library/debugger/Inspector.hpp`, id `cpu/inspector`), built in
`core/Debug/Inspect/Inspector1403` on `Sc61860Inspector`, which every model
with views shares: the menu, the BASIC area, the dumps and the Computed
rows, read from the model's system RAM (`SystemRam`). The library's panel (Qt
`qt6::InspectorPanel`, Web `ShellInspector`) and the harness's `inspect` show
them. A view reads the board's `peek` (banked for the ROM banks' version bytes),
the CPU's internal RAM and the 11-pin port's devices; it has no side
effects. The facts come from PC-1403-Ref `PC-140x/PC-140x-System-RAM.md` and
`PC-140x/PC-1403-Memory-Map.md`. Rows the Ref marks unverified are left out.
Pointers are 2 bytes, low byte first, except the line number in internal RAM (3C–3D), which is high byte first.

| Name | Where | Shows |
|---|---|---|
| `pointers` | pill **Pointers** | the table below |
| `inventory` | Memory ▸ Inventory | the CPU ROM, banks 08–0B (contents, version bytes 7FFE–7FFF read from each bank), the RAM (8K at E000, again at 8000/A000/C000; or 32K at 8000), the display RAM, internal RAM, gate array; the 11-pin port's CE-126P, CE-140F X:/Y: (disk in, side) and the host drive (folder; Y: beside the CE-140F) |
| `sc61860` | Memory ▸ SC61860 View | the address space as the gate array decodes it now: the EXT latch (EXT1–EXT4) and the key strobes (KO1–KO7, OUT5) as last written, the bank latch (bank, ACK), the latched ROM bank, the RAM and its images; then the far call's bank stack |
| `basic` | Memory ▸ BASIC Area | RAM base + 00–2F small system RAM, the machine-code reserve (base + 30 up to FF01), the program (FF01 … FF03; with FF12 b7, from FF05 the merged blocks), free, arrays and two-letter variables (FF07 … FB0F), fixed variables FB10–FBDF, large system RAM FBE0–FFFF; MEM in a note |
| `dump-basic` | Dump ▸ BASIC Area | base + 30 … FB0F |
| `dump-program` | Dump ▸ Program | FF01 … FF03; not now while the pointers are not set |
| `dump-system` | Dump ▸ Large System RAM | FB10–FFFF |
| `dump-small-system` | Dump ▸ Small System RAM | base … base + 2F |
| `dump-display` | Dump ▸ Display RAM | 3000–30BF |
| `dump-iram` | Dump ▸ Internal RAM | the SC61860's 00–5F |

The pointers are set when base + 30 ≤ FF01 < FF03 < FF07 ≤ FB10. The ROM leaves
them that way from MEMORY ALL CLEAR on. A RAM the ROM has not set up (a
cold boot before ENTER) gets no layout, and the computed rows say so.

## Pointers

| Group | Rows |
|---|---|
| Program | FF01 start, FF03 end, FF05 MERGE, FF98 merged block in use, FF58 end of the last finished statement, FF65 where a halted program continues, FF2C RESTORE/READ |
| Interpreter (internal RAM) | (35) the program state, (36) the statement loop (bits decoded), (3C–3D) the line, a number only while a program runs and is not halted ((35) b4 set, b0 clear), (38–39) the text pointer |
| Variables and stacks | FF07, FF1C, FF2E with FF30 (number, fixed string, or the element size), FF31, FF35 as open FOR loops (06 + 12h·n), FF36 as GOSUB levels (AC + 2·n), FF37/FF38 the evaluator's stacks |
| Mode and system | FF16 (BASIC/TEXT, Japanese printer mode), FF12, FF13, WAIT FF47 (n × 16.95 ms), FF14 password, FF8B, FF54, FF55, FF1F RAM size, FF00 |
| Power-on | FF11, FF15, the copy of FF1E at base + 24, the signature at the RAM base (20–25 intact, 10–15 a packed image) |
| 11-pin port | only with a device plugged in: FF57, FF94; with a drive also FF96 and FF97 |
| Computed | MEM = FF07 − FF03 − 1 (31454 / 6878 after ALL RESET), the program from marker to marker, the machine-code reserve FF01 − (base + 30), the variables FB10 − FF07 |

## The bank stack

The far call (CPU ROM 1D84) keeps a stack in RAM. FF72–FF73 points at the
stack's last byte, and FF73 means empty. Its 3-byte frames go from FF74 up.
Each frame holds the 3C00 value read before the switch (the bank, ACK in b7),
then the caller's return address as POPped off the CPU stack. CALL pushes
the high byte first, so the frame holds the low byte first. Only 7 frames fit,
and the ROM never checks the depth. The view lists the frames newest first,
with each return address in the caller's bank. It ends with the depth and
FF8F, the last far call's target bank. A pointer that is not on a frame
boundary is reported as such.

## PC-1401 and PC-1402

`core/Debug/Inspect/Inspector1401` gives the PC-1401 and PC-1402 the same
capability on the same `Sc61860Inspector`, its views named as the PC-1403's where the machine has the same
thing. There are no ROM banks, no gate array and no small system RAM, so
there is no `dump-small-system`. The facts come from PC-1403-Ref
`PC-140x/PC-1401-Memory-Map.md` and `PC-140x-System-RAM.md`. Only rows that
the later ROM references and the emulator shows doing what the Ref says are
listed. 46D8 (the WAIT flag) is left out: it stays 06 after `WAIT 10`.

| Name | Where | Shows |
|---|---|---|
| `pointers` | pill **Pointers** | Program: 46E1 start, 46E3 end, 46B5 the last statement, 4700 the cursor after BREAK or an error, 4702 CONT. Variables and stacks: 46FC, 46EB and 46EE (each the variable's address − 1), 46F3 as open FOR loops (06 + 18·n), 46F4 as GOSUB levels (68 + 2·n). Mode and system: WAIT 46E5, 46D7, password 46D9 bit 5, printer 46B8 (0 on, 15 off or absent), the buffer pointer 46B9. Computed: MEM = 46FC − 46E3 − 1 (3534 / 9678 after a cold start), the program, the reserve 46E1 − base, the variables 45D0 − 46FC |
| `inventory` | Memory ▸ Inventory | the CPU ROM, the BASIC ROM, the RAM (4K at 3800 or 10K at 2000), the display RAM, internal RAM; the CE-126P when it is plugged in |
| `sc61860` | Memory ▸ SC61860 View | the address space (open bus where the board answers nothing), then the GOSUB stack: the return addresses at 6068 … in the display RAM, newest first, and the depth from 46F4 |
| `basic` | Memory ▸ BASIC Area | the machine-code reserve (base up to 46E1), the program (46E1 … 46E3), free, arrays and two-letter variables (46FC … 45CF), fixed variables 45D0–469F, the system RAM 46A0–47FF; MEM in a note |
| `dump-basic` | Dump ▸ BASIC Area | base … 45CF |
| `dump-program` | Dump ▸ Program | 46E1 … 46E3; not now while the pointers are not set |
| `dump-system` | Dump ▸ System RAM | 45D0–47FF |
| `dump-display` | Dump ▸ Display RAM | 6000–60BF |
| `dump-iram` | Dump ▸ Internal RAM | the SC61860's 00–5F |

The pointers are set when base ≤ 46E1 < 46E3 < 46FC ≤ 45D0. The ROM sets
them at every cold start. 46F3 and 46F4 read 00 until a program runs.

## PC-1421

The PC-1401's views (`Inspector1401`): its ROM uses the PC-1401's system RAM addresses (PC-1403-ROM
`disasm/pc1421`). Its fixed variables are lower, 4580–464F, and BASIC Area has the financial functions' work
cells and flags, 4650–469F, after them; the financial values themselves are BASIC variables below 4580.

## PC-1460

The PC-1403's views (`Inspector1403`): its ROM keeps the pointers, the system RAM and the bank stack at the
same addresses (PC-1403-ROM `disasm/pc1460`). The RAM is its card, so the base is 10000 less the card's
size, and Inventory has it under Module slot; the ROM banks are 00–03. Without a card there is no RAM:
Inventory, SC61860 View, Display RAM and Internal RAM work, the other views say `No RAM card in the slot.`

## PC-1350 and PC-1350J

`core/Debug/Inspect/Inspector1350`, on the same `Sc61860Inspector`. No ROM banks. The RAM starts at the card
(2000 or 4000) or, without one, at 6000 (`Board1350::cardsStart`), so the base moves with the card. The facts come
from PC-1403-Ref `PC-1350-1360/PC-1350-Memory-Map.md` and the commented ROM (PC-1403-ROM `disasm/pc1350`).

| Name | Where | Shows |
|---|---|---|
| `pointers` | pill **Pointers** | Program: 6F01 start, 6F03 end, 6F05 the last merged block, 6F1C the block edited and run, 7498 the last stop, 749A CONT, 749C the last error, 6F22 DATA. Variables and stacks: 6F07, 6F2B as open FOR loops (06 + 12h·n), 6F2C as GOSUB levels (90 + 2·n). Mode and system: 6F00 (RAM start, `MEM "B"` or `"C"`, protected), 6F16 b7 (export or Japanese model), the angle 787C, WAIT 70B3, password 6F14 b5. Computed: MEM = 6F07 − 6F03 − 1 (3070, 11262 or 19454 after a cold start) |
| `inventory` | Memory ▸ Inventory | the CPU ROM, the BASIC ROM, the RAM, the five display RAMs, internal RAM; the module slot's card; the CE-126P when it is plugged in |
| `sc61860` | Memory ▸ SC61860 View | the address space with the card and its image, then the GOSUB stack at 7090 … |
| `basic` | Memory ▸ BASIC Area | RAM header (base + 00–2F), reserve, program, free, arrays and two-letter variables (up to 6C2F; with `MEM "C"` up to the card's end, 6000–6C2F then unused), fixed variables 6C30–6CFF, buffers and system RAM 6D00–6FFF |
| `dump-basic`, `dump-program`, `dump-system`, `dump-small-system`, `dump-iram` | Dump | as on the other models; `dump-system` 6C30–6FFF, `dump-small-system` is the RAM header |
| `dump-display` | Dump ▸ Display RAM | the 192 bytes of each driver, 7000 … 7800 |

## PC-1261

`core/Debug/Inspect/Inspector1261`, on the same `Sc61860Inspector`. 10 KB at 4000-67FF, no banks, no card, two
display RAMs. The facts come from PC-1403-Ref `PC-125x-126x/PC-1260-Memory-Map.md` and the commented ROM (PC-1403-ROM
`disasm/pc1261`).

| Name | Where | Shows |
|---|---|---|
| `pointers` | pill **Pointers** | Program: 66E1 start, 66E3 end, 6619 the last merged block, 661B the block run, 6700 the last stop, 6702 CONT, 6704 the last error, 66FE DATA. Variables and stacks: 66FC, 66F3 as open FOR loops (06 + 12h·n), 66F4 as GOSUB levels (83 + 2·n). Mode and system: the mode 203C, the angle 207C, WAIT 66E5, PRINT=LPRINT 66D7, password 66D9. Computed: MEM = 66FC − 66E3 − 1 (9342 after a cold start), the program, the reserve from 4080, the variables up to 6500 |
| `inventory` | Memory ▸ Inventory | the CPU ROM, the BASIC ROM, the RAM, the two display RAMs, internal RAM; the CE-126P when it is plugged in |
| `sc61860` | Memory ▸ SC61860 View | the address space with the display's images, then the GOSUB stack at 6683 … |
| `basic` | Memory ▸ BASIC Area | the easy simulation programs 4000–407F, reserve, program, free, arrays and two-letter variables (up to 64FF), fixed variables 6500–65CF, RESERVE keys 65D0–65FF, system RAM 6600–67FF |
| `dump-basic`, `dump-program`, `dump-system`, `dump-display`, `dump-iram` | Dump | as on the other models; `dump-display` the 192 bytes of each driver, 2000 and 2800 |

## Tests

`tests/inspector_tests.cpp` checks:
- the menu and the views after a cold boot of both models;
- a program halted by STOP in a GOSUB from a FOR loop (the state, one FOR
  loop, one GOSUB level, the array area, MEM as `MEM` shows it);
- the 11-pin port's devices, the CE-140F and the host drive together too;
- on made-up ROMs, the bank stack and an unset RAM;
- the PC-1401 and PC-1402 after a cold boot, and a PC-1402 program halted
  two GOSUBs deep in a FOR loop (the levels, the GOSUB stack, MEM);
- the PC-1421 with a loan worked out (its variables, the financial cells);
- the PC-1460 with cards of three sizes and without one;
- the PC-1350 and PC-1350J after a cold boot, without a card and with each, and a program
  halted with `MEM "C"`;
- the PC-1261 after a cold boot, and halted two GOSUBs deep in two FOR loops.

Qt `inspector_beside_the_paper` checks the pills, the menus and the Pointers
view. Web `tests/paper.spec.js` checks Pointers.
