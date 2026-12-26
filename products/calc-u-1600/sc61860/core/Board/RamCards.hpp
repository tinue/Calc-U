#pragma once
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// The RAM card slots of a board and how their cards answer the CPU: the
// PC-1360's and the PC-1475's two, the PC-1460's and the PC-1350's one. The board's address
// decoding (Board) says where the cards' region lies. A card comes and goes at
// any time and keeps its bytes (it has a battery of its own): a cold start does
// not clear it, the ROM does.

namespace c1403 {

class Board;

class RamCards {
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
        // The PC-1475's: the PC-1360's two, and the card page register drives
        // their address lines A15 and A16, so that a card of 64 KB (CE-2H64M)
        // fits. The ROM reaches its second half only as the RAM file card F:
        // in slot 2 [ROM:pc1475/b4-1475.rom@7E0B]; as memory it is the first
        // 32 KB. A smaller card ignores the lines it lacks, which its size
        // probe looks for [ROM:pc1475/b4-1475.rom@7D47].
        PagedPair,
    };
    static constexpr std::uint8_t kSlotBanked = 0x04;   // SLOT: one card at a time

    // The slots empty.
    RamCards(Board& board, Layout layout) : board_(board), layout_(layout) {}

    static constexpr int slotCount(Layout l) { return l == Layout::None ? 0 : pair(l) ? 2 : 1; }
    static constexpr bool pair(Layout l) { return l == Layout::Pair || l == Layout::PagedPair; }
    int slotCount() const { return slotCount(layout_); }

    // Whether a slot of the layout takes a card of `bytes`: a power of two from
    // 2 KB to 32 KB, on the PC-1475 to 64 KB; the PC-1350's address decoding
    // takes the CE-201M and the CE-202M only.
    static constexpr bool fits(Layout l, std::size_t bytes) {
        const std::size_t smallest = l == Layout::BelowRam ? 0x2000 : 0x800;
        const std::size_t largest = l == Layout::BelowRam ? 0x4000 : l == Layout::PagedPair ? 0x10000 : 0x8000;
        return l != Layout::None && std::has_single_bit(bytes) && bytes >= smallest && bytes <= largest;
    }

    // The card in slot 0 (slot 1) or 1 (slot 2): its bytes; false (the slot
    // unchanged) for a size that does not fit or a slot the board lacks.
    // takeCard empties the slot and gives its bytes back; card() is empty for
    // an empty slot. The revision moves with each change of the card's bytes
    // and each change of card.
    bool setCard(int slot, std::vector<std::uint8_t> bytes);
    std::vector<std::uint8_t> takeCard(int slot);
    const std::vector<std::uint8_t>& card(int slot) const;
    std::uint64_t cardRevision(int slot) const { return has(slot) ? revisions_[index(slot)] : 0; }
    // The card in `slot` as switching off would leave it, for a card that
    // leaves the machine (saved, taken out): while the CPU runs, a copy with
    // the OFF routine's mark, else the card as it is, which then holds the
    // ROM's own mark. The card in the slot is not changed.
    std::vector<std::uint8_t> cardSwitchedOff(int slot) const;
    // The lowest address the cards fill as the CPU reaches them now, their
    // repeats left out; with no card the end of the cards' range (10000, the
    // PC-1350's 6000, where its own RAM starts). The PC-1360's and the
    // PC-1475's: a card alone (SLOT 04) at the top, 10000 less its size, of 64
    // KB the 32 KB the CPU sees; stacked cards from the lower one's start.
    std::uint32_t cardsStart() const;

    // The card's byte the CPU reaches at `a`, an address of the cards'
    // region, with RAM bank C1 or C0 selected; nullptr where no card is.
    const std::uint8_t* at(std::uint16_t a, bool c1) const {
        const std::optional<Cell> c = cell(a, c1);
        return c ? &cards_[c->slot][c->offset] : nullptr;
    }
    void write(std::uint16_t a, std::uint8_t v);
    // The board's own RAM changed at `a`: what a card taken out now would
    // hold changes with the PC-1350's system cells.
    static bool watches(Layout layout, std::uint16_t page) { return layout == Layout::BelowRam && page == kSystemCells >> 8; }
    void ramWritten(std::uint16_t a) {
        if (layout_ == Layout::BelowRam && a >= kSystemCells && a < kSystemCells + kSavedCells) ++revisions_[0];
    }

    // Whether port F selects RAM bank C1 of a pair.
    void selectC1(bool c1) { c1_ = c1; }
    bool c1() const { return c1_; }

private:
    struct Cell {
        std::size_t slot, offset;
    };
    // How the SLOT register stacks the cards: the top one's slot and where its window
    // starts, the other one just below it; none with one card at a time.
    struct Stack {
        std::size_t top;
        std::uint32_t topStart;
    };
    static constexpr std::uint16_t kSystemCells = 0x6F00;   // the PC-1350's
    static constexpr std::size_t kSavedCells = 0x2A;

    bool has(int slot) const { return slot >= 0 && slot < slotCount(); }
    static std::size_t index(int slot) { return static_cast<std::size_t>(slot); }
    // The cell at `a` with RAM bank C1 (true) or C0 selected and the card page `page`.
    std::optional<Cell> cell(std::uint16_t a, bool c1, std::uint8_t page) const;
    std::optional<Cell> cell(std::uint16_t a, bool c1) const { return cell(a, c1, page()); }
    std::uint8_t page() const;
    // Whether slot 2 holds the PC-1475's RAM file card F:.
    bool fileCardInSlot2() const;
    // The bytes of a card the CPU sees at once.
    std::uint32_t inWindow(std::size_t slot) const;
    std::optional<Stack> stack() const;
    std::vector<std::uint8_t> pairSwitchedOff(std::size_t want) const;

    Board& board_;
    Layout layout_;
    std::array<std::vector<std::uint8_t>, 2> cards_;
    std::array<std::uint64_t, 2> revisions_{0, 0};
    bool c1_ = false;
};

} // namespace c1403
