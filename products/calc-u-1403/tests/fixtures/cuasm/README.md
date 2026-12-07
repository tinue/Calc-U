# cuasm's debug info for the debugger parity test

The fixtures of `../sc61/`, each converted by Calc-U-Asm's `cuasm convert --from sc61` and assembled by
`cuasm --debug NAME.asm` (the converted source, its `NAME.bin`, its `NAME.dbg.json`). Calc-U-Asm's
`oracle/m1_gate4.py` writes them, after checking that each binary equals sc61's; run it again after a change
to cuasm's debug info.

`cuasm_listing_tests.cpp` reads both through the product's listing formats: the lines (address, bytes, file
name, line) and the symbols must be the same. `count.dbg.json` names `PC1403.inc` (the SDK's, converted),
which is not kept here: the reader reads no source.
