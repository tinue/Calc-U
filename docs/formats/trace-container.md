# Trace container [all]

Every product's binary trace file has this layout: Calc-U-59's
([trace.md](trace.md)) and Calc-U-1600's two: the PC-1500, PC-1500A and
PC-1600's ([trace-1600.md](trace-1600.md)) and the SC61860 models'
(`products/calc-u-1600/sc61860/docs/developer/Trace-Format.md`). Each
product's page gives its magic, its version, the model field and its own
records; this page gives what they share. The library writes the container
(`library/debugger/TraceFormat`); the products write their records into it.

All multi-byte fields are little-endian. Terms follow `docs/GLOSSARY.md`.

## 1. Layout

```
[file header, 16 bytes]
[record: type u8, payload_length u16, payload]
...
```

## 2. File header

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic: a u32 whose hex digits spell the format's four letters, the first the most significant (`0x54493539` 'TI59'). Like every field it is little-endian, so the file holds the letters last first (`39 35 49 54`) |
| 4 | 2 | version: the format's own number |
| 6 | 2 | model: the format's own field; 0 where the format names no model |
| 8 | 8 | reserved, 0 |

A reader checks the magic and the version and refuses a file whose
version it does not know.

## 3. Records

`payload_length` is the payload's size in bytes, without the 3 bytes of
type and length. A reader skips a record of a type it does not know, so a
format can gain a record type and keep its version.

Three record types are the same in every format:

| Type | Name | Payload |
|---|---|---|
| 0x01 | SESSION_START | begins with u64 Unix time (s); the format may add fields |
| 0x03 | SESSION_END | begins with the u32 count of the instruction records written; the format may add fields |
| 0x05 | TRACE_GAP | u32: frames lost to ring overflow |

Every other type is the format's own.

A file starts with the header and SESSION_START and ends with
SESSION_END, but for a trace that ends because a new machine was built
(it has no SESSION_END). A trace that reaches the size limit ends with
SESSION_END after the last whole record that fits.

**Gaps.** A CPU core puts its frames into a ring that the writer drains.
When the ring overflowed before a drain, the writer puts a TRACE_GAP
before the frames of that drain; it says how many frames were lost.
