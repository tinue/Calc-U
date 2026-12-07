# cuasm's debug info for the debugger parity test

Each source below converted by Calc-U-Asm's `cuasm convert --from sdas|zasm` and assembled by
`cuasm --debug NAME.asm` (the converted source, its binary, its `NAME.dbg.json`).

From sdas (Calc-U-Asm's M2 gate 4, `oracle/m2_gate4.py`):

- `pc1500a-program`, `pc1500-bus-rom`: Calc-U-SDK's two PC-1500 templates, as
  `../listings/sdas-lh5801/` keeps them with sdaslh5801's `.rst` and `.bin` (and the `PC1500.inc` they include);
- `memtest`: `../listings/sdas-lh5801/memtest.asm`;
- `rom`: the DAP fixture `../dap/pc1500-bus-rom/rom.asm`.

From zasm (Calc-U-Asm's M3 gate 4, `oracle/m3_gate4.py`), each in `../listings/zasm/` with zasm's `.lst` and `.bin`:

- `pc1600-program`, `pc1600-bus-rom`: Calc-U-SDK's two PC-1600 templates (v0.3.0), with the zasm `PC1600.inc` the
  program includes (converted, its far-call macros become banked constants: `B3RDSK = 0x4008 @ 0x03`);
- `hostdrive`: `firmware/pc1600-hostdrive/hostdrive.asm`, frozen;
- `include_main` (with `include_part.asm`), `page-b`, `pc1600-rom-dumper`: the zasm listing fixtures.

`pc1600-rom-dumper.lines`: the converter writes zasm's `a \ b` as two lines, so the converted source's lines move;
the file gives, for each line of the converted source, the zasm line it came from.

The scripts write them after checking that each binary equals the old assembler's; run them again after a change
to cuasm's debug info (`m2_gate4.py --sdas DIR` and `m3_gate4.py --zasm PATH` also make the frozen outputs again).

`cuasm_listing_tests.cpp` reads both through the product's listing formats: the lines (address, bytes, file name,
line) and the symbols must be the same, except zasm's segment names (`CODE`, `CODE_end`, `CODE_size`) and cuasm's
banked constants for zasm's far-call macros. The converted includes (`PC1500.inc`, `PC1600.inc`,
`include_part.asm`) are not kept here: the reader reads no source.
