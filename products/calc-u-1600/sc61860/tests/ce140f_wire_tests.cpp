// The CE-140F's wire layer against the computer's side (Port11Computer.hpp).

#include <cstdint>
#include <optional>
#include <vector>

#include "Port11Computer.hpp"
#include "TestHarness.hpp"

using c1403::Ce140fWire;
using c1403::Port11Lines;

namespace {

struct Echo final : Ce140fWire::Link {
    Ce140fWire* wire = nullptr;
    std::vector<std::uint8_t> selects, bytes;
    std::vector<std::uint8_t> answer;   // sent after each received byte
    void selected(std::uint8_t code) override { selects.push_back(code); }
    void received(std::uint8_t b) override {
        bytes.push_back(b);
        if (!answer.empty()) wire->send(answer);
    }
};

using c1403::test::Computer;

} // namespace

TEST(ce140f_wire_select_and_bytes) {
    Echo link;
    Ce140fWire w(link);
    link.wire = &w;
    Computer pc{w, {}};
    CHECK(pc.select(0x41));
    CHECK(link.selects == (std::vector<std::uint8_t>{0x41}));
    link.answer = {0x00, 0xA5};
    CHECK(pc.sendByte(0x3C));
    CHECK(link.bytes == (std::vector<std::uint8_t>{0x3C}));
    CHECK(pc.recvByte() == std::optional<std::uint8_t>(0x00));
    CHECK(pc.recvByte() == std::optional<std::uint8_t>(0xA5));
    // The lines are released after a byte, and the drive listens again.
    CHECK_EQ(w.data(), 0);
    link.answer.clear();
    CHECK(pc.sendByte(0xFF));
    CHECK(link.bytes == (std::vector<std::uint8_t>{0x3C, 0xFF}));
}

TEST(ce140f_wire_select_codes) {
    Echo link;
    Ce140fWire w(link);
    link.wire = &w;
    Computer pc{w, {}};
    // 45 alone: answered, nothing follows.
    CHECK(pc.select(0x45));
    CHECK(link.selects == (std::vector<std::uint8_t>{0x45}));
    // Another device's code (the printer's 0F): no answer after XOUT drops.
    CHECK(!pc.select(0x0F));
    CHECK(link.selects.size() == 1);
    CHECK(!w.ack());
    // A new select ends a frame the computer left in the middle.
    CHECK(pc.select(0x41));
    pc.l.data = 0x05;
    pc.busy(true);   // half a byte, then BRK
    CHECK(pc.select(0x41));
    CHECK(link.selects == (std::vector<std::uint8_t>{0x45, 0x41, 0x41}));
    CHECK(link.bytes.empty());
}

TEST(ce140f_wire_answer_waits_for_ack_low) {
    // The computer's last byte ends with ACK low; the answer's first nibble
    // rises only after the lead-in.
    Echo link;
    Ce140fWire w(link);
    link.wire = &w;
    Computer pc{w, {}};
    CHECK(pc.select(0x41));
    link.answer = {0x12};
    pc.l.data = 0x0;
    CHECK(pc.sendByte(0x00) );
    CHECK(!w.ack());
    pc.pass(c1403::test::kMs);
    CHECK(w.ack());
    CHECK(pc.recvByte() == std::optional<std::uint8_t>(0x12));
}

// A long answer in parts: drained() queues the next one, and the computer
// sees no pause. sending() is true while a nibble is on the lines, a 0 too.
TEST(ce140f_wire_long_answer) {
    struct Parts final : Ce140fWire::Link {
        Ce140fWire* wire = nullptr;
        int left = 3, drains = 0;
        void selected(std::uint8_t) override {}
        void received(std::uint8_t) override { wire->send({0x00, 0x10}); }
        void drained() override {
            ++drains;
            if (left-- > 0) wire->send({0x00, 0x20});
        }
    } link;
    Ce140fWire w(link);
    link.wire = &w;
    Computer pc{w, {}};
    CHECK(pc.select(0x41));
    CHECK(pc.sendByte(0x00));
    CHECK(!w.sending());
    pc.pass(c1403::test::kMs);
    for (int part = 0; part < 4; ++part) {
        CHECK(w.ack() && w.sending() && w.data() == 0);
        CHECK(pc.recvByte() == std::optional<std::uint8_t>(0x00));
        CHECK(pc.recvByte() == std::optional<std::uint8_t>(part ? 0x20 : 0x10));
    }
    CHECK_EQ(link.drains, 4);
    CHECK(!w.ack() && !w.sending());
    // And one that comes late.
    pc.pass(500 * c1403::test::kMs);
    w.send({0x00});
    CHECK(pc.recvByte() == std::optional<std::uint8_t>(0x00));
    // BRK while a nibble is on the lines lets go of them.
    w.send({0x55});
    pc.pass(c1403::test::kMs);
    CHECK(w.sending());
    pc.l.xout = true;
    pc.apply();
    CHECK(!w.sending() && !w.ack());
}

// A computer that stops: the lines are let go, and the next select works.
TEST(ce140f_wire_gives_up) {
    constexpr std::uint64_t kSecond = 1000 * c1403::test::kMs;
    Echo link;
    Ce140fWire w(link);
    link.wire = &w;
    Computer pc{w, {}};
    CHECK(pc.select(0x41));
    pc.busy(true);   // in a nibble from the computer
    pc.pass(2 * kSecond);
    CHECK(w.ack());
    pc.pass(2 * kSecond);
    CHECK(!w.ack());
    for (const bool taken : {false, true}) {   // a nibble for the computer, not taken or half taken
        CHECK(pc.select(0x41));
        link.answer = {0x55};
        CHECK(pc.sendByte(0x00));
        pc.pass(c1403::test::kMs);
        CHECK(w.sending());
        if (taken) pc.busy(true);
        pc.pass((taken ? 2 : 11) * kSecond);
        CHECK(w.sending());
        pc.pass(2 * kSecond);
        CHECK(!w.sending() && !w.ack());
    }
    // Between two bytes it waits as long as it takes (COPY's change of disks).
    link.answer.clear();
    CHECK(pc.select(0x41));
    pc.pass(600 * kSecond);
    CHECK(pc.sendByte(0x77));
    CHECK(link.bytes.back() == 0x77);
}
