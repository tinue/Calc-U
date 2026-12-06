#pragma once
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

// A minimal reader of Calc-U-1600's trace format, version 4, for
// the tests: what records a file holds, and the SC7852's frames with their
// bank selects. Constants MUST match
// core/PC1500/PC1500TraceFile.cpp (and tools/read_trace.py).

namespace tracetest {

// A TRACE_EVENT_Z80 frame's PC and the bank selects it carries.
struct Z80Banks {
    uint16_t pc = 0;
    uint8_t port31 = 0, port3d = 0, port28 = 0;
};

struct TraceSummary {
    bool headerOk = false;
    int firstRecordType = -1;
    int lastRecordType = -1;
    int sessionStartCount = 0;
    int traceEventCount = 0;
    int sessionEndCount = 0;
    int gapCount = 0;
    int z80EventCount = 0;          // 0x04 TRACE_EVENT_Z80 (the PC-1600's SC7852)
    bool truncated = false;
    bool allEventPayloads25 = true; // 25-byte TRACE_EVENT
    bool allZ80Payloads32 = true;   // 32-byte TRACE_EVENT_Z80
    std::vector<Z80Banks> z80;      // every TRACE_EVENT_Z80, in file order
};

inline uint32_t le32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
inline uint16_t le16(const uint8_t* p) { return uint16_t(uint16_t(p[0]) | (uint16_t(p[1]) << 8)); }

inline TraceSummary readTraceBytes(const std::vector<uint8_t>& buf) {
    TraceSummary s;
    if (buf.size() < 16) { s.truncated = true; return s; }
    s.headerOk = (le32(buf.data()) == 0x50433135u) && (le16(buf.data() + 4) == 4);

    size_t i = 16;
    while (i + 3 <= buf.size()) {
        uint8_t type = buf[i];
        uint16_t len = le16(buf.data() + i + 1);
        if (i + 3 + len > buf.size()) { s.truncated = true; break; }
        if (s.firstRecordType < 0) s.firstRecordType = type;
        s.lastRecordType = type;
        switch (type) {
            case 0x01: s.sessionStartCount++; break;
            case 0x02: s.traceEventCount++; if (len != 25) s.allEventPayloads25 = false; break;
            case 0x03: s.sessionEndCount++; break;
            case 0x04:
                s.z80EventCount++;
                if (len != 32) {
                    s.allZ80Payloads32 = false;
                    break;
                }
                s.z80.push_back({le16(buf.data() + i + 3 + 4), buf[i + 3 + 29], buf[i + 3 + 30], buf[i + 3 + 31]});
                break;
            case 0x05: s.gapCount++; break;
            default: break;
        }
        i += 3 + len;
    }
    return s;
}

inline TraceSummary readTrace(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    return readTraceBytes(std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()));
}


} // namespace tracetest
