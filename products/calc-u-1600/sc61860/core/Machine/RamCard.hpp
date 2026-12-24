#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "machine/ProductData.hpp"

// A RAM card of the PC-1360, the PC-1460 and the PC-1350: battery-backed static RAM and nothing else, no
// controller and no ID (PC-1403-Ref Shared/Peripherals.md, RAM cards). Its
// one property is its size, 2, 4, 8, 16 or 32 KB; its bytes are whatever
// the ROM wrote. The module slots hold the cards, each card the
// medium of its slot: one peripheral per size, made from the bundled
// template of that size (app/MediaKinds1403, addRamCards), its content the
// card's bytes.

namespace c1403 {

inline constexpr const char* kModuleSlots = "module-slots";  // the connector
inline constexpr const char* kRamCardPinOut = "ram-card";
// The PC-1350's slot: its address decoding takes the CE-201M and the CE-202M.
inline constexpr const char* kRamCard1350PinOut = "ram-card-pc1350";
inline constexpr const char* kSlot1 = "slot-1";
inline constexpr const char* kSlot2 = "slot-2";
inline constexpr const char* kSlots[] = {kSlot1, kSlot2};
inline constexpr const char* kRamCardKind = "ram-card";
inline constexpr const char* kRamCardSuffix = ".ramcard.yaml";

class RamCardContent final : public calcu::machine::ProductData {
public:
    explicit RamCardContent(std::vector<std::uint8_t> b) : bytes(std::move(b)) {}
    std::vector<std::uint8_t> bytes;
};

// The sizes a card comes in, in bytes, smallest first.
inline constexpr std::size_t kRamCardSizes[] = {0x800, 0x1000, 0x2000, 0x4000, 0x8000};

inline bool isRamCardSize(std::size_t bytes) {
    for (std::size_t s : kRamCardSizes)
        if (s == bytes) return true;
    return false;
}

// Whether a card of `bytes` goes into a slot with `pinOut`.
inline bool ramCardFits(std::size_t bytes, std::string_view pinOut) {
    if (pinOut == kRamCardPinOut) return isRamCardSize(bytes);
    return pinOut == kRamCard1350PinOut && (bytes == 0x2000 || bytes == 0x4000);
}

// The peripheral of a card of `bytes` ("RAM-8K").
inline std::string ramCardPeripheral(std::size_t bytes) { return "RAM-" + std::to_string(bytes / 1024) + "K"; }

// The card by cuasm's name ("card8k", a source's `.mem1` and `.mem2`).
inline std::string ramCardSourceName(std::size_t bytes) { return "card" + std::to_string(bytes / 1024) + "k"; }

// The size of the peripheral `id`, none for another peripheral.
inline std::optional<std::size_t> ramCardSizeOf(const std::string& id) {
    for (std::size_t s : kRamCardSizes)
        if (id == ramCardPeripheral(s)) return s;
    return std::nullopt;
}

} // namespace c1403
