# PC-1261 program files for the loader tests

From Sharp-Data-Exchange `crates/sharpdx/tests/fixtures/pc1261/` (commit
afbca2b), unchanged: `NAME.bas` and `NAME.ram.bin`, the program area the real
PC-1261 ROM stored in Calc-U's harness when the lines of `NAME.bas` were typed,
from the BASIC start pointer to the end pointer with both FF markers.
libsharpdx was not used to make them.
