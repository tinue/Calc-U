#!/usr/bin/env python3
"""
read_trace.py — PC-1500/1500A/1600 binary trace reader.

Parses a trace file (CALCU1500_TRACE.bin, CALCU1500A_TRACE.bin or
CALCU1600_TRACE.bin from the app's "TRACE" debug-panel button, after the
model, or the file a preset's `- trace:` step names; all written by the
Core writer `core/PC1500/PC1500TraceFile.cpp`) and either:
  • Prints a human-readable text trace to stdout (default)
  • Emits a JSON array (--json)

Two frame shapes share one file: `PCCpuFrame` (LH5801-shaped -- the
PC-1500/1500A's own CPU, or the PC-1600's LH5803 co-processor) and
`PCZ80CpuFrame` (the PC-1600's SC7852) -- both carry a `cpuId` byte
(0=unspecified/PC-1500, 1=SC7852, 2=LH5803, see core/TraceTypes.hpp's
`CPU_ID_*`) so a 'trace'/'trace_z80' record always says which physical CPU
emitted it.

Each frame's registers are the ones its instruction started from
(pre-execution, as the debugger shows them); the instruction's effect shows
in that CPU's next frame.

A SC7852 frame names its PC with the bank it ran in, BANK:PPPP: the page's
bank of port 31H, on page B's bank 3 `3a` or `3b` (port 3DH bit 2 = 1 / 0),
on page C's banks 2 and 3 the bank and the vertical bank of Slot 2's module
(port 28H, hex), `2/05`; the field is padded so that the lines line up
(docs/formats/trace-1600.md §2.4). Version 3 files carry no bank: their PCs
are padded alone.

Usage:
    python3 read_trace.py CALCU1600_TRACE.bin
    python3 read_trace.py --dedup CALCU1600_TRACE.bin   # drop consecutive same-PC frames (per CPU)
    python3 read_trace.py --json CALCU1600_TRACE.bin
"""

import sys
import struct
import json

# ── Constants (must match core/PC1500/PC1500TraceFile.cpp) ──

MAGIC   = 0x50433135   # 'PC15'
VERSION = 4            # the SC7852's frames carry its bank selects
VERSIONS = (3, 4)      # version 3 (no bank selects) is still read
Z80_PAYLOAD = {3: 29, 4: 32}
BANK_WIDTH = 4         # the bank field of a PC: '  3a', '2/05'

REC_SESSION_START = 0x01
REC_TRACE_EVENT   = 0x02
REC_SESSION_END   = 0x03
REC_TRACE_EVENT_Z80 = 0x04
REC_TRACE_GAP     = 0x05

CPU_ID_UNSPECIFIED = 0
CPU_ID_SC7852       = 1
CPU_ID_LH5803        = 2
CPU_ID_NAMES = {CPU_ID_UNSPECIFIED: '-', CPU_ID_SC7852: 'SC7852', CPU_ID_LH5803: 'LH5803'}

# T register bit layout, per core/TraceTypes.hpp: bit0=C,1=IE,2=Z,3=V,4=H
T_BIT_C  = 0x01
T_BIT_IE = 0x02
T_BIT_Z  = 0x04
T_BIT_V  = 0x08
T_BIT_H  = 0x10

# ── Low-level reader ────────────────────────────────────────────────────────

def _read_exact(f, n):
    data = f.read(n)
    if len(data) != n:
        raise EOFError(f"Expected {n} bytes, got {len(data)}")
    return data

def _parse_file_header(f):
    hdr = _read_exact(f, 16)
    magic, version = struct.unpack_from('<IH', hdr, 0)
    if magic != MAGIC:
        raise ValueError(f"Bad magic: 0x{magic:08X} (expected 0x{MAGIC:08X})")
    if version not in VERSIONS:
        hint = " (v2 files hold post-execution registers; capture the trace again)" if version == 2 else ""
        raise ValueError(f"Unsupported version: {version} (expected {VERSION} or 3){hint}")
    return version

def z80_bank(pc, port31, port3d, port28):
    """The bank the SC7852 saw at `pc`: '3a'/'3b' for page B's bank 3,
    'b/vv' for page C's Slot 2 banks 2 and 3 (vv: port 28H), else the page's bank."""
    page = pc >> 14
    if page == 0:
        return str(port31 & 0x01)
    if page == 1:
        bank = (port31 >> 1) & 0x07
        if bank == 3:
            return '3a' if port3d & 0x04 else '3b'
        return str(bank)
    if page == 2:
        bank = (port31 >> 4) & 0x07
        if bank in (2, 3):
            return f'{bank}/{port28:02X}'
        return str(bank)
    return str((port31 >> 7) & 0x01)

def where(pc, bank=None):
    """BANK:PPPP, or the address padded to the same width without a bank."""
    prefix = f'{bank:>{BANK_WIDTH}}:' if bank is not None else ' ' * (BANK_WIDTH + 1)
    return f'{prefix}{pc:04X}'

def _parse_trace_event(payload):
    """25-byte TRACE_EVENT payload (LH5801-shaped) -> dict. See
    core/PC1500/PC1500TraceFile.cpp's frame-writing code for the exact field
    order this mirrors. Used by both the PC-1500/1500A's own CPU and the
    PC-1600's LH5803 co-processor -- 'cpuId' says which."""
    if len(payload) != 25:
        raise ValueError(f"TRACE_EVENT payload length {len(payload)}, expected 25")

    (seqno, pc, opcode, cycles, a, xl, xh, yl, yh, ul, uh,
     s, t, pu, pv, disp, tm, cpu_id) = struct.unpack_from('<IHHB BBBBBBB HB BBB H B', payload, 0)

    return {
        'type':   'trace',
        'cpuId':  cpu_id,
        'cpu':    CPU_ID_NAMES.get(cpu_id, f'?{cpu_id}'),
        'seqno':  seqno,
        'pc':     f'{pc:04X}',
        'opcode': f'{opcode:04X}',
        'cycles': cycles,
        'A':      f'{a:02X}',
        'XL':     f'{xl:02X}', 'XH': f'{xh:02X}',
        'YL':     f'{yl:02X}', 'YH': f'{yh:02X}',
        'UL':     f'{ul:02X}', 'UH': f'{uh:02X}',
        'S':      f'{s:04X}',
        'T':      t,
        'C':      1 if (t & T_BIT_C) else 0,
        'IE':     1 if (t & T_BIT_IE) else 0,
        'Z':      1 if (t & T_BIT_Z) else 0,
        'V':      1 if (t & T_BIT_V) else 0,
        'H':      1 if (t & T_BIT_H) else 0,
        'PU':     f'{pu:02X}', 'PV': f'{pv:02X}',
        'DISP':   disp,
        'TM':     tm,
    }

def _parse_trace_event_z80(payload, version=VERSION):
    """TRACE_EVENT_Z80 payload -> dict (the PC-1600's SC7852): 32 bytes, 29
    in a version 3 file (no bank selects). See
    core/PC1500/PC1500TraceFile.cpp's Z80 frame-writing code for the exact
    field order this mirrors."""
    expected = Z80_PAYLOAD[version]
    if len(payload) != expected:
        raise ValueError(f"TRACE_EVENT_Z80 payload length {len(payload)}, expected {expected}")

    (seqno, pc, opcode, cycles, cpu_id, af, bc, de, hl, ix, iy, sp,
     i_reg, r_reg, iff1, iff2, im) = struct.unpack_from('<IHHBB HHHHHHH BBBBB', payload, 0)

    rec = {
        'type':   'trace_z80',
        'cpuId':  cpu_id,
        'cpu':    CPU_ID_NAMES.get(cpu_id, f'?{cpu_id}'),
        'seqno':  seqno,
        'pc':     f'{pc:04X}',
        'opcode': f'{opcode:04X}',
        'cycles': cycles,
        'AF':     f'{af:04X}', 'BC': f'{bc:04X}', 'DE': f'{de:04X}', 'HL': f'{hl:04X}',
        'IX':     f'{ix:04X}', 'IY': f'{iy:04X}', 'SP': f'{sp:04X}',
        'I':      f'{i_reg:02X}', 'R': f'{r_reg:02X}',
        'IFF1':   iff1, 'IFF2': iff2,
        'IM':     im,
        'bank':   None,
    }
    if version >= 4:
        port31, port3d, port28 = struct.unpack_from('<BBB', payload, 29)
        rec.update({'31H': f'{port31:02X}', '3DH': f'{port3d:X}', '28H': f'{port28:02X}',
                    'bank': z80_bank(pc, port31, port3d, port28)})
    return rec

def _parse_session_start(payload):
    ts, = struct.unpack_from('<Q', payload, 0)
    return {'type': 'session_start', 'timestamp': ts}

def _parse_session_end(payload):
    count, = struct.unpack_from('<I', payload, 0)
    return {'type': 'session_end', 'eventCount': count}

def _parse_trace_gap(payload):
    count, = struct.unpack_from('<I', payload, 0)
    return {'type': 'gap', 'lostFrames': count}

# ── Public API ────────────────────────────────────────────────────────────

def load_trace(path):
    """Parse a trace file and return a list of record dicts.

    Record types: 'session_start', 'session_end', 'trace', 'gap'.
    Each 'trace' record is tagged with '_trace_index' (1-indexed).
    """
    records = []
    trace_index = 0
    with open(path, 'rb') as f:
        try:
            version = _parse_file_header(f)
        except (ValueError, EOFError) as exc:
            raise ValueError(f"Cannot read {path}: {exc}") from exc

        while True:
            hdr = f.read(3)
            if len(hdr) == 0:
                break
            if len(hdr) < 3:
                break  # truncated file -- stop gracefully
            rec_type = hdr[0]
            payload_len = struct.unpack_from('<H', hdr, 1)[0]
            payload = f.read(payload_len)

            if rec_type == REC_SESSION_START:
                records.append(_parse_session_start(payload))
            elif rec_type == REC_TRACE_EVENT:
                trace_index += 1
                rec = _parse_trace_event(payload)
                rec['_trace_index'] = trace_index
                records.append(rec)
            elif rec_type == REC_TRACE_EVENT_Z80:
                trace_index += 1
                rec = _parse_trace_event_z80(payload, version)
                rec['_trace_index'] = trace_index
                records.append(rec)
            elif rec_type == REC_SESSION_END:
                records.append(_parse_session_end(payload))
            elif rec_type == REC_TRACE_GAP:
                records.append(_parse_trace_gap(payload))
            # Unknown types: skip (forward-compatible per spec)

    return records

def trace_events_only(records):
    """Filter to just 'trace'/'trace_z80' records (drops session/gap markers)."""
    return [r for r in records if r['type'] in ('trace', 'trace_z80')]

# ── Human-readable formatter ────────────────────────────────────────────────

def _format_trace_record(rec):
    flags = ''.join([
        'C' if rec['C'] else '-',
        'I' if rec['IE'] else '-',
        'Z' if rec['Z'] else '-',
        'V' if rec['V'] else '-',
        'H' if rec['H'] else '-',
    ])
    line1 = (f"{rec['_trace_index']:>8d} [{rec['cpu']:>6s}]  PC={where(int(rec['pc'], 16))} OP={rec['opcode']} "
             f"cyc={rec['cycles']:<3d} T={flags}")
    line2 = (f"          A={rec['A']} X={rec['XH']}{rec['XL']} Y={rec['YH']}{rec['YL']} "
              f"U={rec['UH']}{rec['UL']} S={rec['S']}")
    line3 = f"          PU={rec['PU']} PV={rec['PV']} DISP={rec['DISP']} TM={rec['TM']}"
    return '\n'.join([line1, line2, line3])

def _format_trace_record_z80(rec):
    line1 = (f"{rec['_trace_index']:>8d} [{rec['cpu']:>6s}]  PC={where(int(rec['pc'], 16), rec['bank'])} "
             f"OP={rec['opcode']} cyc={rec['cycles']:<3d} IFF1={rec['IFF1']} IFF2={rec['IFF2']} IM={rec['IM']}")
    line2 = (f"          AF={rec['AF']} BC={rec['BC']} DE={rec['DE']} HL={rec['HL']} "
             f"IX={rec['IX']} IY={rec['IY']} SP={rec['SP']}")
    line3 = f"          I={rec['I']} R={rec['R']}"
    if rec['bank'] is not None:
        line3 += f" 31H={rec['31H']} 3DH={rec['3DH']} 28H={rec['28H']}"
    return '\n'.join([line1, line2, line3])

def _apply_dedup(records):
    """Keep only records where PC changes, tracked separately per CPU;
    non-trace records always kept."""
    deduped = []
    last_pc = {}
    for rec in records:
        if rec['type'] not in ('trace', 'trace_z80'):
            deduped.append(rec)
        else:
            cpu_id = rec['cpuId']
            if rec['pc'] != last_pc.get(cpu_id):
                deduped.append(rec)
                last_pc[cpu_id] = rec['pc']
    return deduped

def format_as_log(records, dedup=False):
    if dedup:
        records = _apply_dedup(records)

    out = []
    for rec in records:
        t = rec['type']
        if t == 'session_start':
            import datetime
            ts = datetime.datetime.fromtimestamp(rec['timestamp'])
            out.append(f"\n; SESSION START  {ts.isoformat()}\n")
        elif t == 'session_end':
            out.append(f"; SESSION END  events={rec['eventCount']}\n")
        elif t == 'gap':
            out.append(f"; GAP  lostFrames={rec['lostFrames']}\n")
        elif t == 'trace':
            out.append(_format_trace_record(rec))
        elif t == 'trace_z80':
            out.append(_format_trace_record_z80(rec))
    return '\n'.join(out)

# ── Entry point ─────────────────────────────────────────────────────────────

def main():
    args = sys.argv[1:]
    as_json = '--json' in args
    dedup = '--dedup' in args
    paths = [a for a in args if not a.startswith('--')]
    if not paths:
        print(__doc__)
        sys.exit(1)

    for path in paths:
        records = load_trace(path)
        if as_json:
            print(json.dumps(records, indent=2))
        else:
            print(format_as_log(records, dedup=dedup))

if __name__ == '__main__':
    main()
