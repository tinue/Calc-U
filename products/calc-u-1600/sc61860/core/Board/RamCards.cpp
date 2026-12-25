#include "Board/RamCards.hpp"

#include <algorithm>
#include <utility>

#include "Board/Board.hpp"

namespace c1403 {

bool RamCards::setCard(int slot, std::vector<std::uint8_t> bytes) {
    const std::size_t size = bytes.size();
    if (!has(slot) || !(layout_ == Layout::BelowRam ? fits1350(size) : layout_ == Layout::PagedPair ? fits1475(size) : fits(size)))
        return false;
    cards_[index(slot)] = std::move(bytes);
    ++revisions_[index(slot)];
    board_.remap();
    return true;
}

std::vector<std::uint8_t> RamCards::takeCard(int slot) {
    if (!has(slot)) return {};
    std::vector<std::uint8_t> out = std::exchange(cards_[index(slot)], {});
    ++revisions_[index(slot)];
    board_.remap();
    return out;
}

const std::vector<std::uint8_t>& RamCards::card(int slot) const {
    static const std::vector<std::uint8_t> kNone;
    return has(slot) ? cards_[index(slot)] : kNone;
}

void RamCards::write(std::uint16_t a, std::uint8_t v) {
    const std::optional<Cell> c = cell(a, c1_);
    if (!c) return;
    std::uint8_t& byte = cards_[c->slot][c->offset];
    if (byte == v) return;
    byte = v;
    ++revisions_[c->slot];
}

std::optional<RamCards::Stack> RamCards::stack() const {
    const std::uint8_t slot = board_.reg(BoardSpec::Register::Slot);
    if (slot & kSlotBanked) return std::nullopt;
    return Stack{(slot & 0x08) ? std::size_t{1} : std::size_t{0}, 0x10000u - (0x800u << (slot & 0x03))};
}

std::uint8_t RamCards::page() const { return board_.reg(BoardSpec::Register::CardPage); }

// Its signature, the format's first bytes [ROM:pc1475/b4-1475.rom@7C56].
bool RamCards::fileCard(std::size_t slot) const {
    constexpr std::array<std::uint8_t, 6> kSignature{0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5};
    const std::vector<std::uint8_t>& c = cards_[slot];
    return layout_ == Layout::PagedPair && !c.empty() && std::equal(kSignature.begin(), kSignature.end(), c.begin());
}

std::uint32_t RamCards::inWindow(std::size_t slot) const {
    return static_cast<std::uint32_t>(std::min<std::size_t>(cards_[slot].size(), 0x8000));
}

std::optional<RamCards::Cell> RamCards::cell(std::uint16_t a, bool c1, std::uint8_t page) const {
    // The cards' sizes are powers of two and their regions start at a
    // multiple of the largest, so an address repeats in a card by its low bits.
    const auto in = [&](std::size_t slot, std::uint32_t offset) -> std::optional<Cell> {
        const std::size_t size = cards_[slot].size();
        if (size == 0) return std::nullopt;
        return Cell{slot, offset & (size - 1)};
    };
    if (layout_ == Layout::Top) return in(0, a);
    if (layout_ == Layout::BelowRam) return in(0, a - 0x2000u);
    const std::optional<Stack> stacked = stack();
    if (!stacked) return in(c1 ? 1 : 0, page * 0x8000u + a - 0x8000u);
    const auto [top, topStart] = *stacked;
    if (a >= topStart) return in(top, a - topStart);
    const std::uint32_t below = inWindow(1 - top);
    if (below == 0 || a < topStart - below) return std::nullopt;
    return Cell{1 - top, a - (topStart - below)};
}

std::uint32_t RamCards::cardsStart() const {
    const auto size = [&](std::size_t slot) { return inWindow(slot); };
    if (layout_ == Layout::BelowRam) return 0x6000u - size(0);
    if (!pair(layout_)) return 0x10000u - size(0);
    const std::optional<Stack> stacked = stack();
    if (!stacked) return 0x10000u - size(c1_ ? 1 : 0);
    const auto [top, topStart] = *stacked;
    return size(top) == 0 ? 0x10000u : topStart - size(1 - top);
}

std::vector<std::uint8_t> RamCards::cardSwitchedOff(int slot) const {
    std::vector<std::uint8_t> out = card(slot);
    if (out.empty() || board_.cpu().off()) return out;
    switch (layout_) {
    case Layout::None: break;
    case Layout::Top: {
        // The OFF routine's mark: FF1E := A5, then FF00-FF1F copied to the card's
        // start + 06 [ROM:pc1460/introm.bin@04CE]. Without it the power-on code
        // asks MEMORY ALL CLEAR O.K.? [ROM:pc1460/extrom02.bin@417C].
        const auto system = out.end() - 0x100;   // FF00
        system[0x1E] = 0xA5;                     // how it was switched off: the POWER switch
        std::copy_n(system, 0x20, out.begin() + 0x06);
        break;
    }
    case Layout::BelowRam: {
        // The OFF routine copies the system cells 6F00-6F29 to the start + 06 of
        // the RAM that 6F00 names [ROM:pc1350/cpu-1350.rom@14EE]; the start takes
        // them back from there [ROM:pc1350/bas-1350.rom@86CA].
        // Only a card the ROM has set up: 6F00 names its start, b1 2000, b2 4000.
        if (!(board_.peek(kSystemCells) & (out.size() == 0x4000 ? 0x02 : 0x04))) break;
        for (std::size_t i = 0; i < kSavedCells; ++i) out[0x06 + i] = board_.peek(static_cast<std::uint16_t>(kSystemCells + i));
        break;
    }
    case Layout::Pair:
    case Layout::PagedPair: return pairSwitchedOff(index(slot));
    }
    return out;
}

// The OFF routine's mark: FFF4 := A5 and the system cells FFD6-FFFF
// copied into the header of the card that holds the BASIC memory
// [ROM:pc1360/B3-1360.rom@5938], [ROM:pc1360/cpu-1360.rom@10EA]. Without
// it the power-on code finds the card unformatted and asks to clear it
// [ROM:pc1360/B3-1360.rom@4B20]. The PC-1475's is the same
// [ROM:pc1475/b3-1475.rom@5E0E], [ROM:pc1475/cpu-1475.rom@11E7]; its RAM file
// card holds no BASIC memory, also while the ROM has it selected.
std::vector<std::uint8_t> RamCards::pairSwitchedOff(std::size_t want) const {
    std::array<std::vector<std::uint8_t>, 2> cards = cards_;
    const bool memoryC1 = c1_ && !fileCard(1);
    // A byte of the copies at real address `a`, bank C1 or C0 selected.
    const auto real = [&](std::uint16_t a, bool c1) -> std::uint8_t* {
        const std::optional<Cell> c = a < 0x8000 ? std::nullopt : cell(a, c1, 0);
        return c ? &cards[c->slot][c->offset] : nullptr;
    };
    // The BASIC memory's logical addresses (IYS_CARD,
    // [ROM:pc1360/cpu-1360.rom@131B]): real ones when it starts at 8000 or
    // above; else below 8000 bank C0 at 8000 higher, from 8000 bank C1.
    const std::uint8_t* high = real(0xFFF7, memoryC1);
    if (!high) return cards[want];
    const bool isReal = (*high & 0x80) != 0;
    const auto logical = [&](std::uint16_t a) -> std::uint8_t* {
        if (isReal) return real(a, memoryC1);
        return a >= 0x8000 ? real(a, true) : real(static_cast<std::uint16_t>(a + 0x8000), false);
    };
    if (std::uint8_t* mark = real(0xFFF4, memoryC1)) *mark = 0xA5;   // how it was switched off: the POWER switch
    const std::uint16_t base = static_cast<std::uint16_t>(*high << 8);
    const auto copy = [&](std::uint16_t from, std::uint16_t to, int n) {
        for (int i = 0; i < n; ++i) {
            const std::uint8_t* src = real(static_cast<std::uint16_t>(from + i), memoryC1);
            std::uint8_t* dst = logical(static_cast<std::uint16_t>(base + to + i));
            if (src && dst) *dst = *src;
        }
    };
    copy(0xFFD6, 0x06, 31);   // FFD6-FFF4 to base+06..24
    copy(0xFFF6, 0x26, 10);   // FFF6-FFFF to base+26..2F; FFF5 and base+25 left out
    return cards[want];
}

} // namespace c1403
