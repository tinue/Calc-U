# cuasm's debug info for the debugger parity test

The fixtures of `../sc61/`, each converted by Calc-U-Asm's `cuasm convert --from sc61` and assembled by
`cuasm --debug NAME.asm` (the converted source, its `NAME.bin`, its `NAME.dbg.json`). Calc-U-Asm's
`oracle/m1_gate4.py` writes them, after checking that each binary equals sc61's; run it again after a change
to cuasm's debug info.

`cuasm_listing_tests.cpp` reads both through the product's listing formats: the lines (address, bytes, file
name, line) and the symbols must be the same. `count.dbg.json` names `PC1403.inc` (the SDK's, converted),
which is not kept here: the reader reads no source.

`dapdemo-e1`, `-e2`, `-e3` (`.bin`, `.dbg.json`) are edits of `dapdemo.asm` for edit and continue
(`tests/dap/dap_tests.cpp`), each assembled as `dapdemo.asm` (so its debug info names that source) by
`cuasm --raw --debug dapdemo.asm` (cuasm 0.2.0): `-e1` has `lia 6` for `lia 5` (line 8), `-e2` is `-e1` with
`nopw` added as line 9, `-e3` is `-e2` without line 25 (SUB's second `inca`). Their sources are not kept.
