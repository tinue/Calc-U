# The SC61860 models' trace format, version 1

A trace records every instruction the SC61860 executes while it runs: the
harness's `trace <file>` … `trace off`, or the library's trace steps. The
machine writes the records (`core/Machine/Sc61860Machine.cpp`), the library's
trace session writes them into the file and keeps its size limit, and
`tools/read_trace.py` reads it. A change to the format changes all three and
this page, and raises the version.

The file is in the trace container of every Calc-U trace
([docs/formats/trace-container.md](../../../../../docs/formats/trace-container.md)):
the 16-byte file header, then records of `type u8, payload_length u16,
payload`, little-endian; a reader skips a type it does not know.

## File header

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `0x53433631` ('SC61'; the file holds the bytes `31 36 43 53`) |
| 4 | 2 | version 1, the only version; a reader refuses any other |
| 6 | 2 | model: 0 PC-1403H, 1 PC-1403, 2 PC-1401, 3 PC-1402, 4 PC-1421, 5 PC-1360, 6 PC-1261, 7 PC-1460, 8 PC-1350, 9 PC-1350J, 10 PC-1475 |
| 8 | 8 | reserved, 0 |

## Records

| Type | Name | Payload |
|---|---|---|
| 0x01 | session start | u64 Unix time (s); u32 tick rate: CPU cycles per second: 256 000 on the PC-1403H, PC-1403, PC-1421, PC-1261, PC-1460, PC-1350, PC-1350J and PC-1475, 192 000 on the PC-1401 and PC-1402 |
| 0x02 | instruction | 28 bytes, below |
| 0x03 | session end | u32 the number of instruction records in the file |

A file starts with the header and the session start and ends with the
session end, but for a trace that ends because the machine was built anew,
which has no session end.

An instruction record's payload:

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | the machine's tick count (CPU cycles) before the instruction |
| 8 | 2 | PC |
| 10 | 1 | the ROM bank latch (08–0B on the PC-1403, 00–03 on the PC-1460, 00–07 on the PC-1360 and the PC-1475), so that a PC in 4000–7FFF names its bank; 0 on the models without banks |
| 11 | 3 | the opcode and the two bytes after it, as the CPU fetches them |
| 14 | 4 | A, B, I, J after the instruction |
| 18 | 2 | X after the instruction |
| 20 | 2 | Y after the instruction |
| 22 | 3 | P, Q, R after the instruction |
| 25 | 2 | DP after the instruction |
| 27 | 1 | flags after the instruction: b0 C, b1 Z |

A halted CPU (control-port bit b2) and a machine that is switched off record
nothing; the next record's tick count shows the gap.

The machine writes each instruction's record as it runs it, so none is
lost: a trace of these models has no gap record.
