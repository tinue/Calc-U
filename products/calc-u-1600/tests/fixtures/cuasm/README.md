# cuasm's debug info for the debugger parity test

Each source below converted by Calc-U-Asm's `cuasm convert --from sdas` and assembled by `cuasm --debug NAME.asm`
(the converted source, its `NAME.bin`, its `NAME.dbg.json`):

- `pc1500a-program`, `pc1500-bus-rom`: Calc-U-SDK's two PC-1500 templates, as
  `../listings/sdas-lh5801/` keeps them with sdaslh5801's `.rst` and `.bin` (and the `PC1500.inc` they include);
- `memtest`: `../listings/sdas-lh5801/memtest.asm`;
- `rom`: the DAP fixture `../dap/pc1500-bus-rom/rom.asm`.

Calc-U-Asm's `oracle/m2_gate4.py` writes them, after checking that each binary equals sdas's; run it again after a
change to cuasm's debug info (`--sdas DIR` also makes the templates' sdas outputs again from the SDK).

`cuasm_listing_tests.cpp` reads both through the product's listing formats: the lines (address, bytes, file name,
line) and the symbols must be the same. `pc1500-bus-rom.dbg.json` names `PC1500.inc` (converted), which is not kept
here: the reader reads no source.
