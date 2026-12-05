# The INSPECTOR's views of the PC-1403

The PC-1403H and the PC-1403 offer the library's capability `inspector`
(`library/debugger/Inspector.hpp`, id `cpu/inspector`), built in
`core/Debug/Inspect/Inspector1403`. The library's panel (Qt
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

## Tests

`tests/inspector_tests.cpp` checks:
- the menu and the views after a cold boot of both models;
- a program halted by STOP in a GOSUB from a FOR loop (the state, one FOR
  loop, one GOSUB level, the array area, MEM as `MEM` shows it);
- the 11-pin port's devices, the CE-140F and the host drive together too;
- on made-up ROMs, the bank stack and an unset RAM.

Qt `inspector_beside_the_paper` checks the pills, the menus and the Pointers
view. Web `tests/paper.spec.js` checks Pointers.
