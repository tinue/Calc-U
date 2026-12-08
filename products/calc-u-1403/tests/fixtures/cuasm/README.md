# cuasm programs for the listing reader, the decoder and the DAP tests

Each `NAME.asm` assembled by Calc-U-Asm's `cuasm --raw --debug NAME.asm` (cuasm 0.7.0), which writes `NAME.bin` and
`NAME.dbg.json` beside it:

- `dapdemo`: a program for &E030 (the PC-1403H's RAM): a CALL of a subroutine to step over and out of, then two calls
  of &5D97 with ROM bank 0B, then 0A, switched in (3C00). 5D97 holds an RTN in both banks (Calc-U-SDK
  `machines/pc1403/disasm/pc1403h/PC1403-BANK0A.asm` and `…BANK0B.asm`), so both calls return at once; the program
  leaves bank 0B in for BASIC.
- `farcall`: a program for &E030 whose CALL of &1D46 (FAR_LINE_CLEAR, Calc-U-SDK
  `machines/pc1403/disasm/pc1403h/PC1403-INTROM.asm`) goes through the ROM's bank switching to B08:LINE_CLEAR at 5A4E
  and back.
- `rom0a`: a stand-in for a listing of ROM bank 0A: its RTN at 5D97 alone, bound with `bank: 0x0a`.
- `data`: a data line longer than four bytes, words, a text and an equate, then `ENTRY`.
- `opcodes`: every SC61860 opcode with its operands, for `decoder_tests.cpp`.
- `count`: Calc-U-SDK's c1403 template (`machines/pc1403/templates/pc1403h-program/NAME.asm` as `count.asm`), with
  the SDK's `PC1403.inc` beside it when assembled (not kept here: the listing reader reads no source).

`dap-pc1403h.pc1403h` is the DAP tests' clean start.

`dapdemo-e1`, `-e2`, `-e3` (`.bin`, `.dbg.json`) are edits of `dapdemo.asm` for edit and continue
(`tests/dap/dap_tests.cpp`), each assembled as `dapdemo.asm` (so its debug info names that source) by
`cuasm --raw --debug dapdemo.asm` (cuasm 0.2.0): `-e1` has `lia 6` for `lia 5` (line 8), `-e2` is `-e1` with
`nopw` added as line 9, `-e3` is `-e2` without line 25 (SUB's second `inca`). Their sources are not kept.
