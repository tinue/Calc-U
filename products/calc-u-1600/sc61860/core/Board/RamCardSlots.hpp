#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// The RAM card slots of a board: the PC-1360's two, the PC-1460's and
// the PC-1350's one. A card comes and goes at any time and keeps its bytes (it has a battery of
// its own): a cold start does not clear it, the ROM does.

namespace c1403 {

class RamCardSlots {
public:
    virtual ~RamCardSlots() = default;

    // The card in slot 0 (slot 1) or 1 (slot 2): its bytes, 2, 4, 8, 16 or
    // 32 KB (the PC-1350's 8 or 16); false (the slot unchanged) for another size or a slot the board
    // lacks. takeCard empties the slot and gives its bytes back; card() is
    // empty for an empty slot. The revision moves with each change of the
    // card's bytes and each change of card.
    virtual bool setCard(int slot, std::vector<std::uint8_t> bytes) = 0;
    virtual std::vector<std::uint8_t> takeCard(int slot) = 0;
    virtual const std::vector<std::uint8_t>& card(int slot) const = 0;
    virtual std::uint64_t cardRevision(int slot) const = 0;
    // The card in `slot` as switching off would leave it, for a card that
    // leaves the machine (saved, taken out): while the CPU runs, a copy with
    // the OFF routine's mark, else the card as it is, which then holds the
    // ROM's own mark. The card in the slot is not changed.
    virtual std::vector<std::uint8_t> cardSwitchedOff(int slot) const = 0;
    // The lowest address the cards fill as the CPU reaches them now, their
    // repeats left out; with no card the end of the cards' range (10000, the
    // PC-1350's 6000, where its own RAM starts).
    virtual std::uint32_t cardsStart() const = 0;

    static bool fits(std::size_t bytes) { return bytes >= 0x800 && bytes <= 0x8000 && (bytes & (bytes - 1)) == 0; }
    // The PC-1350's slot: its address decoding takes the CE-201M and the CE-202M.
    static bool fits1350(std::size_t bytes) { return bytes == 0x2000 || bytes == 0x4000; }
};

} // namespace c1403
