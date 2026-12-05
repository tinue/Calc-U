# PC-1401 program files for the loader tests

From Sharp-Data-Exchange 0.4.2, `tests/fixtures/pc1401/` (the release tag
`v0.4.2`), unchanged: `NAME.bas` and `NAME.ram.bin`, the program area the
real PC-1401 ROM stored in Calc-U-1403 when the lines of `NAME.bas` were
typed key by key, from the start pointer 46E1 to the end pointer 46E3 with
both FF markers (sde's `make_fixtures.py`).

- `keywords`, `abbrev`: every keyword, every prefix with a dot;
- `quirks`, `program`: the PC-1403's listings of the same names;
- `chars`: √, π and the shifted characters;
- `pc1403-words`: the PC-1403's keywords the PC-1401 lacks, stored as
  letters.
