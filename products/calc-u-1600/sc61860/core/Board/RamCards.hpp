#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "Board/RamCardSlots.hpp"

// The RAM card slots of a board and how their cards answer the CPU. The
// board's address decoding (Board) says where the cards' region lies.

namespace c1403 {

class Board;

class RamCards final : public RamCardSlots {
public:
    enum class Layout {
        None,
        // The PC-1460's one slot: a card of 2-32 KB at the top of 8000-FFFF
        // with images below, which its ROM's probe looks for
        // [ROM:pc1460/extrom02.bin@4507].
        Top,
        // The PC-1350's one slot, 2000-5FFF: 16 KB (CE-202M) from 2000; 8 KB
        // (CE-201M) at 4000-5FFF with its image at 2000-3FFF.
        BelowRam,
        // The PC-1360's two in 8000-FFFF: slot 1 is RAM bank C0, slot 2 C1,
        // port F b2 selects. With 04 in SLOT (the ROM's setting to probe a
        // card, and for two cards above 32 KB) the selected card fills
        // 8000-FFFF, repeating in it. With 08-0B (two cards of 32 KB or less
        // together) slot 2's card of 2, 4, 8 or 16 KB sits at the top and
        // slot 1's card just below it; 00-03 (only the ROM's self-test) put
        // slot 1 at the top with that size. How the gate array decodes SLOT
        // is read off the ROM's uses (unverified); below the cards it reads
        // the open bus.
        Pair,
    };
    static constexpr std::uint8_t kSlotBanked = 0x04;   // SLOT: one card at a time

    // The slots empty.
    RamCards(Board& board, Layout layout) : board_(board), layout_(layout) {}

    std::size_t slotCount() const { return layout_ == Layout::None ? 0 : layout_ == Layout::Pair ? 2 : 1; }

    // RamCardSlots.
    bool setCard(int slot, std::vector<std::uint8_t> bytes) override;
    std::vector<std::uint8_t> takeCard(int slot) override;
    const std::vector<std::uint8_t>& card(int slot) const override;
    std::uint64_t cardRevision(int slot) const override { return has(slot) ? revisions_[index(slot)] : 0; }
    std::vector<std::uint8_t> cardSwitchedOff(int slot) const override;
    // The PC-1360's: a card alone (SLOT 04) at the top, 10000 less its size;
    // stacked cards from the lower one's start.
    std::uint32_t cardsStart() const override;

    // The card's byte the CPU reaches at `a`, an address of the cards'
    // region; nullptr where no card is.
    const std::uint8_t* at(std::uint16_t a) const {
        const std::optional<Cell> c = cell(a, c1_);
        return c ? &cards_[c->slot][c->offset] : nullptr;
    }
    void write(std::uint16_t a, std::uint8_t v);
    // The board's own RAM changed at `a`: what a card taken out now would
    // hold changes with the PC-1350's system cells.
    static bool watches(Layout layout, std::uint16_t page) { return layout == Layout::BelowRam && page == kSystemCells >> 8; }
    void ramWritten(std::uint16_t a) {
        if (layout_ == Layout::BelowRam && a >= kSystemCells && a < kSystemCells + kSavedCells) ++revisions_[0];
    }

    // The PC-1360's SLOT register, and whether port F selects RAM bank C1.
    void setSlotRegister(std::uint8_t v) { slot_ = v; }
    void selectC1(bool c1) { c1_ = c1; }
    bool c1() const { return c1_; }

private:
    struct Cell {
        std::size_t slot, offset;
    };
    // How SLOT stacks the cards: the top one's slot and where its window
    // starts, the other one just below it; none with one card at a time.
    struct Stack {
        std::size_t top;
        std::uint32_t topStart;
    };
    static constexpr std::uint16_t kSystemCells = 0x6F00;   // the PC-1350's
    static constexpr std::size_t kSavedCells = 0x2A;

    bool has(int slot) const { return slot >= 0 && index(slot) < slotCount(); }
    static std::size_t index(int slot) { return static_cast<std::size_t>(slot); }
    // The cell at `a` with RAM bank C1 (true) or C0 selected.
    std::optional<Cell> cell(std::uint16_t a, bool c1) const;
    std::optional<Stack> stack() const;
    std::vector<std::uint8_t> pairSwitchedOff(std::size_t want) const;

    Board& board_;
    Layout layout_;
    std::array<std::vector<std::uint8_t>, 2> cards_;
    std::array<std::uint64_t, 2> revisions_{0, 0};
    std::uint8_t slot_ = kSlotBanked;
    bool c1_ = false;
};

} // namespace c1403
