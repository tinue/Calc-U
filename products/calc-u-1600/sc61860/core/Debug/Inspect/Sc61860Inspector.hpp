#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Board/Sc61860Board.hpp"
#include "Debug/Inspect/Port11Plugs.hpp"
#include "Program/ProgramMemory.hpp"
#include "debugger/Inspector.hpp"
#include "formats/TextTable.hpp"

// The INSPECTOR's views of a PC-140x (the library's panel,
// debugger/Inspector.hpp): the system RAM's pointers, what memory there is
// and where the SC61860 sees it, the BASIC area, and hex dumps. The menu,
// the BASIC area, the dumps and the computed sizes are the same on every
// model, read from its system RAM (SystemRam); each board's subclass gives
// its Pointers rows, its Inventory and its SC61860 View. Every value is read
// through the board's peek and the CPU's internal RAM, so a view has no side
// effects. Facts from PC-1403-Ref PC-140x/PC-140x-System-RAM.md and the
// models' memory maps; what the Ref leaves unverified is left out.

namespace c1403 {

class Sc61860Inspector : public calcu::debugger::InspectorViews {
public:
    std::vector<calcu::debugger::InspectorEntry> menu() const override;
    std::optional<std::vector<std::string>> view(const std::string& name) const override;

protected:
    static constexpr std::uint32_t kDisplayDriverStep = 0x200;

    // Where the model keeps what the views show beyond its SystemRam.
    struct Layout {
        std::uint32_t fixed;        // the fixed variables Z … A, up to `system`
        std::uint32_t system;       // the system RAM, up to `ramEnd`
        std::uint32_t ramEnd;       // the RAM's last byte
        std::uint32_t displayRam;   // the display RAM's first byte (C0 bytes)
        const char* systemTitle;    // the system RAM dump's title
        const char* systemHolds;    // what the BASIC area calls it
        int displayDrivers = 1;     // each C0 bytes, displayStep apart
        const char* smallTitle = "Small System RAM";   // the dump's of what lies before BASIC
        const char* smallHolds = "small system RAM";
        std::uint32_t work = 0;     // work cells of the ROM after the fixed variables; 0: none
        const char* workHolds = "";
        std::uint32_t displayStep = kDisplayDriverStep;   // between the display drivers
    };

    // `ramStart`: the RAM's first byte; below sys.basicOffset from there,
    // the small system RAM (if any).
    Sc61860Inspector(const Sc61860Board& board, std::uint16_t ramStart, const SystemRam& sys, Layout layout,
                     std::function<Port11Plugs()> plugs);

    std::uint8_t peek(std::uint32_t a) const { return board_.peek(static_cast<std::uint16_t>(a)); }
    std::uint16_t word(std::uint32_t a) const { return static_cast<std::uint16_t>(peek(a) | peek(a + 1) << 8); }
    // Whether there is any RAM: not on a machine whose RAM is its card, with
    // an empty slot. Without, the views of what the RAM holds are off.
    virtual bool ramThere() const { return true; }
    // The RAM's first byte now, which a card can move, and the byte past the
    // variables, which MEM "C" can.
    virtual std::uint32_t ramStart() const { return base_; }
    virtual std::uint32_t variablesEnd() const { return layout_.fixed; }
    std::uint32_t basicStart() const { return ramStart() + sys_.basicOffset; }
    // The start, end and variables pointers in the order the ROM keeps them;
    // false after a cold boot before the ROM has set them, or while it moves
    // them.
    bool pointersValid() const;

    // Rows of the Pointers view: a byte (with its decoded meaning) and a
    // pointer at `a`; the Computed rows that close it.
    using Decode = std::function<std::string(std::uint8_t)>;
    void byte(calcu::formats::TextTable& t, const char* name, std::uint32_t a, const char* note,
              const Decode& decode = nullptr) const;
    void pointer(calcu::formats::TextTable& t, const char* name, std::uint32_t a, const char* note) const;
    void computed(calcu::formats::TextTable& t) const;

    // The decoders the models share: n open FOR loops are 06 + 12h·n (5 at
    // most); n GOSUB levels are `empty` + 2·n (10 at most), -1 for none.
    static std::string forLevel(std::uint8_t v);
    static int gosubDepth(std::uint8_t v, std::uint8_t empty);
    static std::string gosubLevel(std::uint8_t v, std::uint8_t empty);
    static std::string password(std::uint8_t v);
    static std::string decodeAngle(std::uint8_t v);

    // The Inventory's last rows, on a model that takes only the printer.
    void addPort11Printer(calcu::formats::TextTable& t) const;
    // The GOSUB stack at the end of the SC61860 View: return addresses from
    // `stack` up; the cell `levelAt`, `empty` for none, points after the newest.
    void addGosubStack(std::vector<std::string>& out, std::uint32_t levelAt, std::uint32_t stack, std::uint8_t empty) const;
    // merged() of a model that keeps the start of the last merged block.
    bool mergedByPointers() const { return word(sys_.mergeStart) != word(sys_.basicStart); }

    static constexpr int kGosubLevels = 10;

    const Sc61860Board& board_;
    const std::uint16_t base_;   // the RAM's first byte as built
    const SystemRam& sys_;
    const Layout layout_;
    const std::function<Port11Plugs()> plugs_;

private:
    virtual std::vector<std::string> pointers() const = 0;
    virtual std::vector<std::string> inventory() const = 0;
    virtual std::vector<std::string> sc61860() const = 0;
    // Whether the program holds merged blocks, from mergeStart up.
    virtual bool merged() const { return false; }
    std::vector<std::string> basicArea() const;
    std::vector<std::string> dump(const std::string& title, std::uint32_t lo, std::uint32_t hi) const;
};

} // namespace c1403
