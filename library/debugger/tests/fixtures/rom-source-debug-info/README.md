# A ROM source with cuasm's debug info

For `rom_source_tests.cpp` (debugger/RomSource): a 16-byte SC61860 "ROM"
written as the ROM sources are (header with the dump's MD5, `; AAAA  bytes`
comments), assembled with `cuasm --raw --debug ROMLET.asm` (cuasm 0.7.0).

- `fresh/`: `ROMLET.asm`, its `ROMLET.dbg.json`, and `ROMLET.bin`, the
  "dump" (the tests give its bytes as the ROM image; the reader never reads
  it).
- `stale/`: the same `.dbg.json` and `.bin` beside an `ROMLET.asm` edited
  since (one comment line more): its MD5 no longer the debug info's, so the
  comments give the lines.
