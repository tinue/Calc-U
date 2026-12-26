#include "Board/Sc61860Lcd.hpp"

#include <algorithm>
#include <bit>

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
// PRO at bits of their own (the PC-1401's STAT and PRINT). The financial
// marks are named by what the ROM shows when it sets them
// [ROM:pc1421/bas-1421.rom@8A25], [ROM:pc1421/bas-1421.rom@CA67]; SUM is
// the sum sign before PRN or INT. The angle unit in 603C is not on the glass.
constexpr Symbol kPc1421Symbols[] = {
    {0x3C, 3, "RUN"},  {0x3D, 0, "BUSY"},  {0x3D, 1, "DEF"}, {0x3D, 2, "SHIFT"}, {0x3D, 3, "BGN"},
    {0x3D, 4, "STAT"}, {0x3D, 5, "FIN"},   {0x3D, 6, "PRINT"}, {0x7C, 0, "E"},   {0x7C, 1, "M"},
    {0x7C, 2, "BAL"},  {0x7C, 3, "INT"},   {0x7C, 4, "PRN"}, {0x7C, 5, "SUM"},   {0x7C, 6, "PRO"},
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

// The PC-1360's symbols in driver 4 (3000): 303C b0 SHIFT, b1 DEF, b4 RUN,
// b5 PRO, b7 SML; 307C b0 DEG, b1 RAD, b2 GRAD (PC-1360-Memory-Map.md,
// Display RAM). 303C b6, the Japanese models' kana, is left out.
constexpr std::uint16_t kPc1360Status = 4 * Sc61860Lcd::kRamSize;
constexpr Symbol kPc1360Symbols[] = {
    {kPc1360Status + 0x3C, 0, "SHIFT"}, {kPc1360Status + 0x3C, 1, "DEF"}, {kPc1360Status + 0x3C, 4, "RUN"},
    {kPc1360Status + 0x3C, 5, "PRO"},   {kPc1360Status + 0x3C, 7, "SML"}, {kPc1360Status + 0x7C, 0, "DEG"},
    {kPc1360Status + 0x7C, 1, "RAD"},   {kPc1360Status + 0x7C, 2, "GRAD"},
};

// The PC-1350's in the same driver (7800): 783C b0 SHIFT, b1 DEF, b2 results
// to the printer, b3 RESERVE, b4 RUN, b5 PRO, b6 the Japanese models' kana,
// b7 SML (PC-1350-Memory-Map.md, Display RAM). The angle unit in 787C is not
// on the glass.
constexpr Symbol kPc1350Symbols[] = {
    {kPc1360Status + 0x3C, 0, "SHIFT"}, {kPc1360Status + 0x3C, 1, "DEF"},  {kPc1360Status + 0x3C, 2, "PRINT"},
    {kPc1360Status + 0x3C, 3, "RSV"},   {kPc1360Status + 0x3C, 4, "RUN"},  {kPc1360Status + 0x3C, 5, "PRO"},
    {kPc1360Status + 0x3C, 6, "KANA"},  {kPc1360Status + 0x3C, 7, "SML"},
};

// Driver k holds the columns 30k .. 30k+29, a byte per column and text row
// of 8 dots, bit 0 at the top: rows 1 and 3 at 00 and 1E, rows 2 and 4 at 40
// and 5E (PC-1360-Memory-Map.md, Display RAM).
Sc61860Lcd::Dot pc1360Dot(int x, int y) {
    constexpr std::uint16_t kRowBase[4] = {0x00, 0x40, 0x1E, 0x5E};
    const int driver = x / 30, column = x % 30;
    return Sc61860Lcd::Dot{static_cast<std::uint16_t>(driver * Sc61860Lcd::kRamSize + kRowBase[y / 8] + column),
                           static_cast<std::uint8_t>(y % 8)};
}

// The PC-1261's symbols, all in driver 0 (2000): 203C the mode, 203D and
// 207C (PC-1260-Memory-Map.md, Display RAM). 203C b7 only marks the
// katakana model for the ROM; the bar is the mark beside ERROR.
constexpr Symbol kPc1261Symbols[] = {
    {0x3C, 0, "RSV"},   {0x3C, 1, "PRO"}, {0x3C, 3, "RUN"},   {0x3D, 0, "BUSY"}, {0x3D, 1, "PRINT"},
    {0x3D, 3, "KANA"},  {0x3D, 4, "SML"}, {0x3D, 5, "SHIFT"}, {0x3D, 6, "DEF"},  {0x7C, 0, "DEG"},
    {0x7C, 1, "RAD"},   {0x7C, 2, "GRAD"}, {0x7C, 5, "ERROR"}, {0x7C, 6, "BAR"},
};

// The PC-1261 and the PC-1475: driver 0 has characters 1-12 of both lines, driver 1 13-24: line 1 at
// 00-3B, line 2 at 40-7B, a byte per column from the left, bit 0 at the top.
Sc61860Lcd::Dot pc1261Dot(int x, int y) {
    constexpr int kHalf = 12 * Sc61860Lcd::kColumns;
    return Sc61860Lcd::Dot{static_cast<std::uint16_t>((x / kHalf) * static_cast<int>(Sc61860Lcd::kRamSize) +
                                                      (y / Sc61860Lcd::kRows) * 0x40 + x % kHalf),
                           static_cast<std::uint8_t>(y % Sc61860Lcd::kRows)};
}

// The PC-1475's symbols, all in driver 0 (2800; PC-1475-Memory-Map.md, Status
// marks). DEGREE lights DE and G, GRAD G and RAD.
constexpr Symbol kPc1475Symbols[] = {
    {0x3C, 0, "BATT"}, {0x3C, 1, "("},     {0x3C, 1, ")"},     {0x3C, 2, "HYP"}, {0x3C, 3, "RSV"},   {0x3C, 4, "PRO"},
    {0x3C, 5, "RUN"},  {0x3C, 6, "CAL"},   {0x3D, 0, "BUSY"},  {0x3D, 1, "DEF"}, {0x3D, 2, "SHIFT"}, {0x3D, 3, "DBL"},
    {0x7C, 0, "E"},    {0x7C, 1, "M"},     {0x7C, 2, "RAD"},   {0x7C, 3, "G"},   {0x7C, 4, "MATRIX"}, {0x7C, 5, "STAT"},
    {0x7C, 6, "PRINT"}, {0x7D, 0, "KANA"}, {0x7D, 1, "SMALL"}, {0x7D, 2, "SML"}, {0x7D, 3, "DE"},
};

} // namespace

const Sc61860Lcd::Panel& Sc61860Lcd::pc1475() {
    static const Panel p{24, nullptr, kPc1475Symbols, 0, 0, pc1261Dot, 2, true, 2};   // BUSY as a PC-140x's (unverified)
    return p;
}

const Sc61860Lcd::Panel& Sc61860Lcd::pc1261() {
    static const Panel p{24, nullptr, kPc1261Symbols, 0, 0, pc1261Dot, 2, true, 2};   // BUSY as a PC-140x's (unverified)
    return p;
}

const Sc61860Lcd::Panel& Sc61860Lcd::pc1350() {
    static const Panel p{0, nullptr, kPc1350Symbols, 150, 32, pc1360Dot, 5, false};
    return p;
}

const Sc61860Lcd::Panel& Sc61860Lcd::pc1360() {
    static const Panel p{0, nullptr, kPc1360Symbols, 150, 32, pc1360Dot, 5, false};
    return p;
}

Sc61860Lcd::Sc61860Lcd(const Panel& panel)
    : panel_(&panel), ram_(panel.ramSize(), 0), litCycles_(panel.ramSize() * 8, 0), settled_(panel.ramSize(), 0) {}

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
    return panel_->busyWhileDark && offset == kBusyOffset ? kBusyBit : 0;
}

void Sc61860Lcd::settle(std::size_t offset, std::uint64_t now) {
    const std::uint64_t span = now - settled_[offset];
    settled_[offset] = now;
    if (span == 0) return;
    for (unsigned lit = litMask(offset); lit; lit &= lit - 1)
        litCycles_[offset * 8 + static_cast<std::size_t>(std::countr_zero(lit))] += span;
}

void Sc61860Lcd::settleAll(std::uint64_t now) {
    for (std::size_t i = 0; i < ram_.size(); ++i) settle(i, now);
}

void Sc61860Lcd::write(std::uint16_t offset, std::uint8_t v, std::uint64_t now) {
    if (offset >= ram_.size()) return;
    settle(offset, now);
    ram_[offset] = v;
}

bool Sc61860Lcd::symbolSet(std::string_view name) const {
    for (const Symbol& s : panel_->symbols)
        if (s.name == name && (read(s.offset) >> s.bit & 1)) return true;
    return false;
}

void Sc61860Lcd::setControl(std::uint8_t port, std::uint64_t now) {
    const bool dis = (port & 0x01) != 0, off = (port & 0x08) != 0;
    if (dis == dis_ && off == off_) return;   // the port also drives the buzzer and XOUT: often written
    settleAll(now);
    dis_ = dis;
    off_ = off;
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
    f.width = panel_->frameWidth();
    f.height = panel_->frameHeight();
    const auto n = static_cast<std::size_t>(f.width * f.height);
    f.dots.assign(n, 0);
    f.brightness.assign(n, 0.0f);
    for (int x = 0; x < f.width; ++x)
        for (int y = 0; y < f.height; ++y) {
            const Dot d = panel_->dot(x, y);
            const auto at = static_cast<std::size_t>(y * f.width + x);
            f.brightness[at] = duty(d.offset, d.bit);
            f.dots[at] = litNow(d.offset, d.bit) ? 1 : 0;
        }
    out.frame = std::move(f);
    for (const Symbol& s : panel_->symbols) {
        out.indicators.push_back({s.name, litNow(s.offset, s.bit), duty(s.offset, s.bit)});
    }
    std::fill(litCycles_.begin(), litCycles_.end(), 0);
    windowStart_ = now;
    return out;
}

calcu::machine::DisplayDescriptor Sc61860Lcd::descriptor(const Panel& panel) {
    calcu::machine::DisplayDescriptor d;
    if (panel.positions)
        d.geometry = calcu::machine::DotMatrixGeometry{panel.frameWidth(), panel.frameHeight(),
                                                       calcu::machine::CellGrouping{kColumns, kRows, panel.positions, panel.lines}};
    else
        d.geometry = calcu::machine::DotMatrixGeometry{panel.frameWidth(), panel.frameHeight(), std::nullopt};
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
