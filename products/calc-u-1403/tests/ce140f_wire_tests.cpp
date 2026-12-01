// The CE-140F's wire layer against the computer's side (Ce140fComputer.hpp).

#include <cstdint>
#include <optional>
#include <vector>

#include "Ce140fComputer.hpp"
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
    pc.pass(Ce140fWire::kLeadInCycles);
    CHECK(w.ack());
    CHECK(pc.recvByte() == std::optional<std::uint8_t>(0x12));
}
