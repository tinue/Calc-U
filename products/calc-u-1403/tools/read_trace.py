#!/usr/bin/env python3
"""Reads a Calc-U-1403 trace file (format: docs/developer/Trace-Format.md).

  tools/read_trace.py <file>            one line per instruction
  tools/read_trace.py --json <file>     the records as JSON lines
  tools/read_trace.py --check <file>    parse only: exit 1 on a bad file,
                                        77 (skip) when the file is missing
"""

import argparse
import json
import struct
import sys
from pathlib import Path

VERSION = 1
START, INSTRUCTION, END = 0x01, 0x02, 0x03
INSTRUCTION_BYTES = 29  # with the record type
SKIP = 77


class TraceError(Exception):
    pass


def records(data: bytes):
    if data[:4] != b"SC61":
        raise TraceError("not a Calc-U-1403 trace (no SC61 header)")
    if len(data) < 5 or data[4] != VERSION:
        raise TraceError(f"version {data[4] if len(data) > 4 else '?'}, this reader knows {VERSION}")
    i = 5
    count = 0
    while i < len(data):
        kind = data[i]
        if kind == START:
            (rate,) = struct.unpack_from("<I", data, i + 1)
            yield {"record": "start", "tick_rate": rate}
            i += 5
        elif kind == INSTRUCTION:
            if i + INSTRUCTION_BYTES > len(data):
                raise TraceError(f"instruction record cut off at byte {i}")
            cycle, pc, bank = struct.unpack_from("<QHB", data, i + 1)
            code = data[i + 12 : i + 15]
            a, b, ii, j = data[i + 15 : i + 19]
            x, y = struct.unpack_from("<HH", data, i + 19)
            p, q, r = data[i + 23 : i + 26]
            (dp,) = struct.unpack_from("<H", data, i + 26)
            flags = data[i + 28]
            count += 1
            yield {
                "record": "instruction", "cycle": cycle, "pc": pc, "bank": bank, "code": code.hex(),
                "a": a, "b": b, "i": ii, "j": j, "x": x, "y": y, "p": p, "q": q, "r": r, "dp": dp,
                "c": flags & 1, "z": (flags >> 1) & 1,
            }
            i += INSTRUCTION_BYTES
        elif kind == END:
            (n,) = struct.unpack_from("<I", data, i + 1)
            if n != count:
                raise TraceError(f"end record counts {n} instructions, the file holds {count}")
            yield {"record": "end", "instructions": n}
            i += 5
        else:
            raise TraceError(f"unknown record type {kind:02X} at byte {i}")


def line(rec: dict) -> str:
    if rec["record"] != "instruction":
        return f"-- {rec['record']} " + " ".join(f"{k}={v}" for k, v in rec.items() if k != "record")
    bank = f"{rec['bank']:02X}:" if 0x4000 <= rec["pc"] < 0x8000 else "   "
    return (
        f"{rec['cycle']:>12} {bank}{rec['pc']:04X}  {rec['code']}  "
        f"A={rec['a']:02X} B={rec['b']:02X} I={rec['i']:02X} J={rec['j']:02X} X={rec['x']:04X} Y={rec['y']:04X} "
        f"P={rec['p']:02X} Q={rec['q']:02X} R={rec['r']:02X} DP={rec['dp']:04X} C={rec['c']} Z={rec['z']}"
    )


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("file", type=Path)
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--json", action="store_true")
    mode.add_argument("--check", action="store_true")
    a = ap.parse_args()
    if not a.file.is_file():
        print(f"read_trace.py: {a.file} not found", file=sys.stderr)
        return SKIP if a.check else 1
    try:
        for rec in records(a.file.read_bytes()):
            if a.check:
                continue
            print(json.dumps(rec) if a.json else line(rec))
    except (TraceError, struct.error) as e:
        print(f"read_trace.py: {a.file}: {e}", file=sys.stderr)
        return 1
    except BrokenPipeError:   # piped into head
        sys.stderr.close()
        return 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
