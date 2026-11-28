# Calc-U-1403 trace format, version 1

A trace records every instruction the SC61860 executes while it runs: the
harness's `trace <file>` … `trace off`, or the library's trace steps. The
machine writes the records (`core/Machine/Sc61860Machine.cpp`), the library's
trace session writes them into the file and keeps its size limit, and
`tools/read_trace.py` reads it. A change to the format changes all three and
this page, and raises the version.

All numbers are little-endian.

| Bytes | Content |
|---|---|
| 4 | `SC61` |
| 1 | version, 1 |

Then records, each starting with its type byte:

| Type | Length | Content |
|---|---|---|
| 0x01 session start | 5 | tick rate (u32): CPU cycles per second, 256 000 on the PC-1403H |
| 0x02 instruction | 29 | see below |
| 0x03 session end | 5 | the number of instruction records in the file (u32) |

An instruction record:

| Offset | Bytes | Content |
|---|---|---|
| 0 | 1 | 0x02 |
| 1 | 8 | the machine's tick count (CPU cycles) before the instruction |
| 9 | 2 | PC |
| 11 | 1 | the ROM bank latch (08–0B on the PC-1403), so that a PC in 4000–7FFF names its bank |
| 12 | 3 | the opcode and the two bytes after it, as the CPU fetches them |
| 15 | 4 | A, B, I, J after the instruction |
| 19 | 2 | X after the instruction |
| 21 | 2 | Y after the instruction |
| 23 | 3 | P, Q, R after the instruction |
| 26 | 2 | DP after the instruction |
| 28 | 1 | flags after the instruction: b0 C, b1 Z |

A halted CPU (control-port bit b2) and a machine that is switched off record
nothing; the next record's tick count shows the gap.
