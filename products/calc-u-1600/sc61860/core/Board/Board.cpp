#include "Board/Board.hpp"

#include <algorithm>
#include <utility>

namespace c1403 {

namespace {
using Kind = BoardSpec::Region::Kind;
using Register = BoardSpec::Register;
constexpr std::uint8_t kSelLines = kIo1 | kIo2;
constexpr std::size_t kBasicSize = 0x8000;

// A ROM of `size` bytes with `image` from its start, FF behind it.
std::vector<std::uint8_t> romImage(std::span<const std::uint8_t> image, std::size_t size) {
    std::vector<std::uint8_t> out(size, 0xFF);
    std::copy_n(image.begin(), std::min(image.size(), size), out.begin());
    return out;
}
} // namespace

Board::Board(const BoardSpec& spec, const Parts& parts, int soundRate)
    : cyclesPerSecond_(parts.cyclesPerSecond), cpu_(*this, parts.cyclesPerSecond), lcd_(parts.panel),
      keyboard_(parts.keys), buzzer_(soundRate, parts.cyclesPerSecond), spec_(spec), ramStart_(parts.ramStart),
      ram_(parts.ramBytes, 0), cards_(*this, spec.cards) {
    buzzer_.setTap([this](bool level, std::uint64_t cycles) {
        for (Port11Device* d : devices_) d->tapeOut(level, cycles);
    });
    if (spec.banks) roms_.assign(static_cast<std::size_t>(spec.banks), std::vector<std::uint8_t>(kBankSize, 0xFF));
    else roms_.assign(1, std::vector<std::uint8_t>(kBasicSize, 0xFF));
    for (const Region& r : spec.regions)
        for (std::uint32_t page = r.from >> 8; page < r.to >> 8; ++page) regions_[page] = &r;
    initRegisters();
    remap();
}

void Board::initRegisters() {
    registers_.fill(0);
    regRef(Register::Bank) = spec_.firstBank;
    regRef(Register::Slot) = RamCards::kSlotBanked;
}

void Board::loadRoms(std::span<const std::span<const std::uint8_t>> roms) {
    cpu_.loadRom(roms[0]);
    for (std::size_t i = 0; i < roms_.size() && i + 1 < roms.size(); ++i) roms_[i] = romImage(roms[i + 1], roms_[i].size());
    remap();
}

// ── The pages ──

void Board::remap() {
    for (const Region& r : spec_.regions) remap(r);
}

void Board::remap(Region::Kind kind) {
    for (const Region& r : spec_.regions)
        if (r.kind == kind) remap(r);
}

void Board::remap(const Region& r) {
    const std::vector<std::uint8_t>& rom = roms_[bankLatch() & (roms_.size() - 1)];   // without banks the one there is
    for (std::uint32_t a = r.from; a < r.to; a += 0x100) {
        const std::size_t page = a >> 8;
        const std::uint16_t at = static_cast<std::uint16_t>(a);
        switch (r.kind) {
        case Kind::Ram: {
            const std::optional<std::size_t> o = ramOffset(r, at);
            readable_[page] = o ? &ram_[*o] : nullptr;
            writable_[page] = o && !RamCards::watches(spec_.cards, static_cast<std::uint16_t>(page)) ? &ram_[*o] : nullptr;
            break;
        }
        case Kind::Rom:
        case Kind::Bank: readable_[page] = &rom[a - r.from]; break;
        case Kind::Cards:
            for (const bool c1 : {false, true}) cardPages_[c1][page] = cards_.at(at, c1);
            readable_[page] = cardPages_[cards_.c1()][page];
            break;
        case Kind::Lcd:
        case Kind::Register: break;
        }
    }
}

// Port F's card bank.
void Board::selectCards(bool c1) {
    if (c1 == cards_.c1()) return;
    cards_.selectC1(c1);
    for (const Region& r : spec_.regions)
        if (r.kind == Kind::Cards)
            std::copy(&cardPages_[c1][r.from >> 8], cardPages_[c1].data() + (r.to >> 8), &readable_[r.from >> 8]);
}

std::optional<std::size_t> Board::ramOffset(const Region& r, std::uint16_t a) const {
    if (r.images) return (a - r.from) % ram_.size();
    if (a < ramStart_ || a - ramStart_ >= ram_.size()) return std::nullopt;
    return a - ramStart_;
}

std::optional<std::uint16_t> Board::lcdOffset(const Region& r, std::uint16_t a) {
    const std::size_t offset = a & 0xFF;
    if (offset >= Sc61860Lcd::kRamSize) return std::nullopt;
    const std::size_t driver = r.driverBlock ? (a - r.from) / r.driverBlock % r.drivers : 0;
    return static_cast<std::uint16_t>(driver * Sc61860Lcd::kRamSize + offset);
}

std::uint8_t Board::peek(std::uint16_t a, std::optional<std::uint8_t> bank) const {
    if (bank)
        if (const Region* r = regionAt(a); r && r->kind == Kind::Bank)
            return roms_[*bank & (roms_.size() - 1)][a - r->from];
    const std::uint8_t* page = readable_[a >> 8];
    return page ? page[a & 0xFF] : peekSlow(a);
}

std::uint8_t Board::peekSlow(std::uint16_t a) const {
    const Region* r = regionAt(a);
    if (!r) return kOpenBus;
    if (r->kind == Kind::Lcd) {
        const std::optional<std::uint16_t> o = lcdOffset(*r, a);
        return o ? lcd_.read(*o) : kOpenBus;
    }
    if (r->kind != Kind::Register || !r->readable) return kOpenBus;
    const std::uint8_t v = reg(r->reg) & r->bits;
    if (r->reg == Register::Bank) return static_cast<std::uint8_t>(v | (ack_ ? 0x80 : 0x00));
    return v;
}

std::uint8_t Board::readSlow(std::uint16_t a) {
    // ACK as the device has it now.
    if (const Region* r = regionAt(a); r && r->kind == Kind::Register && r->reg == Register::Bank && r->readable) syncPort11();
    return peekSlow(a);
}

bool Board::ram(std::uint16_t a) const {
    const Region* r = regionAt(a);
    return r && (r->kind == Kind::Ram || r->kind == Kind::Cards) && readable_[a >> 8];
}

bool Board::writable(std::uint16_t a) const {
    const Region* r = regionAt(a);
    if (!r) return false;
    if (r->kind == Kind::Lcd) return r->tailWritable || lcdOffset(*r, a);
    return r->kind == Kind::Register || ram(a);
}

void Board::writeSlow(std::uint16_t a, std::uint8_t v) {
    const Region* r = regionAt(a);
    if (!r) return;
    switch (r->kind) {
    case Kind::Ram:
        if (const std::optional<std::size_t> o = ramOffset(*r, a); o && ram_[*o] != v) {
            ram_[*o] = v;
            cards_.ramWritten(a);
        }
        break;
    case Kind::Cards: cards_.write(a, v); break;
    case Kind::Lcd:
        if (const std::optional<std::uint16_t> o = lcdOffset(*r, a)) lcd_.write(*o, v, clock());
        break;
    case Kind::Register: writeRegister(*r, v); break;
    case Kind::Rom:
    case Kind::Bank: break;
    }
}

void Board::writeRegister(const Region& r, std::uint8_t v) {
    v &= r.bits;
    // The ROMs write the same bank or card setting again and again.
    const bool changed = std::exchange(regRef(r.reg), v) != v;
    switch (r.reg) {
    case Register::DataLines: drive(Port11Lines{lines_.busy, lines_.xout, v}); break;
    case Register::Busy: drive(Port11Lines{(v & 0x01) != 0, lines_.xout, lines_.data}); break;
    case Register::Bank:
        if (changed) remap(Kind::Bank);
        break;
    case Register::Slot:
    case Register::CardPage:
        if (changed) remap(Kind::Cards);
        break;
    case Register::Strobe:
    case Register::Unused: break;
    }
}

// ── Reset ──

// The CPU's reset clears its ports; the gate array's registers keep what they
// hold.
void Board::reset() {
    cpu_.reset();
    ia_ = ib_ = 0;
    lcd_.setControl(0, clock());
    buzzer_.setCode(0, clock());
    selectCards(false);
    drive(Port11Lines{(reg(Register::Busy) & 0x01) != 0, false, reg(Register::DataLines)});
}

void Board::coldStart() {
    std::fill(ram_.begin(), ram_.end(), 0);
    for (std::size_t i = 0; i < lcd_.panel().ramSize(); ++i) lcd_.write(static_cast<std::uint16_t>(i), 0, clock());
    for (int a = 0; a < 0x80; ++a) cpu_.setRam(static_cast<std::uint8_t>(a), 0);
    if (spec_.coldCell) write(spec_.coldCell, spec_.coldValue);
    initRegisters();
    remap();
    reset();
}

// ── The ports ──

std::uint8_t Board::strobeLines() const {
    const std::uint8_t strobes = reg(Register::Strobe);
    switch (spec_.strobe.kind) {
    case BoardSpec::Strobe::Kind::PortIb: return static_cast<std::uint8_t>(ib_ & spec_.strobe.mask);
    case BoardSpec::Strobe::Kind::Lines: return static_cast<std::uint8_t>(strobes & spec_.strobe.mask);
    case BoardSpec::Strobe::Kind::Number: break;
    }
    if (strobes == 0x0F) return 0xFF;
    return strobes >= 1 && strobes <= 8 ? static_cast<std::uint8_t>(1u << (strobes - 1)) : std::uint8_t{0};
}

std::uint8_t Board::inA() {
    return static_cast<std::uint8_t>(keyboard_.senseIa(ia_, strobeLines()) | (reg(Register::Strobe) & spec_.strobe.echo));
}

std::uint8_t Board::inB() {
    syncPort11();
    const BoardSpec::PortIb& p = spec_.portIb;
    unsigned v = ib_ & p.latched;
    if (ack_) v |= p.ack;
    v |= static_cast<unsigned>((reg(Register::DataLines) | pins_) & p.pins) << p.shift;
    if (p.more) v |= p.more(ib_, keyboard_);
    return static_cast<std::uint8_t>(v);
}

void Board::outB(std::uint8_t v) {
    ib_ = v;
    if (spec_.portIb.selects)
        drive(Port11Lines{lines_.busy, lines_.xout,
                          static_cast<std::uint8_t>((lines_.data & ~kSelLines) | ((v >> 4) & kSelLines))});
}

void Board::outF(std::uint8_t v) {
    const BoardSpec::PortF& f = spec_.portF;
    Port11Lines l = lines_;
    if (f.busy) l.busy = (v & f.busy) != 0;
    if (f.dout) l.data = static_cast<std::uint8_t>((l.data & ~kDout) | ((v & f.dout) ? kDout : 0));
    drive(l);
    selectCards((v & f.cardBank) != 0);
}

} // namespace c1403
