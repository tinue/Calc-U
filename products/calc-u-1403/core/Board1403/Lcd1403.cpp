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

// BUSY (303D bit 0) also lights while DIS is low: the ROM sets its bit just
// before it turns DIS on for a moment, so it does not drop out then.
constexpr std::size_t kBusyOffset = 0x3D;
constexpr std::uint8_t kBusyBit = 0x01;

std::uint8_t Lcd1403::litMask(std::size_t offset) const {
    if (off_) return 0;
    if (dis_) return ram_[offset];
    return offset == kBusyOffset ? kBusyBit : 0;
}

void Lcd1403::settle(std::size_t offset, std::uint64_t now) {
    const std::uint64_t span = now - settled_[offset];
    settled_[offset] = now;
    if (span == 0) return;
    const std::uint8_t mask = litMask(offset);
    for (int b = 0; b < 8; ++b)
        if ((mask >> b) & 1) litCycles_[offset * 8 + static_cast<std::size_t>(b)] += span;
}

void Lcd1403::settleAll(std::uint64_t now) {
    for (std::size_t i = 0; i < kRamSize; ++i) settle(i, now);
}

void Lcd1403::write(std::uint8_t offset, std::uint8_t v, std::uint64_t now) {
    if (offset >= kRamSize) return;
    settle(offset, now);
    ram_[offset] = v;
}

void Lcd1403::setControl(std::uint8_t port, std::uint64_t now) {
    settleAll(now);
    dis_ = (port & 0x01) != 0;
    off_ = (port & 0x08) != 0;
}

calcu::machine::DisplayOutput Lcd1403::output(std::uint64_t now) {
    settleAll(now);
    const std::uint64_t window = now - windowStart_;
    auto litNow = [&](std::size_t offset, int bit) { return ((litMask(offset) >> bit) & 1) != 0; };
    // The duty of RAM bit `bit` of `offset`; in a window of no length, whether it is lit now.
    auto duty = [&](std::size_t offset, int bit) {
        if (window == 0) return litNow(offset, bit) ? 1.0f : 0.0f;
        return static_cast<float>(static_cast<double>(litCycles_[offset * 8 + static_cast<std::size_t>(bit)]) /
                                  static_cast<double>(window));
    };
    calcu::machine::DisplayOutput out;
    out.on = !off_;
    calcu::machine::DotMatrixFrame f;
    f.width = kPositions * kColumns;
    f.height = kRows;
    const auto n = static_cast<std::size_t>(f.width * f.height);
    f.dots.assign(n, 0);
    f.brightness.assign(n, 0.0f);
    for (int p = 1; p <= kPositions; ++p)
        for (int c = 0; c < kColumns; ++c) {
            const std::uint8_t offset = columnOffset(p, c);
            const int x = (p - 1) * kColumns + c;
            for (int r = 0; r < kRows; ++r) {
                const auto at = static_cast<std::size_t>(r * f.width + x);
                f.brightness[at] = duty(offset, r);
                f.dots[at] = litNow(offset, r) ? 1 : 0;
            }
        }
    out.frame = std::move(f);
    for (const Symbol& s : kSymbols) {
        out.indicators.push_back({s.name, litNow(s.offset, s.bit), duty(s.offset, s.bit)});
    }
    litCycles_.fill(0);
    windowStart_ = now;
    return out;
}

calcu::machine::DisplayDescriptor Lcd1403::descriptor() {
    calcu::machine::DisplayDescriptor d;
    d.geometry = calcu::machine::DotMatrixGeometry{kPositions * kColumns, kRows,
                                                   calcu::machine::CellGrouping{kColumns, kRows, kPositions, 1}};
    for (const Symbol& s : kSymbols) d.indicators.push_back({s.name, true});
    // The glass's constants, the one place they are set. Provisional until
    // measured: the time constants read from films of the real PC-1403H
    // (darkening 10-90 % in 230-350 ms, clearing in 130-210 ms); the
    // exponent chosen so that a number driven only ~0.35 ms every ~89 ms (a
    // WAIT 0 PRINT loop, a level of about 0.25 %) shows at about 3 % while
    // BUSY is full, as the user sees it on the hardware (PC-1403-Ref
    // PC-140x/PC-140x-Display.md, Turning the display on and off); full drive
    // stays full, and a cleared dot is below 1 % after about 0.55 s.
    constexpr double kTauOn = 0.120, kTauOff = 0.070, kDarknessExponent = 0.59;
    d.glass = calcu::machine::GlassResponse{kTauOn, kTauOff, kDarknessExponent};
    return d;
}

} // namespace c1403
