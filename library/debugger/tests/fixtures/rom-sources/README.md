# Excerpts of the published ROM sources

Short excerpts of Calc-U-SDK's annotated disassemblies (`machines/*/disasm/`, cuasm sources), for the reader of
`debugger/RomSource` (`rom_source_tests.cpp`) and the products' DAP tests: their headers (the dump's MD5), their
`.cpu` and `.org`, a few constants and code and data lines. No `.dbg.json` beside them: the comments give the lines.

- `pc1403h/PC1403-INTROM.asm`: `machines/pc1403/disasm/pc1403h/PC1403-INTROM.asm` (SC61860)
- `pc1500/PC-1500-A04.asm`: `machines/pc1500/disasm/a04/PC-1500-A04.asm` (LH5801)
- `pc1600/PC1600-P0-B0.asm`: `machines/pc1600/disasm/new/PC1600-P0-B0.asm` (Z-80), with one of its constants
- `pc1600/PC1600-P1-B3.asm`, `pc1600/PC1600-P1-B3B.asm`: `machines/pc1600/disasm/new/` (Z-80), the two halves of
  page B's bank 3 (banks 3a and 3b), the first lines of their jump tables
