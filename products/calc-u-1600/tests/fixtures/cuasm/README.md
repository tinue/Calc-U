# cuasm programs for the listing reader and the debugger tests

Each `NAME.asm` assembled by Calc-U-Asm's `cuasm --raw --debug NAME.asm`, which writes `NAME.bin` and `NAME.dbg.json`
beside it:

- `memtest`: `examples/pc1500/machine-code/memtest.asm` (LH5801, ENTRY 0x40C5): the listing tests, the DAP layer's rig
  (`MemtestRig.hpp`), the DAP tests and `tools/dap_scenarios.py`;
- `callx`: X+1 into X at &7C01 for the PC-1500A, called with `CALL &7C01,X`: no `.entry`, a `.usage` and a
  `.breakpoint` (the DAP tests' load without a start);
- `busrom`: a tiny PC-1500 bus ROM at &8000, entered with CALL &8000, its breakpoint at BUSHIT;
- `page-b`: two Z-80 instructions at 4000H, page B (the DAP tests' bank qualifier there);
- `pc1600-rom-dumper`: a menu-driven Z-80 program for the PC-1600 at C0C5H (`tools/dap_scenarios.py`).
