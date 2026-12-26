#!/usr/bin/env python3
"""Reads the outputs of an SC61860 model's run: the trace (docs/developer/Trace-Format.md),
the coverage file (docs/formats/coverage.md) and the watch log (docs/formats/watch-log.md).

  tools/read_trace.py <trace>                     one line per instruction
  tools/read_trace.py --coverage <file>           one line per cell counted
  tools/read_trace.py --coverage --summary <file> the executed ranges per ROM image
  tools/read_trace.py --watch-log <file>          one line per hit
  ... --json <file>     the records as JSON lines
  ... --check <file>    parse only: exit 1 on a bad file, 77 (skip) when the file is missing

Plain lines name an address in the bank window 4000-7FFF BB:PPPP (bank, address),
so the three outputs line up; the summary names the ROM images as PC-1403-ROM-Dev does.
"""

import argparse
import json
import re
import struct
import sys
from pathlib import Path

MAGIC = 0x53433631  # 'SC61'
VERSION = 1
# generated: models (tools/gen_models.py)
MODELS = {
    0: "PC-1403H",
    1: "PC-1403",
    2: "PC-1401",
    3: "PC-1402",
    4: "PC-1421",
    5: "PC-1360",
    6: "PC-1261",
    7: "PC-1460",
    8: "PC-1350",
    9: "PC-1350J",
    10: "PC-1475",
}
# Those without ROM banks: no bank to name.
BANKLESS = {2, 3, 4, 6, 8, 9}
# end generated
HEADER_BYTES = 16
START, INSTRUCTION, END = 0x01, 0x02, 0x03
INSTRUCTION_PAYLOAD = 28
SKIP = 77
COVERAGE_HEADER = "calcu-coverage 1 "
WATCH_LOG_HEADER = "calcu-watch-log 1"
# The longest SC61860 instruction (CASE1, CASE2): a gap no longer than it
# between two instruction starts is still one run of code.
LONGEST_INSTRUCTION = 4


class TraceError(Exception):
    pass


def in_window(address: int) -> bool:
    return 0x4000 <= address < 0x8000


def where(address: int, bank, digits: int = 4) -> str:
    """BB:PPPP inside the bank window, the address padded to line up elsewhere."""
    prefix = f"{bank:02X}:" if bank is not None and in_window(address) else "   "
    return f"{prefix}{address:0{digits}X}"


# ---- the trace

def records(data: bytes):
    if len(data) < HEADER_BYTES:
        raise TraceError("not an SC61860 trace (no header)")
    magic, version, model = struct.unpack_from("<IHH", data, 0)
    if magic != MAGIC:
        raise TraceError("not an SC61860 trace (no SC61 header)")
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
            if model in BANKLESS:
                bank = None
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
        # a type this reader does not know is skipped (docs/formats/trace-container.md)


def trace_line(rec: dict) -> str:
    if rec["record"] != "instruction":
        return f"-- {rec['record']} " + " ".join(f"{k}={v}" for k, v in rec.items() if k != "record")
    return (
        f"{rec['cycle']:>12} {where(rec['pc'], rec['bank'])}  {rec['code']}  "
        f"A={rec['a']:02X} B={rec['b']:02X} I={rec['i']:02X} J={rec['j']:02X} X={rec['x']:04X} Y={rec['y']:04X} "
        f"P={rec['p']:02X} Q={rec['q']:02X} R={rec['r']:02X} DP={rec['dp']:04X} C={rec['c']} Z={rec['z']}"
    )


# ---- the text files: a header line, then lines of fields

HEX = re.compile(r"0x[0-9a-f]+")
BANK = re.compile(r"0x[0-9a-f]{2,}")
DECIMAL = re.compile(r"[0-9]+")


def text_lines(data: bytes):
    """The header line and the numbered lines after it."""
    try:
        text = data.decode("ascii")
    except UnicodeDecodeError as e:
        raise TraceError(f"not ASCII at byte {e.start}")
    if not text.endswith("\n"):
        raise TraceError("the last line is cut off (no line end)")
    lines = text[:-1].split("\n")
    return lines[0], enumerate(lines[1:], start=2)


def field(n: int, name: str, value: str, pattern, dash: bool = False):
    if dash and value == "-":
        return None
    if not pattern.fullmatch(value):
        raise TraceError(f"line {n}: {name} {value!r}")
    return int(value, 16) if value.startswith("0x") else int(value)


def coverage(data: bytes):
    head, lines = text_lines(data)
    h = head.split(" ")
    if not head.startswith(COVERAGE_HEADER) or len(h) != 4:
        raise TraceError("not a coverage file of version 1 (header calcu-coverage 1 <product> <model>)")
    yield {"record": "header", "version": 1, "product": h[2], "model": h[3]}
    for n, l in lines:
        f = l.split(" ")
        if len(f) != 7 or not f[0] or not f[1]:
            raise TraceError(f"line {n}: {len(f)} fields, a cell has 7")
        yield {
            "record": "cell", "target": f[0], "space": f[1],
            "bank": field(n, "bank", f[2], BANK, dash=True), "address": field(n, "address", f[3], HEX),
            "digits": len(f[3]) - 2, "exec": field(n, "exec", f[4], DECIMAL),
            "read": field(n, "read", f[5], DECIMAL), "write": field(n, "write", f[6], DECIMAL),
        }


def coverage_line(rec: dict) -> str:
    if rec["record"] != "cell":
        return f"-- {rec['record']} " + " ".join(f"{k}={v}" for k, v in rec.items() if k != "record")
    return (
        f"{rec['target']} {rec['space']:<6} {where(rec['address'], rec['bank'], rec['digits']):>7}  "
        f"exec {rec['exec']:>7}  read {rec['read']:>7}  write {rec['write']:>7}"
    )


# Of each model: the CPU's ROM, the BASIC ROM at 8000, the banks with their latch value.
IMAGES = {
    "PC-1403H": ("PC1403-INTROM", None, "PC1403-BANK{:02X}"),
    "PC-1403": ("PC1403-INTROM", None, "PC1403-BANK{:02X}"),
    "PC-1401": ("PC1401-CPU", "PC1401-BAS", None),
    "PC-1402": ("PC1401-CPU", "PC1401-BAS", None),
    "PC-1421": ("PC1421-CPU", "PC1421-BAS", None),
    "PC-1360": ("PC1360-CPU", None, "PC1360-B{:X}"),
    "PC-1475": ("PC1475-CPU", None, "PC1475-B{:X}"),
    "PC-1261": ("PC1260-CPU", "PC1260-BAS", None),
    "PC-1460": ("PC1460-INTROM", None, "PC1460-BANK{:02X}"),
    "PC-1350": ("PC1350-CPU", "PC1350-BAS", None),
    "PC-1350J": ("PC1350-CPU", "PC1350-BAS", None),
}


def image(model: str, space: str, address: int, bank) -> str:
    """The ROM image as PC-1403-ROM-Dev names it, the space where there is none."""
    if space != "memory" or model not in IMAGES:
        return space
    cpu, basic, banks = IMAGES[model]
    if address < 0x2000:
        return cpu
    if basic and address >= 0x8000:
        return basic
    if banks and bank is not None and in_window(address):
        return banks.format(bank)
    return space


def coverage_summary(recs):
    """Executed ranges, merged into runs: first to last instruction start."""
    model = "-"
    runs = []
    for rec in recs:
        if rec["record"] == "header":
            model = rec["model"]
            continue
        if rec["exec"] == 0:
            continue
        key = (rec["target"], image(model, rec["space"], rec["address"], rec["bank"]))
        last = runs[-1] if runs else None
        if last and last["key"] == key and rec["address"] - last["last"] <= LONGEST_INSTRUCTION:
            last["last"] = rec["address"]
            last["instructions"] += 1
            last["exec"] += rec["exec"]
        else:
            runs.append({"key": key, "first": rec["address"], "last": rec["address"],
                         "instructions": 1, "exec": rec["exec"]})
    for r in runs:
        yield {"record": "run", "target": r["key"][0], "image": r["key"][1], "first": r["first"],
               "last": r["last"], "instructions": r["instructions"], "exec": r["exec"]}


def summary_line(rec: dict) -> str:
    return (f"{rec['target']} {rec['image']:<13} {rec['first']:04X}-{rec['last']:04X}  "
            f"{rec['instructions']:>5} instructions  exec {rec['exec']:>8}")


def watch_log(data: bytes):
    head, lines = text_lines(data)
    if head != WATCH_LOG_HEADER:
        raise TraceError("not a watch log of version 1 (header calcu-watch-log 1)")
    yield {"record": "header", "version": 1}
    for n, l in lines:
        f = l.split(" ")
        if len(f) != 8 or not f[3] or not f[4]:
            raise TraceError(f"line {n}: {len(f)} fields, a hit has 8")
        if f[6] not in ("r", "w"):
            raise TraceError(f"line {n}: access {f[6]!r}, not r or w")
        yield {
            "record": "hit", "cycle": field(n, "cycle", f[0], DECIMAL, dash=True),
            "pc": field(n, "pc", f[1], HEX), "bank": field(n, "bank", f[2], BANK, dash=True),
            "target": f[3], "space": f[4], "address": field(n, "address", f[5], HEX),
            "digits": len(f[5]) - 2, "access": f[6], "value": field(n, "value", f[7], HEX, dash=True),
            "value_digits": len(f[7]) - 2,
        }


def watch_line(rec: dict) -> str:
    if rec["record"] != "hit":
        return f"-- {rec['record']} version={rec['version']}"
    cycle = "-" if rec["cycle"] is None else rec["cycle"]
    value = "-" if rec["value"] is None else f"{rec['value']:0{rec['value_digits']}X}"
    return (f"{cycle:>12} {where(rec['pc'], rec['bank'])}  {rec['target']} {rec['space']:<6} "
            f"{rec['address']:0{rec['digits']}X} {rec['access']} {value}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("file", type=Path)
    kind = ap.add_mutually_exclusive_group()
    kind.add_argument("--coverage", action="store_true", help="the file is a coverage file")
    kind.add_argument("--watch-log", action="store_true", help="the file is a watch log")
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--json", action="store_true")
    mode.add_argument("--check", action="store_true")
    ap.add_argument("--summary", action="store_true", help="with --coverage: the executed ranges")
    a = ap.parse_args()
    if a.summary and not a.coverage:
        ap.error("--summary goes with --coverage")
    if not a.file.is_file():
        print(f"read_trace.py: {a.file} not found", file=sys.stderr)
        return SKIP if a.check else 1
    data = a.file.read_bytes()
    if a.coverage:
        recs, line = coverage(data), coverage_line
        if a.summary and not a.check:
            recs, line = coverage_summary(recs), summary_line
    elif a.watch_log:
        recs, line = watch_log(data), watch_line
    else:
        recs, line = records(data), trace_line
    try:
        for rec in recs:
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
