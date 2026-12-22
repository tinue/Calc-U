# PC-1403 program files for the loader tests

From Sharp-Data-Exchange 0.3.6, `tests/fixtures/pc1403/` (the release tag
`v0.3.6`), unchanged:

- `keywords`, `abbrev`, `quirks`, `program`: `NAME.bas` and `NAME.ram.bin`,
  the program area the real PC-1403H ROM stored in Calc-U-1600 when the
  lines of `NAME.bas` were typed, from the start pointer FF01 to the end
  pointer FF03 with both FF markers (sde's `make_fixtures.py`).
  To record one again, in the `calcu` harness (`--product c1403`) with the
  PC-1403H: `cold-boot`, `wait`, `key enter` (MEMORY ALL CLEAR), `key
  basic` twice (RUN, then PRO), then each line of `NAME.bas` with
  `type <line>` and `wait`; `peek SC61860 memory 0xFF01 4` gives the start
  and end pointers, and `peek SC61860 memory <start> <count> file=NAME.ram.bin`
  writes the area from the start to the end marker.
- `tap/CHRONO`, `tap/TEST64`, `tap/TEST65`: `.tap` images and their `.bas`
  listings, the examples of PhilippeCavenel/SharpManager-Updated (commit
  597e083), Apache License 2.0 (`tap/LICENSE-Apache-2.0`). PocketTools
  made the images; it drops the space after `REM` that the ROM keeps.

Made here:

- `tap/TEST64-PASS.tap`: `TEST64.tap` with the password `AB` (ID 71), by
  `make_password_tap.py`; `sde info` reads it as tape ID 71, password AB.
- `store5a.bin`: SC61860 code for &E030, `LIDP &E100`, `LIA &5A`, `STD`,
  `RTN` (10 E1 00 02 5A 52 37); `store5a.tap` is its `CSAVE M` image, by
  `sde convert --device pc1403 --start-address E030 store5a.bin store5a.tap`
  (sde 0.3.6).
