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

MAGIC = 0x53433631  # 'SC61'
VERSION = 1
MODELS = {0: "PC-1403H"}
HEADER_BYTES = 16
START, INSTRUCTION, END, GAP = 0x01, 0x02, 0x03, 0x05
INSTRUCTION_PAYLOAD = 28
SKIP = 77


class TraceError(Exception):
    pass


def records(data: bytes):
    if len(data) < HEADER_BYTES:
        raise TraceError("not a Calc-U-1403 trace (no header)")
    magic, version, model = struct.unpack_from("<IHH", data, 0)
    if magic != MAGIC:
        raise TraceError("not a Calc-U-1403 trace (no SC61 header)")
    if version != VERSION:
        raise TraceError(f"version {version}, this reader knows {VERSION}")
    yield {"record": "header", "version": version, "model": MODELS.get(model, model)}
    i = HEADER_BYTES
    count = 0
    while i < len(data):
        if i + 3 > len(data):
            raise TraceError(f"record head cut off at byte {i}")
        kind, length = struct.unpack_from("<BH", data, i)
        p = i + 3
        if p + length > len(data):
            raise TraceError(f"record {kind:02X} cut off at byte {i}")
        payload = data[p : p + length]
        i = p + length
        if kind == START:
            unix, rate = struct.unpack_from("<QI", payload)
            yield {"record": "start", "unix_time": unix, "tick_rate": rate}
        elif kind == INSTRUCTION:
            if length != INSTRUCTION_PAYLOAD:
                raise TraceError(f"instruction record of {length} bytes at byte {p - 3}")
            cycle, pc, bank = struct.unpack_from("<QHB", payload)
            code = payload[11:14]
            a, b, ii, j = payload[14:18]
            x, y = struct.unpack_from("<HH", payload, 18)
            pq, q, r = payload[22:25]
            (dp,) = struct.unpack_from("<H", payload, 25)
            flags = payload[27]
            count += 1
            yield {
                "record": "instruction", "cycle": cycle, "pc": pc, "bank": bank, "code": code.hex(),
                "a": a, "b": b, "i": ii, "j": j, "x": x, "y": y, "p": pq, "q": q, "r": r, "dp": dp,
                "c": flags & 1, "z": (flags >> 1) & 1,
            }
        elif kind == END:
            (n,) = struct.unpack_from("<I", payload)
            if n != count:
                raise TraceError(f"end record counts {n} instructions, the file holds {count}")
            yield {"record": "end", "instructions": n}
        elif kind == GAP:
            (lost,) = struct.unpack_from("<I", payload)
            yield {"record": "gap", "lost": lost}
        # a type this reader does not know is skipped (docs/formats/trace-container.md)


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
