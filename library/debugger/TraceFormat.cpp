#include "debugger/TraceFormat.hpp"

namespace calcu::debugger {

namespace {

void put16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v));
    out.push_back(static_cast<std::uint8_t>(v >> 8));
}
void put32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    put16(out, static_cast<std::uint16_t>(v));
    put16(out, static_cast<std::uint16_t>(v >> 16));
}
std::uint16_t get16(std::span<const std::uint8_t> b, std::size_t at) {
    return static_cast<std::uint16_t>(b[at] | (b[at + 1] << 8));
}

} // namespace

void appendTraceHeader(std::vector<std::uint8_t>& out, const TraceHeader& h) {
    put32(out, h.magic);
    put16(out, h.version);
    put16(out, h.model);
    out.insert(out.end(), 8, 0);   // reserved
}

void appendTraceGap(std::vector<std::uint8_t>& out, std::uint32_t lost) {
    TraceRecord(out, kTraceGap).u32(lost);
}

TraceRecord::TraceRecord(std::vector<std::uint8_t>& out, std::uint8_t type) : out_(out), head_(out.size()) {
    out_.push_back(type);
    put16(out_, 0);
}

void TraceRecord::grown() {
    const std::size_t n = out_.size() - head_ - kTraceRecordHeadBytes;
    out_[head_ + 1] = static_cast<std::uint8_t>(n);
    out_[head_ + 2] = static_cast<std::uint8_t>(n >> 8);
}

TraceRecord& TraceRecord::u8(std::uint8_t v) {
    out_.push_back(v);
    grown();
    return *this;
}
TraceRecord& TraceRecord::u16(std::uint16_t v) {
    put16(out_, v);
    grown();
    return *this;
}
TraceRecord& TraceRecord::u32(std::uint32_t v) {
    put32(out_, v);
    grown();
    return *this;
}
TraceRecord& TraceRecord::u64(std::uint64_t v) {
    put32(out_, static_cast<std::uint32_t>(v));
    put32(out_, static_cast<std::uint32_t>(v >> 32));
    grown();
    return *this;
}
TraceRecord& TraceRecord::bytes(std::span<const std::uint8_t> b) {
    out_.insert(out_.end(), b.begin(), b.end());
    grown();
    return *this;
}

void TraceBuffer::header(const TraceHeader& h) {
    if (!bytes_.empty()) return;
    appendTraceHeader(bytes_, h);
    headerBytes_ = kTraceHeaderBytes;
}

bool TraceBuffer::take(std::vector<std::uint8_t>& out, std::uint64_t budget) {
    if (bytes_.size() <= budget) {   // the usual case: all of it, whole records only
        out.insert(out.end(), bytes_.begin(), bytes_.end());
        clear();
        return true;
    }
    // The records frame themselves: walk their heads up to the budget.
    std::size_t upTo = 0;
    if (headerBytes_ != 0) {
        if (headerBytes_ > budget) return false;
        upTo = headerBytes_;
    }
    while (upTo + kTraceRecordHeadBytes <= bytes_.size()) {
        const std::size_t end = upTo + kTraceRecordHeadBytes + get16(bytes_, upTo + 1);
        if (end > budget) break;
        upTo = end;
    }
    headerBytes_ = upTo == 0 ? headerBytes_ : 0;
    out.insert(out.end(), bytes_.begin(), bytes_.begin() + static_cast<std::ptrdiff_t>(upTo));
    bytes_.erase(bytes_.begin(), bytes_.begin() + static_cast<std::ptrdiff_t>(upTo));
    return bytes_.empty();
}

void TraceBuffer::clear() {
    bytes_.clear();
    headerBytes_ = 0;
}

std::optional<TraceHeader> readTraceHeader(std::span<const std::uint8_t> file) {
    if (file.size() < kTraceHeaderBytes) return std::nullopt;
    TraceHeader h;
    h.magic = static_cast<std::uint32_t>(get16(file, 0)) | (static_cast<std::uint32_t>(get16(file, 2)) << 16);
    h.version = get16(file, 4);
    h.model = get16(file, 6);
    return h;
}

std::optional<TraceRecordView> nextTraceRecord(std::span<const std::uint8_t> file, std::size_t& at) {
    if (at + kTraceRecordHeadBytes > file.size()) return std::nullopt;
    const std::size_t length = get16(file, at + 1);
    if (at + kTraceRecordHeadBytes + length > file.size()) return std::nullopt;
    TraceRecordView r{file[at], file.subspan(at + kTraceRecordHeadBytes, length)};
    at += kTraceRecordHeadBytes + length;
    return r;
}

} // namespace calcu::debugger
