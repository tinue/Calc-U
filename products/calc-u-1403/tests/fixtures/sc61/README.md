# sc61 listings for the listing reader and the DAP tests

Each `NAME.asm` assembled with the SC61860 assembler sc61 Rev 0.04
(`sc61 NAME.asm /b`, which writes `NAME.lst` and `NAME.bin` beside it):

- `dapdemo`: a program for &E030 (the PC-1403H's RAM): a CALL of a
  subroutine to step over and out of, then two calls of &5D97 with ROM
  bank 0B, then 0A, switched in (3C00). 5D97 holds an RTN in both banks
  (PC-1403-ROM `disasm/pc1403h/PC1403-BANK0A.asm` and `…BANK0B.asm`), so
  both calls return at once; the program leaves bank 0B in for BASIC.
- `farcall`: a program for &E030 whose CALL of &1D46 (FAR_LINE_CLEAR,
  PC-1403-ROM `disasm/pc1403h/PC1403-INTROM.asm`) goes through the ROM's
  bank switching to B08:LINE_CLEAR at 5A4E and back.
- `rom0a`: a stand-in for a listing of ROM bank 0A: its RTN at 5D97 alone,
  bound with `bank: 0x0a`.
- `data`: data lines longer than four bytes (sc61 puts the rest on lines
  of their own) and an equate.
- `count`: Calc-U-SDK's c1403 template (`machines/pc1403/templates/pc1403h-program/NAME.asm` as `count.asm`), with
  the SDK's `PC1403.inc` beside it when assembled (not kept here: the listing reader reads no source). Written by
  Calc-U-Asm's `oracle/m1_gate4.py`.
