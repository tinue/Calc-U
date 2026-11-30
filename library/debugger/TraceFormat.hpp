#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// The trace container every product's trace file is written in
// (docs/formats/trace-container.md): a 16-byte file header, then records of
// [type u8][payload length u16][payload], little-endian. The product gives
// the magic, the version, the model field and its own record types and
// payloads; the session start, session end and gap records have the same
// type in every product. A reader skips a type it does not know.
// TraceRecorder (TraceSession.hpp) hands the bytes to the trace session.

namespace calcu::debugger {

inline constexpr std::size_t kTraceHeaderBytes = 16;
inline constexpr std::size_t kTraceRecordHeadBytes = 3;   // type, payload length

// The record types every product shares. Their payloads are the product's,
// apart from the gap's; a session start begins with u64 Unix time (s), a
// session end with the u32 count of the instruction records written.
inline constexpr std::uint8_t kTraceSessionStart = 0x01;
inline constexpr std::uint8_t kTraceSessionEnd = 0x03;
inline constexpr std::uint8_t kTraceGap = 0x05;   // u32: frames lost to the ring
inline constexpr std::size_t kTraceGapBytes = kTraceRecordHeadBytes + 4;
inline constexpr std::size_t kTraceSessionEndBytes = kTraceRecordHeadBytes + 4;   // a session end of the count alone

struct TraceHeader {
    // Four ASCII letters as a u32, the first the most significant
    // ('TI59' = 0x54493539); little-endian like every field, so the file
    // holds them last letter first.
    std::uint32_t magic = 0;
    std::uint16_t version = 0;
    std::uint16_t model = 0;     // the product's; 0 where it names none
};

void appendTraceHeader(std::vector<std::uint8_t>& out, const TraceHeader&);
void appendTraceGap(std::vector<std::uint8_t>& out, std::uint32_t lost);

// One record appended to a byte vector: the head at construction, then the
// payload field by field; each field keeps the head's length right, so the
// record is whole after every call. A payload is at most 65535 bytes.
class TraceRecord {
public:
    TraceRecord(std::vector<std::uint8_t>& out, std::uint8_t type);
    TraceRecord& u8(std::uint8_t);
    TraceRecord& u16(std::uint16_t);
    TraceRecord& u32(std::uint32_t);
    TraceRecord& u64(std::uint64_t);
    TraceRecord& bytes(std::span<const std::uint8_t>);

private:
    void grown();
    std::vector<std::uint8_t>& out_;
    std::size_t head_;
};

// Whole records waiting for the trace session, which takes them a budget
// at a time (TraceRecorder::take): a machine that writes records while it
// runs keeps them here.
class TraceBuffer {
public:
    // The file header, which take() hands on as one piece with the
    // records; only into an empty buffer.
    void header(const TraceHeader&);
    TraceRecord record(std::uint8_t type) { return TraceRecord(bytes_, type); }
    void gap(std::uint32_t lost) { appendTraceGap(bytes_, lost); }
    // Appends the header (if waiting) and the whole records that fit in
    // `budget` bytes; false: more are waiting.
    bool take(std::vector<std::uint8_t>& out, std::uint64_t budget);
    bool empty() const { return bytes_.empty(); }
    void clear();

private:
    std::vector<std::uint8_t> bytes_;
    std::size_t headerBytes_ = 0;   // the header at the start, not taken yet
};

// Reading, for tests and tools.
std::optional<TraceHeader> readTraceHeader(std::span<const std::uint8_t> file);
struct TraceRecordView {
    std::uint8_t type = 0;
    std::span<const std::uint8_t> payload;
};
// The record at `at` (past the header: kTraceHeaderBytes for the first);
// `at` moves past it. Nothing at the end of the file or for a record cut
// off by it.
std::optional<TraceRecordView> nextTraceRecord(std::span<const std::uint8_t> file, std::size_t& at);

} // namespace calcu::debugger
