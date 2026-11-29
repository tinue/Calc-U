#include "Board1403/Lcd1403.hpp"

namespace c1403 {

namespace {

// The status symbols: byte offset, bit, name (the names of the faceplate's segment boxes,
// app/Faceplate1403Layout).
// The ( ) segment pair is one bit and shows as both names.
struct Symbol {
    std::uint8_t offset, bit;
    const char* name;
};
constexpr Symbol kSymbols[] = {
    {0x3C, 0, "KANA"}, {0x3C, 1, "SMALL"}, {0x3C, 2, "SML"},   {0x3C, 3, "STAT"}, {0x3C, 4, "MATRIX"},
    {0x3C, 5, "BAR5"}, {0x3C, 6, "BAR1"},  {0x3D, 0, "BUSY"},  {0x3D, 1, "DEF"},  {0x3D, 2, "SHIFT"},
    {0x3D, 3, "HYP"},  {0x3D, 4, "PRO"},   {0x3D, 5, "RUN"},   {0x3D, 6, "CAL"},  {0x7C, 0, "E"},
    {0x7C, 1, "M"},    {0x7C, 2, "("},     {0x7C, 2, ")"},     {0x7C, 3, "RAD"},  {0x7C, 4, "G"},
    {0x7C, 5, "DE"},   {0x7C, 6, "PRINT"},
};

} // namespace

// Characters 1-12 use commons H1-H7, 13-24 H8-H14 with their segment lines
// in reverse, which gives six blocks in RAM.
std::uint8_t Lcd1403::columnOffset(int p, int c) {
    if (p <= 6) return static_cast<std::uint8_t>(0x00 + 5 * (p - 1) + c);
    if (p <= 9) return static_cast<std::uint8_t>(0x2D + 5 * (p - 7) + c);
    if (p <= 12) return static_cast<std::uint8_t>(0x1E + 5 * (p - 10) + c);
    if (p <= 15) return static_cast<std::uint8_t>(0x6C - 5 * (p - 13) - c);
    if (p <= 18) return static_cast<std::uint8_t>(0x7B - 5 * (p - 16) - c);
    return static_cast<std::uint8_t>(0x5D - 5 * (p - 19) - c);
}

calcu::machine::DisplayOutput Lcd1403::output() const {
    calcu::machine::DisplayOutput out;
    out.on = on_;
    calcu::machine::DotMatrixFrame f;
    f.width = kPositions * kColumns;
    f.height = kRows;
    f.dots.assign(static_cast<std::size_t>(f.width * f.height), 0);
    if (on_) {
        for (int p = 1; p <= kPositions; ++p)
            for (int c = 0; c < kColumns; ++c) {
                const std::uint8_t byte = ram_[columnOffset(p, c)];
                const int x = (p - 1) * kColumns + c;
                for (int r = 0; r < kRows; ++r)
                    f.dots[static_cast<std::size_t>(r * f.width + x)] = (byte >> r) & 1;
            }
    }
    out.frame = std::move(f);
    for (const Symbol& s : kSymbols)
        out.indicators.push_back({s.name, on_ && ((ram_[s.offset] >> s.bit) & 1) != 0, std::nullopt});
    return out;
}

calcu::machine::DisplayDescriptor Lcd1403::descriptor() {
    calcu::machine::DisplayDescriptor d;
    d.geometry = calcu::machine::DotMatrixGeometry{kPositions * kColumns, kRows,
                                                   calcu::machine::CellGrouping{kColumns, kRows, kPositions, 1}};
    for (const Symbol& s : kSymbols) d.indicators.push_back({s.name, false});
    return d;
}

} // namespace c1403
