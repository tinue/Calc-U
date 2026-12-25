# The SC61860 debug target

Every SC61860 model offers one debug target, `SC61860`
(`core/Debug/Sc61860Debugging`), to the library's debugger: the harness's
`break`, `watch`, `watch-log`, `peek`, `poke`, `registers`, `set-register`, `pause`,
`step`, `resume`, `profile` and `coverage` (`docs/formats/harness.md` §5.5).

| Part | What it is |
|---|---|
| Registers | `A B I J X Y K L M N` (internal RAM 02, 03, 00, 01, 04-05, 06-07, 08-0B), `P Q R` (7 bits), `DP`, `PC` (16 bits), `C`, `Z` (1 bit); values before the next instruction, all writable |
| Space `memory` (index 0) | 65536 cells as the CPU addresses them: 0000-1FFF the mask ROM, on a model with ROM banks 4000-7FFF the ROM bank switched in, the board's map elsewhere (PC-1403-Ref PC-140x/PC-1403-Memory-Map.md, PC-1401-Memory-Map.md, PC-1350-1360/PC-1360-Memory-Map.md, PC-1350-Memory-Map.md). Code space |
| Bank window | The models with ROM banks (the others have neither a window nor a qualifier): 4000-7FFF, numbered by the value latched, as the trace's bank byte (`bank=0x0a` is the bank of latch 0A): `firstBank` and `banks` of the board (`BoardSpecs.cpp`), as a table in [the help](../../../help/07-debugger.md#the-sc61860-models). The latch is at 3C00 on the PC-1403H, PC-1403 and PC-1460, at 3400 on the PC-1360 and the PC-1475 |
| Space `iram` (index 1) | the 96 cells of internal RAM, 00-5F |
| Qualifier `bank` | The bank latched, as two hex digits (`0x0a`), written as `peek`'s `bank=`, `profile report`, the watch log and the coverage write it. A breakpoint with a bank holds only inside 4000-7FFF |
| Offers | watches, access marks, decoding, step over and out, a history of 32 instructions |

- A `peek` has no effect; with `bank=` it reads that bank's 4000-7FFF and
  leaves the latch alone. The harness reads `bank=` as any number
  (`bank=0x0a`, `bank=&0A`, `bank=10`); a bare `0A` is no number. A
  breakpoint's qualifier is text: `break SC61860 0x4262 bank=0x0a`.
- The bank of an instruction in 4000-7FFF, the latch value when it ran, goes
  with its count: `profile report` lists `SC61860 0x4262 bank=0x0a …`. The
  mask ROM and RAM have no bank. 0000-1FFF shows the mask ROM, as the code sees it
  (a read through DP gives the high address byte instead).
- A `poke` is the CPU's write: into 3C00 (the PC-1360 and PC-1475: 3400) it switches the bank. The ROMs and
  the addresses the board decodes to nothing refuse it.
- A watch sees every read and write an instruction makes of internal RAM and
  of memory (through DP, BA for DATA, the PC for MVMP and LDPC); fetching the
  instruction is none. One hit per cell and kind per instruction, with the
  value first read or last written, the instruction's address and its bank
  (as the profile's); the machine stops after the instruction. A watch of
  mode `log` (`watch … log`) gives these hits to the watch log
  (`docs/formats/watch-log.md`) and the run goes on.
- The exec counts of the profile and the coverage come from the machine
  itself (`setExecutionSink`: `Sc61860Machine::advance` gives each
  instruction with its address and bank), without the observer, so
  `coverage on` without marks costs little.
- The coverage's marks (`coverage on marks`) see the same accesses, each
  one counted (not once per instruction), a cell in 4000-7FFF by the bank
  switched in at the access; the coverage file (`docs/formats/coverage.md`)
  gives them beside the exec counts. Watches and marks run together: the
  CPU reports its accesses while either wants them.
- A watch hit carries the machine's ticks when its instruction started
  (`WatchHit::cycle`), the cycle the trace stamps the instruction with:
  the watch log's first field.
- A breakpoint stops before the instruction, also before the first one
  after a key wakes the CPU from a halt.

## Decoding

`decode` and `decodeWith` (`core/Debug/Sc61860Code`) write an instruction
in cuasm syntax, through libsharpdx's `cuasm_decode` (Calc-U-Asm
`docs/syntax.md` §12): as `cuasm disasm` writes it and the SDK's ROM
sources (Calc-U-SDK `machines/pc1403/disasm/`) are written, so that `disassemble`, the history and
the DAP's Disassembly view read as those sources:

| Operand | Written as | Example |
|---|---|---|
| n | `0x` and 2 hex digits | `lii 0x12`, `wait 0x20` |
| nm (LIDP, JP, JPxx, CALL) | the address's name, else `0x` and 4 hex digits | `lidp 0x3C00`, `call FARCALL_0A` |
| relative jump (`…p` forward, `…m` and `loop` back) | its target: the opcode's address + 1 ± n, as an address; the direction stays in the mnemonic (past an end of memory the address the assembler takes back, `jrp 0x10002`; the target wraps) | `jrnzm 0xE030` |
| LP | the opcode's low 6 bits | `lp 0x3F` |
| CAL | its target in 0000-1FFF, as an address | `cal 0x1D48` |
| PTC (CASE1) | the count in decimal, the return address | `ptc 2, 0xE0F0` |
| DTC (CASE2) | the opcode alone; its cells take in its table (the entries and the default) when the PTC that counts them stands right before it | `dtc` |

- An opcode cuasm writes no mnemonic with is a `.db` of its bytes with
  the instruction as the comment: a second opcode of a mnemonic
  (`.db 0xCD ; nopw`, `.db 0x73, 0x16 ; liih 0x16`), one no source
  documents `; unknown opcode` (`.db 0x16 ; unknown opcode`).
- Step over and out take each opcode's flow from cuasm, with one change:
  PTC counts as a call (it puts the return address of its DTC's call on
  the stack). The history keeps as many cells as cuasm's length (a DTC:
  one).
- With cells given (a history entry's) the decoder sees those cells only:
  a cell past them reads 0, and a DTC is one cell.
- `tests/decoder_tests.cpp` holds it against a cuasm program of every
  opcode (by name and operand values), the public PC-1403-ROM's
  sources where they are at hand, and each opcode's length against what
  the CPU core runs, at the top of memory too.

## Step over and out

- `flowAt`: CALL (78) and CAL (E0-FF) call; so does PTC (7A), which puts
  the return address of the routine its DTC jumps to on the stack. RTN
  (37) returns. Nothing else touches a return address: PUSH, POP, LOOP and
  LEAVE work on the byte at the top of the stack. JP (79), JRP (2C), JRM
  (2D) and DTC (69) always jump (`Jump`: a document made on the fly ends
  there).
- `passThrough`: the ROM's switching between banks, as the PC-1403-ROM
  listings show it (`core/Machine/ModelTables.cpp`): the CPU ROM's far calls,
  far jumps and fixed entry table, the `JP 40jj` they build in RAM, and each
  bank's jump vectors and far-call stubs from 4000 on. The ranges hold for the
  ROMs Models1403 checks by MD5. Nothing on the models without ROM banks.

  | Model | CPU ROM | `JP 40jj` | Vectors and stubs, to |
  |---|---|---|---|
  | PC-1403H, PC-1403, PC-1460 | 1D36-1FCF | FF8C-FF8E | 40FF; the first bank 420B |
  | PC-1360, ROM versions 5 and 2 | 1283-12DA (BANKCALL, BANKJUMP), 1A04-1A35 and 1E80-1F75 (CALL_BANKn, the entry table) | FF0D-FF0F | bank 0 to 7: 435D, 418A, 4143, 40CC, 414E, 4147, 4003, 4061 |
  | PC-1475 | 1380-13D9 (BANKCALL, BANKJUMP), 19D3-19E2, 1DFE-1E6E and 1E80-1FDE (CALL_BANKn, the entry table) | FD7D-FD7F | bank 0 to 7: 434C, 4212, 418C, 40FA, 4196, 4245, 41D4, 4123 |
- `callDepth` counts the calls less the returns carried out while the
  checks are on (a step always has them), not the R stack. The ROM's far
  call between the PC-1403's banks (1D48, 1D5E, 1D6E, 1D7A and their stubs)
  pops its caller's return address off the R stack onto its own bank stack
  (FF72), calls the routine in the bank, then pushes it back and returns
  (PC-1403-Ref `PC-140x/PC-140x-ROM-Routines.md`): with R alone a step over
  such a CALL would end inside the far call. Counted, it ends after the
  CALL in the caller's bank; a step out of the routine in the bank ends in
  the far call (1DC3), which is pass-through code: a DAP step goes on to
  its caller.
- A return without its call (a stack the ROM resets on an error) only
  lowers the count; a step over a call that never returns runs until a
  pause or a breakpoint.

## History

`history` gives the last 32 instructions carried out while the checks were
on (a breakpoint, a watch, a step or a pause pending: whatever the run
control checks), newest first: the address, the registers before the instruction
in `info()` order, its cells (up to 4; a DTC without its table) and its
text. Without the checks, `Sc61860Machine::advance` runs its own path and
nothing is kept.

## The DAP server's product part

The library's DAP server (`library/dap/`, [docs/DAP.md](../../../../../docs/DAP.md#the-sc61860-models))
runs on this target through the product's `app/SharpDapProduct`, built in
every tree but Emscripten, which asks for an SC61860 model:

- `app/AttachKeys1403`: the attach keys of a launch configuration and of a
  preset's `debug:` block (`FamilyPresetRules` adds that block to the
  preset vocabulary); `bank` is a qualifier from &00 to &0B (each model's own) written in hex ("0x0a"), as `qualifierNow()`
  gives it.
- Listings and symbol readers are the library's: cuasm's debug info
  (`debugger/CuasmListing`) and `.SYMBOLS:` tables
  (`debugger/ListingSymbolReaders`, `DebuggerSetup::symbolReaders`, also
  the harness's `symbols`).
- `loadProgram1403` (`app/DapLoad1403`): Build & Load through the program loader
  (`program::read` as machine code, `program::loadFile`); the default
  address is the listing's lowest line with bytes, the starting command
  the loader's `codeAdvice` (`CALL &<entry>`).
- The display text: `readDisplay` as the harness's `display-text` writes it.
- `romPlacements1403` (`app/DapLoad1403`): where each ROM image is seen, for the ROM sources of
  `romSources` (Calc-U-SDK `machines/*/disasm/`): `PC1403-INTROM` at 0000,
  `PC1403-BANK08`…`0B` at 4000 with `bank` 0x08…0x0b; `PC1460-INTROM` at 0000, `PC1460-BANK00`…`03` at 4000 with `bank`
  0x00…0x03; the PC-1401's, PC-1421's and PC-1261's CPU ROMs at 0000 and BASIC ROMs at 8000; the PC-1360's and the PC-1475's CPU ROMs
  at 0000 and their banks at 4000 with `bank` 0x00…0x07, those of the PC-1360's ROM
  version 2 too (`PC1360V2-BANKn.bin`). Where no source covers the PC, the server
  disassembles around it with this target's decoder; `bankAt` and
  `qualifierNow()` give such a document in 4000–7FFF its bank.

Hosts: the Qt app's `--dap <port>` and Settings ▸ Developer (`[debug]`),
the harness's `serve --dap`. Tests:
`CalcU1600Sc61860DapTests` (`tests/dap/`, the fixtures of `tests/fixtures/cuasm/`
and the excerpt of a ROM source in `tests/fixtures/rom-sources/`),
`CalcU1600Sc61860DapSmoke` and `…SmokeQt` (`tools/dap_scenarios.py`).
