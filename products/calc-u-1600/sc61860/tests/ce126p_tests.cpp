// The CE-126P against the computer's side of the port (Port11Computer.hpp):
// its select, its data bytes and busy time, its line on the paper (dots
// from the printer's own font, the text layer) and its FEED key.

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "Board/Board1403.hpp"
#include "Ce126p/Ce126p.hpp"
#include "Ce126p/Ce126pPaper.hpp"
#include "Machine/Models1403.hpp"
#include "Port11Computer.hpp"
#include "TestHarness.hpp"
#include "paper/Paper.hpp"

using c1403::Board1403;
using c1403::Ce126p;
using c1403::Port11Device;
using c1403::Port11Lines;
using c1403::test::Computer;
using c1403::test::kMs;
namespace paper = calcu::paper;
namespace p126 = ce126ppaper;

namespace {

// Two devices on one port, as the board joins them: the same lines, ACK
// and the data lines wired-OR.
struct Both final : Port11Device {
    Port11Device& a;
    Port11Device& b;
    Both(Port11Device& x, Port11Device& y) : a(x), b(y) {}
    void update(const Port11Lines& l, std::uint64_t cycle) override {
        a.update(l, cycle);
        b.update(l, cycle);
    }
    bool ack() const override { return a.ack() || b.ack(); }
    std::uint8_t data() const override { return static_cast<std::uint8_t>(a.data() | b.data()); }
};

// The ROM's print line: select 20, the codes, 0D, 0E.
bool printLine(Computer& c, const std::vector<std::uint8_t>& codes) {
    if (!c.selectPrinter(Ce126p::kSelectPrinter, false)) return false;
    for (std::uint8_t b : codes)
        if (!c.printByte(b)) return false;
    return c.printByte(0x0D) && c.printByte(0x0E);
}

std::vector<std::uint8_t> codesOf(const std::string& s) { return std::vector<std::uint8_t>(s.begin(), s.end()); }

// The paper's dots as (x, y) in dot pitches from the line's top left.
std::set<std::pair<int, int>> dotCells(const paper::Paper& p, paper::Coord top) {
    std::set<std::pair<int, int>> out;
    for (const auto& m : p.marks())
        if (const auto* d = std::get_if<paper::Dot>(&m)) {
            const auto x = (d->at.x - p126::kMargin) / p126::kDotAcross;
            const auto y = (d->at.y - top) / p126::kDotDown;
            out.insert({static_cast<int>(x), static_cast<int>(y)});
        }
    return out;
}

} // namespace

// Select 10 latches the cassette remote: the motor runs without an answer
// (the ROM looks for none) and keeps running through printing; 00 lets it go.
TEST(ce126p_cassette_remote) {
    Ce126p p(Board1403::kCyclesPerSecond);
    Computer c{p, {}};
    CHECK(!p.deck().status().motor);
    CHECK(!c.selectPrinter(Ce126p::kSelectRemoteOn, true));
    CHECK(p.deck().status().motor);
    CHECK(printLine(c, codesOf("A")));
    CHECK(p.deck().status().motor);
    c.selectPrinter(Ce126p::kSelectRemoteOff, false);
    CHECK(!p.deck().status().motor);
}

// Select 0F gets ACK within the ROM's window and lets it fall again; 20 no
// answer; the drive's 41 and 45 none either.
TEST(ce126p_select_codes) {
    Ce126p p(Board1403::kCyclesPerSecond);
    Computer c{p, {}};
    CHECK(c.selectPrinter(Ce126p::kSelectTest, true));
    CHECK(c.waitAck(false, 20 * kMs));
    CHECK(c.selectPrinter(Ce126p::kSelectPrinter, false));
    CHECK(!p.ack());
    CHECK(!c.selectPrinter(0x41, true));
    CHECK(!c.selectPrinter(0x45, true));
    CHECK(!c.selectPrinter(0x10, true));
}

// The bytes after select 20 go into the line; 0D prints it; 0E and 0F do
// nothing; after 0D ACK stays high (busy) for 1.25 s.
TEST(ce126p_bytes_and_busy_time) {
    Ce126p p(Board1403::kCyclesPerSecond);
    paper::Paper paperRoll(p126::description());
    paperRoll.bind(&p);
    Computer c{p, {}};
    CHECK(c.selectPrinter(Ce126p::kSelectPrinter, false));
    CHECK(c.printByte(0x0F));   // the ROM's printer init
    for (std::uint8_t b : codesOf("HELL\x30")) CHECK(c.printByte(b));   // the printer's O is 30
    CHECK(p.line() == codesOf("HELL\x30"));
    CHECK(paperRoll.empty());
    CHECK(c.printByte(0x0D));
    CHECK(p.line().empty());
    CHECK_EQ(paperRoll.text().size(), std::size_t{1});
    CHECK_EQ(paperRoll.text()[0].text, std::string("HELLO"));
    // Busy: 0E waits for ACK low about 1.25 s.
    const std::uint64_t from = c.t;
    CHECK(!c.printByte(0x0E, 1000 * kMs));
    c.t = from;
    CHECK(c.printByte(0x0E, 2000 * kMs));
    CHECK(c.t - from >= (1250 * kMs) - 10 * kMs);
    CHECK(c.t - from <= (1250 * kMs) + 10 * kMs);
}

// A line takes 24 positions, more are dropped; a new select starts a new
// byte, the line kept.
TEST(ce126p_line_of_24_positions) {
    Ce126p p(Board1403::kCyclesPerSecond);
    Computer c{p, {}};
    CHECK(c.selectPrinter(Ce126p::kSelectPrinter, false));
    for (int i = 0; i < 30; ++i) CHECK(c.printByte(static_cast<std::uint8_t>('A' + i % 26)));
    CHECK_EQ(p.line().size(), std::size_t{24});
    CHECK_EQ(p.line().back(), std::uint8_t{'X'});
}

// With the CE-140F's select code the printer stays deaf: its data phase
// starts only after its own 20.
TEST(ce126p_deaf_to_other_devices) {
    Ce126p p(Board1403::kCyclesPerSecond);
    Computer c{p, {}};
    c.selectPrinter(0x41, false);
    c.printByte(0x41);   // a byte to another device: ACK never comes, nothing taken
    CHECK(p.line().empty());
    CHECK(c.selectPrinter(Ce126p::kSelectPrinter, false));
    CHECK(c.printByte('A'));
    CHECK(p.line() == codesOf("A"));
}

// The printer and a drive stub on one port: select 0F is answered by the
// printer alone, the select phase itself by both together.
TEST(ce126p_beside_another_device) {
    struct Silent final : Port11Device {
        c1403::Port11Select s;
        Port11Lines was;
        void update(const Port11Lines& l, std::uint64_t) override {
            s.step(was, l);
            was = l;
        }
        bool ack() const override { return s.ack(); }
        std::uint8_t data() const override { return 0; }
    } other;
    Ce126p p(Board1403::kCyclesPerSecond);
    Both port(p, other);
    Computer c{port, {}};
    CHECK(c.selectPrinter(Ce126p::kSelectTest, true));
    CHECK(c.waitAck(false, 20 * kMs));
    CHECK(printLine(c, codesOf("AB")));
}

// The PC-1401's select (bas-1401.rom@A875): XOUT alone, DOUT low. The
// CE-126P answers it and prints, on the PC-1401's clock; the CE-140F, which
// tells a select by DOUT, stays quiet.
TEST(ce126p_pc1401_select_without_dout) {
    Ce126p p(c1403::modelOf(c1403::kPc1401)->cyclesPerSecond);
    Computer c{p, {}};
    CHECK(c.selectPrinter(Ce126p::kSelectTest, true, false));
    CHECK(c.selectPrinter(Ce126p::kSelectPrinter, false, false));
    CHECK(c.printByte('A'));
    CHECK(c.printByte(0x0D));
    CHECK(c.printByte(0x0E));
    CHECK(p.line().empty());
    c1403::Port11Select drive;
    CHECK(!drive.step(Port11Lines{}, Port11Lines{false, true, 0}));
    CHECK(!drive.ack());
}

// The paper: the description; a line's dots are the font's bitmaps, 7 dot
// columns a position, the character's 5 first; its text the
// characters; the paper fed one line.
TEST(ce126p_line_on_the_paper) {
    const auto& d = p126::description();
    CHECK(d.unit == (paper::Millimetres{1, 100}));
    CHECK_EQ(d.width, paper::units(5740));                          // 57.4 mm
    CHECK_EQ(d.printableWidth, 168 * p126::kDotAcross);              // 168 dot columns of 0.2766 mm
    CHECK_EQ(d.printableLeft + p126::kDotAcross / 2, paper::units(629));   // the first dot's centre 6.29 mm in
    CHECK(d.form == paper::MarkForm::Dots);
    CHECK_EQ(d.pictureDotsPerInch, 600);
    CHECK(d.textLayer);

    Ce126p p(Board1403::kCyclesPerSecond);
    paper::Paper paperRoll(d);
    paperRoll.bind(&p);
    Computer c{p, {}};
    // The PC-1403 sends F0 for its 0 and 30 for its O.
    CHECK(printLine(c, {0xF0, 0x30, 'A'}));
    CHECK_EQ(paperRoll.text()[0].text, std::string("0OA"));
    CHECK_EQ(p.standing(), p126::kLine);
    std::set<std::pair<int, int>> want;
    const std::uint8_t codes[3] = {0xF0, 0x30, 'A'};
    for (int i = 0; i < 3; ++i)
        for (int col = 0; col < 5; ++col)
            for (int row = 0; row < 7; ++row)
                if (p126::kGlyphs[codes[i]].columns[static_cast<std::size_t>(col)] & (1u << row))
                    want.insert({i * 7 + col, row});
    CHECK(dotCells(paperRoll, 0) == want);
}

// Every code's character: ASCII where the printer has it, the
// printer's own where it differs; a blank for a code that prints nothing;
// U+FFFD for a glyph nobody identified; 0D-0F take no position.
TEST(ce126p_characters_of_the_codes) {
    CHECK_EQ(std::string(p126::kGlyphs['A'].text), std::string("A"));
    CHECK_EQ(std::string(p126::kGlyphs[0x30].text), std::string("O"));
    CHECK_EQ(std::string(p126::kGlyphs[0xF0].text), std::string("0"));
    CHECK_EQ(std::string(p126::kGlyphs[0x5C].text), std::string("\xC2\xA5"));          // ¥
    CHECK_EQ(std::string(p126::kGlyphs[0x19].text), std::string("\xCF\x80"));          // π
    CHECK_EQ(std::string(p126::kGlyphs[0xB1].text), std::string("\xEF\xBD\xB1"));      // ｱ
    CHECK_EQ(std::string(p126::kGlyphs[0x06].text), std::string("\xEF\xBF\xBD"));      // unidentified
    CHECK_EQ(std::string(p126::kGlyphs[0x00].text), std::string(" "));
    CHECK_EQ(std::string(p126::kGlyphs[0x0D].text), std::string());
    for (int code = 0; code < 256; ++code) CHECK(p126::kGlyphs[code].text != nullptr);
    CHECK_EQ(p126::lineText({'A', ' ', 'B', ' ', ' '}), std::string("A B"));
}

// 0A feeds an empty line first and takes a position; 08 takes one; FEED
// feeds one empty line and keeps the printer busy as a printed line does.
TEST(ce126p_feeds) {
    Ce126p p(Board1403::kCyclesPerSecond);
    paper::Paper paperRoll(p126::description());
    paperRoll.bind(&p);
    Computer c{p, {}};
    CHECK(printLine(c, {'A', 0x0A, 'B', 0x08, 'C'}));
    CHECK_EQ(paperRoll.text().size(), std::size_t{2});
    CHECK_EQ(paperRoll.text()[0].text, std::string());
    CHECK_EQ(paperRoll.text()[1].text, std::string("A B C"));
    CHECK_EQ(p.standing(), 2 * p126::kLine);
    c.pass(3000 * kMs);
    p.controls().press(Ce126p::kFeed);
    p.controls().release(Ce126p::kFeed);
    CHECK_EQ(paperRoll.text().size(), std::size_t{3});
    CHECK_EQ(p.standing(), 3 * p126::kLine);
    CHECK(c.selectPrinter(Ce126p::kSelectPrinter, false));
    CHECK(!c.printByte('D', 500 * kMs));   // still feeding
}

// On a real port the tape's tones are on XOUT: with a start time a select
// begins only once XOUT has been high that long, and no tone starts one.
TEST(port11_select_start_time) {
    struct Link final : c1403::Ce126pWire::Link {
        std::vector<std::uint8_t> bytes;
        std::vector<bool> remotes;
        void printed(std::uint8_t b) override { bytes.push_back(b); }
        void remote(bool on) override { remotes.push_back(on); }
    } link;
    // A microsecond clock, a start after 1 ms.
    c1403::Ce126pWire w(link, 1'000'000, 1000);
    Port11Lines l;
    std::uint64_t t = 0;
    const auto to = [&](std::uint64_t after) { t += after; w.update(l, t); };
    for (int i = 0; i < 40; ++i) {   // 2 kHz, then 4 kHz
        l.xout = !l.xout;
        to(i < 20 ? 250 : 125);
        CHECK(!w.ack());
    }
    l.xout = true;
    to(5000);
    to(999);
    CHECK(!w.ack());
    to(1);   // the lines unchanged: time alone starts it
    CHECK(w.ack());
    const auto byte = [&](std::uint8_t value) {
        for (int bit = 0; bit < 8; ++bit) {
            l.data = (value >> bit) & 1 ? c1403::kDout : 0;
            l.busy = true;
            to(100);
            l.busy = false;
            to(100);
        }
    };
    byte(0x20);
    l.xout = false;
    to(100);
    byte(0x41);
    CHECK(link.bytes == (std::vector<std::uint8_t>{0x41}));
    CHECK(link.remotes.empty());
    // The printer test's answer: 8 ms of this clock.
    l.xout = true;
    to(0);
    to(1000);
    byte(0x0F);
    l.xout = false;
    to(100);
    CHECK(w.ack());
    to(7999);
    CHECK(w.ack());
    to(1);
    CHECK(!w.ack());
}

// ── The older computers' select (SelWire), as a PC-1261's ROM drives it ──

namespace {

struct Pc1261Port {
    static constexpr std::uint8_t kSel1 = c1403::kIo1, kSel2 = c1403::kIo2, kBoth = kSel1 | kSel2;
    Ce126p p{Board1403::kCyclesPerSecond};
    Port11Lines l;
    std::uint64_t t = 0;
    std::uint8_t sel = 0;

    void run(std::uint64_t cycles) {
        p.update(l, t);
        t += cycles;
        p.update(l, t);
    }
    void set(std::uint8_t s, std::uint64_t cycles) {
        sel = l.data = s;
        run(cycles);
    }
    // The ROM's search for a printer: one BUSY pulse between two ACL.
    bool found() {
        set(kBoth, 260);
        set(kSel2, 230);
        CHECK(!p.ack());
        l.busy = true;
        run(5);
        const bool there = p.ack();
        l.busy = false;
        run(1000);
        set(kBoth, 260);
        set(kSel2, 230);
        set(0, 230);
        return there;
    }
    void byte(std::uint8_t v, int bits = 8) {
        for (int i = 0; i < bits; ++i) {
            l.data = static_cast<std::uint8_t>(sel | (v >> i & 1 ? c1403::kDout : 0));
            run(15);
            CHECK(!p.ack());
            l.busy = true;
            run(5);
            CHECK(p.ack());
            l.busy = false;
            run(25);
        }
    }
};

} // namespace

// The search finds the printer and prints nothing; bytes print, 30 as the
// digit 0 and 4F as the letter O; a byte broken off is dropped; after 0D ACK
// stays high for the line, but not during a search.
TEST(ce126p_sel_prints_and_waits) {
    Pc1261Port c;
    CHECK(c.found());
    CHECK(c.p.line().empty());
    c.set(c.kSel2, 230);
    c.byte('A');
    c.byte(0x30);
    c.byte(0x4F);
    c.byte(0xFF, 3);
    c.set(0, 230);
    c.set(c.kSel2, 230);
    c.byte('B');
    CHECK((c.p.line() == std::vector<std::uint8_t>{'A', 0xF0, 0x30, 'B'}));
    c.byte(0x0D);
    CHECK(c.p.ack());
    c.set(0, 230);
    CHECK(c.found());
    c.set(c.kSel2, 1300 * kMs);
    CHECK(!c.p.ack());
}

// SEL1 alone runs the motor, by time alone: no line changes after it.
TEST(ce126p_sel1_is_the_remote) {
    Pc1261Port c;
    c.l.data = c.kSel1;
    c.p.update(c.l, 0);
    c.p.tapeOut(false, 100);
    CHECK(!c.p.deck().status().motor);
    c.p.tapeOut(false, 100);
    CHECK(c.p.deck().status().motor);
    c.t = 200;
    c.set(0, 5);
    CHECK(!c.p.deck().status().motor);
}

// The nibbles a PC-1403 sends the drive are no SEL: BUSY rises within 0.5 ms.
TEST(ce126p_sel_ignores_the_drives_nibbles) {
    Pc1261Port c;
    for (int v = 0; v < 16; ++v) {
        c.set(static_cast<std::uint8_t>(v), 115);
        CHECK(!c.p.ack());
        c.l.busy = true;
        c.run(500);
        CHECK(!c.p.ack());
        CHECK(!c.p.deck().status().motor);
        c.l.busy = false;
        c.run(5);
        c.set(0, 5);
    }
    CHECK(c.p.line().empty());
}
