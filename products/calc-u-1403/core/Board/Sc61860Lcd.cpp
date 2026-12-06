#include "Board/Sc61860Lcd.hpp"

namespace c1403 {

namespace {

using Symbol = Sc61860Lcd::Symbol;

// The PC-1403's symbols (PC-140x-Display.md, status symbols). The ( ) pair
// is one bit and shows as both names.
constexpr Symbol kPc1403Symbols[] = {
    {0x3C, 0, "KANA"}, {0x3C, 1, "SMALL"}, {0x3C, 2, "SML"},   {0x3C, 3, "STAT"}, {0x3C, 4, "MATRIX"},
    {0x3C, 5, "BAR5"}, {0x3C, 6, "BAR1"},  {0x3D, 0, "BUSY"},  {0x3D, 1, "DEF"},  {0x3D, 2, "SHIFT"},
    {0x3D, 3, "HYP"},  {0x3D, 4, "PRO"},   {0x3D, 5, "RUN"},   {0x3D, 6, "CAL"},  {0x7C, 0, "E"},
    {0x7C, 1, "M"},    {0x7C, 2, "("},     {0x7C, 2, ")"},     {0x7C, 3, "RAD"},  {0x7C, 4, "G"},
    {0x7C, 5, "DE"},   {0x7C, 6, "PRINT"},
};

// The PC-1401's and PC-1402's symbols: the PC-1403's but those their glass
// lacks (KANA, SMALL, SML, MATRIX, BAR1, BAR5; photos of a PC-1401 and a
// PC-1402 at high contrast, PC-140x-Display.md, status symbols).
constexpr Symbol kPc1401Symbols[] = {
    {0x3C, 3, "STAT"}, {0x3D, 0, "BUSY"}, {0x3D, 1, "DEF"}, {0x3D, 2, "SHIFT"}, {0x3D, 3, "HYP"},
    {0x3D, 4, "PRO"},  {0x3D, 5, "RUN"},  {0x3D, 6, "CAL"}, {0x7C, 0, "E"},     {0x7C, 1, "M"},
    {0x7C, 2, "("},    {0x7C, 2, ")"},    {0x7C, 3, "RAD"}, {0x7C, 4, "G"},     {0x7C, 5, "DE"},
    {0x7C, 6, "PRINT"},
};

// The PC-1421's, as its ROM lights them (PC-140x-Display.md, observed in
// the emulator): BUSY, DEF, SHIFT, E and M at the PC-1401's bits, RUN and
// PRO at bits of their own (the PC-1401's STAT and PRINT). Its glass has
// more (BGN, ΣPRN, ΣINT, PRN, INT, BAL, FIN, STAT, PRINT), whose bits wait
// for a photo of it.
constexpr Symbol kPc1421Symbols[] = {
    {0x3C, 3, "RUN"}, {0x3D, 0, "BUSY"}, {0x3D, 1, "DEF"}, {0x3D, 2, "SHIFT"}, {0x7C, 0, "E"},
    {0x7C, 1, "M"},   {0x7C, 6, "PRO"},
};

// Characters 1-12 use commons H1-H7, 13-24 H8-H14 with their segment lines
// in reverse, which gives six blocks in RAM.
std::uint8_t pc1403Offset(int p, int c) {
    if (p <= 6) return static_cast<std::uint8_t>(0x00 + 5 * (p - 1) + c);
    if (p <= 9) return static_cast<std::uint8_t>(0x2D + 5 * (p - 7) + c);
    if (p <= 12) return static_cast<std::uint8_t>(0x1E + 5 * (p - 10) + c);
    if (p <= 15) return static_cast<std::uint8_t>(0x6C - 5 * (p - 13) - c);
    if (p <= 18) return static_cast<std::uint8_t>(0x7B - 5 * (p - 16) - c);
    return static_cast<std::uint8_t>(0x5D - 5 * (p - 19) - c);
}

// The 16 characters use segment lines S1-S40: 1-8 on H1-H7, 9-16 on H8-H14
// in reverse (PC-140x-Display.md, dot addressing: PC-1401 / PC-1402).
std::uint8_t pc1401Offset(int p, int c) {
    if (p <= 8) return static_cast<std::uint8_t>(5 * (p - 1) + c);
    return static_cast<std::uint8_t>(0x67 - 5 * (p - 9) - c);
}

} // namespace

const Sc61860Lcd::Panel& Sc61860Lcd::pc1403() {
    static const Panel p{24, pc1403Offset, kPc1403Symbols};
    return p;
}

const Sc61860Lcd::Panel& Sc61860Lcd::pc1401() {
    static const Panel p{16, pc1401Offset, kPc1401Symbols};
    return p;
}

const Sc61860Lcd::Panel& Sc61860Lcd::pc1421() {
    static const Panel p{16, pc1401Offset, kPc1421Symbols};
    return p;
}

// BUSY (303D bit 0) also lights while DIS is low: the ROM sets its bit just
// before it turns DIS on for a moment, so it does not drop out then.
constexpr std::size_t kBusyOffset = 0x3D;
constexpr std::uint8_t kBusyBit = 0x01;

std::uint8_t Sc61860Lcd::litMask(std::size_t offset) const {
    if (off_) return 0;
    if (dis_) return ram_[offset];
    return offset == kBusyOffset ? kBusyBit : 0;
}

void Sc61860Lcd::settle(std::size_t offset, std::uint64_t now) {
    const std::uint64_t span = now - settled_[offset];
    settled_[offset] = now;
    if (span == 0) return;
    const std::uint8_t mask = litMask(offset);
    for (int b = 0; b < 8; ++b)
        if ((mask >> b) & 1) litCycles_[offset * 8 + static_cast<std::size_t>(b)] += span;
}

void Sc61860Lcd::settleAll(std::uint64_t now) {
    for (std::size_t i = 0; i < kRamSize; ++i) settle(i, now);
}

void Sc61860Lcd::write(std::uint8_t offset, std::uint8_t v, std::uint64_t now) {
    if (offset >= kRamSize) return;
    settle(offset, now);
    ram_[offset] = v;
}

void Sc61860Lcd::setControl(std::uint8_t port, std::uint64_t now) {
    settleAll(now);
    dis_ = (port & 0x01) != 0;
    off_ = (port & 0x08) != 0;
}

calcu::machine::DisplayOutput Sc61860Lcd::output(std::uint64_t now) {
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
    f.width = panel_->positions * kColumns;
    f.height = kRows;
    const auto n = static_cast<std::size_t>(f.width * f.height);
    f.dots.assign(n, 0);
    f.brightness.assign(n, 0.0f);
    for (int p = 1; p <= panel_->positions; ++p)
        for (int c = 0; c < kColumns; ++c) {
            const std::uint8_t offset = panel_->columnOffset(p, c);
            const int x = (p - 1) * kColumns + c;
            for (int r = 0; r < kRows; ++r) {
                const auto at = static_cast<std::size_t>(r * f.width + x);
                f.brightness[at] = duty(offset, r);
                f.dots[at] = litNow(offset, r) ? 1 : 0;
            }
        }
    out.frame = std::move(f);
    for (const Symbol& s : panel_->symbols) {
        out.indicators.push_back({s.name, litNow(s.offset, s.bit), duty(s.offset, s.bit)});
    }
    litCycles_.fill(0);
    windowStart_ = now;
    return out;
}

calcu::machine::DisplayDescriptor Sc61860Lcd::descriptor(const Panel& panel) {
    calcu::machine::DisplayDescriptor d;
    d.geometry = calcu::machine::DotMatrixGeometry{panel.positions * kColumns, kRows,
                                                   calcu::machine::CellGrouping{kColumns, kRows, panel.positions, 1}};
    for (const Symbol& s : panel.symbols) d.indicators.push_back({s.name, true});
    // The glass's constants, the one place they are set. The time constants
    // fit films of the real PC-1403H (darkening 10-90 % in 230-350 ms,
    // clearing in 130-210 ms; PC-1403-Ref PC-140x/PC-140x-Display.md, Turning
    // the display on and off). The exponent lifts a number driven only
    // ~0.35 ms every ~89 ms (a WAIT 0 PRINT loop, a level of about 0.25 %) to
    // about 3 %: barely visible on the old glass, a faint count here while
    // BUSY is full. Full drive stays full; a cleared dot is below 1 % after
    // about 0.55 s.
    constexpr double kTauOn = 0.120, kTauOff = 0.070, kDarknessExponent = 0.59;
    d.glass = calcu::machine::GlassResponse{kTauOn, kTauOff, kDarknessExponent};
    return d;
}

} // namespace c1403
