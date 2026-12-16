# PC-1360 program files for the loader tests

From Sharp-Data-Exchange `crates/sharpdx/tests/fixtures/pc1360/` (commit
c676468, before its first release with the PC-1360), unchanged: `NAME.bas` and
`NAME.ram.bin`, the program area the real PC-1360 ROM (version 5) stored in
Calc-U-1403 when the lines of `NAME.bas` were typed in PRO mode, from the
start pointer FFD7 to the end pointer FFD9 with both FF markers, a 32 KB card
in slot 1 (sde's `make_fixtures.py`).

- `keywords`, `quirks`, `program`: every keyword, the ROM's quirks and
  compiled line numbers, a realistic program;
- `chars`: √, π and the shifted characters;
- `csave.tap`, `csave-password.tap`: the bytes the ROM sent for
  `CSAVE "CAL"` (ID 72) and `CSAVE "CAL","PW"` (ID 73) of
  `10 REM CAL`, `20 INPUT "A=";A`, `30 PRINT A*A`, `40 GOTO 20`
  (sde's `make_wav_fixtures.py`).
