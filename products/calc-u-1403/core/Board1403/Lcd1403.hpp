#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "machine/Descriptor.hpp"
#include "machine/Display.hpp"

// The PC-1403's display: the SC43536's 192 bytes of RAM at 3000-30BF (image at
// 3100-31BF), 24 characters of 5 x 7 dots and the status symbols at
// 303C/303D/307C. Mapping: PC-1403-Ref PC-140x/PC-140x-Display.md (dot
// addressing, status symbols). The LCD is on while control-port bit b0 is set.

namespace c1403 {

class Lcd1403 {
public:
    static constexpr int kPositions = 24, kColumns = 5, kRows = 7;
    static constexpr std::size_t kRamSize = 0xC0;

    std::uint8_t read(std::uint8_t offset) const { return offset < kRamSize ? ram_[offset] : 0xFF; }
    void write(std::uint8_t offset, std::uint8_t v) {
        if (offset < kRamSize) ram_[offset] = v;
    }
    void setOn(bool on) { on_ = on; }
    bool on() const { return on_; }

    // RAM offset of position p (1-24), column c (0 = left .. 4 = right).
    static std::uint8_t columnOffset(int p, int c);

    calcu::machine::DisplayOutput output() const;
    static calcu::machine::DisplayDescriptor descriptor();

private:
    std::array<std::uint8_t, kRamSize> ram_{};
    bool on_ = false;
};

} // namespace c1403
