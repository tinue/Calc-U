// The pieces the CPU cores of every product trace and debug with: the trace
// container (TraceFormat), the frame ring (TraceRing), the breakpoint and
// watch maps (BreakpointSet, WatchSet).
#include "TestHarness.hpp"
#include "debugger/BreakpointSet.hpp"
#include "debugger/TraceFormat.hpp"
#include "debugger/TraceRing.hpp"
#include "debugger/WatchSet.hpp"
#include <cstdint>
#include <vector>

using namespace calcu::debugger;

TEST(trace_header_is_sixteen_bytes_little_endian) {
    std::vector<std::uint8_t> out;
    appendTraceHeader(out, {0x54493539, 2, 1});
    const std::vector<std::uint8_t> want{0x39, 0x35, 0x49, 0x54, 0x02, 0x00, 0x01, 0x00, 0, 0, 0, 0, 0, 0, 0, 0};
    CHECK(out == want);
    const auto h = readTraceHeader(out);
    CHECK(h && h->magic == 0x54493539 && h->version == 2 && h->model == 1);
    CHECK(!readTraceHeader(std::span<const std::uint8_t>(out).first(15)));
}

TEST(trace_record_frames_its_payload) {
    std::vector<std::uint8_t> out;
    TraceRecord(out, 0x42).u8(0xAA).u16(0x1234).u32(0x01020304).u64(0x0102030405060708ull);
    const std::uint8_t three[3] = {7, 8, 9};
    TraceRecord(out, 0x43).bytes(three);
    appendTraceGap(out, 5);
    CHECK_EQ(out.size(), std::size_t{3 + 15 + 3 + 3 + kTraceGapBytes});
    CHECK_EQ(out[0], 0x42);
    CHECK_EQ(out[1], 15);
    CHECK_EQ(out[2], 0);
    CHECK_EQ(out[4], 0x34);   // u16 low byte first
    CHECK_EQ(out[10], 0x08);  // u64 low byte first

    std::size_t at = 0;
    auto a = nextTraceRecord(out, at);
    CHECK(a && a->type == 0x42 && a->payload.size() == 15);
    auto b = nextTraceRecord(out, at);
    CHECK(b && b->type == 0x43 && b->payload.size() == 3 && b->payload[2] == 9);
    auto g = nextTraceRecord(out, at);
    CHECK(g && g->type == kTraceGap && g->payload.size() == 4 && g->payload[0] == 5);
    CHECK(!nextTraceRecord(out, at));
    CHECK_EQ(at, out.size());

    // A record cut off by the end of the file is not read.
    std::size_t cut = 0;
    CHECK(!nextTraceRecord(std::span<const std::uint8_t>(out).first(10), cut));
    CHECK_EQ(cut, std::size_t{0});
}

TEST(trace_buffer_takes_whole_records_within_the_budget) {
    TraceBuffer buf;
    buf.header({0x50433135, 3, 0});
    buf.record(kTraceSessionStart).u64(1);   // 11 bytes
    buf.record(0x02).u32(7);                 // 7 bytes
    buf.gap(3);                              // 7 bytes
    std::vector<std::uint8_t> out;
    CHECK(!buf.take(out, 15));               // not even the header
    CHECK(out.empty());
    CHECK(!buf.take(out, 16 + 11 + 6));      // the header and the start
    CHECK_EQ(out.size(), std::size_t{27});
    CHECK(!buf.take(out, 7));                // budgets count from what is waiting
    CHECK_EQ(out.size(), std::size_t{34});
    CHECK(buf.take(out, 100));
    CHECK_EQ(out.size(), std::size_t{41});
    CHECK(buf.empty());

    std::size_t at = kTraceHeaderBytes;
    int records = 0;
    while (nextTraceRecord(out, at)) ++records;
    CHECK_EQ(records, 3);
    CHECK_EQ(at, out.size());
}

TEST(trace_ring_drains_in_order_and_counts_what_it_lost) {
    TraceRing<std::uint32_t, 8> ring;
    std::uint32_t got[16];
    std::uint32_t lost = 99;
    CHECK_EQ(ring.drain(got, 16, &lost), 0u);
    CHECK_EQ(lost, 0u);
    for (std::uint32_t i = 0; i < 5; ++i) ring.push(i);
    CHECK_EQ(ring.drain(got, 3, &lost), 3u);
    CHECK(got[0] == 0 && got[2] == 2 && lost == 0);
    for (std::uint32_t i = 5; i < 20; ++i) ring.push(i);   // 17 undrained, 8 kept
    CHECK_EQ(ring.drain(got, 16, &lost), 8u);
    CHECK_EQ(lost, 9u);
    CHECK(got[0] == 12 && got[7] == 19);
    CHECK_EQ(ring.peek(got, 3), 3u);   // the newest, without consuming
    CHECK(got[0] == 17 && got[2] == 19);
    CHECK_EQ(ring.drain(got, 16, &lost), 0u);
}

TEST(breakpoint_set_add_remove_match) {
    BreakpointSet set;
    set.add(0x0000);
    set.add(0xFFFF);
    set.add(0x0040);
    CHECK(set.contains(0x0000) && set.contains(0xFFFF) && set.contains(0x0040));
    CHECK(!set.contains(0x0001) && !set.contains(0xFFFE) && !set.contains(0x003F) && !set.contains(0x0041));
    CHECK(set.check(0x0040) && set.consumeHit() && !set.consumeHit());
    CHECK(!set.check(0x0041) && !set.consumeHit());
    set.remove(0xFFFF);
    CHECK(!set.contains(0xFFFF) && set.contains(0x0000));
    set.clear();
    CHECK(!set.contains(0x0000) && !set.contains(0x0040));
}

TEST(watch_set_has_the_spaces_it_was_given) {
    WatchSet w(3);
    CHECK_EQ(w.spaces(), 3);
    w.add({0x0000, 0x0001, 0, true, false});   // read, space 0
    w.add({0xFFFF, 0xFFFF, 2, false, true});   // write, space 2
    w.add({0x1000, 0x1000, 3, true, true});    // a space it does not have: never matches
    w.add({0xFFF0, 0x000F, 0, true, true});    // wrapped: never matches
    w.check(0x0002, 0, false, 0);
    w.check(0x0001, 0, true, 0);               // a write where only reads are watched
    w.check(0xFFFF, 0, true, 1);               // the right address in the wrong space
    w.check(0x1000, 0, true, 3);
    w.check(0xFFF5, 0, false, 0);              // inside the wrapped range
    CHECK(!w.hitPending());
    w.check(0x0001, 0x5A, false, 0);
    w.check(0xFFFF, 0x77, true, 2);            // later hits don't replace the first
    CHECK(w.hitPending());
    const WatchSet::Hit hit = w.consumeHit();
    CHECK(hit.addr == 0x0001 && hit.value == 0x5A && !hit.write && hit.space == 0 && !w.hitPending());
    w.check(0xFFFF, 0x77, true, 2);
    CHECK(w.hitPending() && w.consumeHit().space == 2);
    CHECK_EQ(w.watches().size(), std::size_t{4});
    w.clear();
    w.check(0x0001, 0, false, 0);
    CHECK(!w.hitPending() && w.empty());
}
