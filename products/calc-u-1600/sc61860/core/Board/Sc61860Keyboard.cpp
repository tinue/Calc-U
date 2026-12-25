#include "Board/Sc61860Keyboard.hpp"

namespace c1403 {

namespace {

// Strobe n (0-based) x IA m (0-based): KO n on the PC-1403, IB n on the PC-1401.
#define P2(n, m, name) {name, true, n, m}
// IA s x IA m (s < m), the phase-1 keys.
#define IA(s, m, name) {name, false, s, m}

// The keys of the PC-1403 / PC-1403H (the matrix in PC-140x-Keyboard.md) that
// the PC-1475 has too; the PC-1460 has them all.
#define PC1403_COMMON                                                                              \
    P2(0, 0, "7"),     P2(0, 1, "8"),     P2(0, 2, "9"),     P2(0, 3, "div"),                      \
    P2(1, 0, "4"),     P2(1, 1, "5"),     P2(1, 2, "6"),     P2(1, 3, "mul"),                     \
    P2(1, 5, "shift"), P2(1, 6, "def"),   P2(1, 7, "sml"),                                         \
    P2(2, 0, "1"),     P2(2, 1, "2"),     P2(2, 2, "3"),     P2(2, 3, "minus"),                    \
    P2(2, 5, "q"),     P2(2, 6, "a"),     P2(2, 7, "z"),                                           \
    P2(3, 0, "0"),     P2(3, 1, "sign"),  P2(3, 2, "dot"),   P2(3, 3, "plus"),  P2(3, 4, "eq"),    \
    P2(3, 5, "w"),     P2(3, 6, "s"),     P2(3, 7, "x"),                                           \
    P2(4, 0, "hyp"),   P2(4, 1, "sin"),   P2(4, 2, "cos"),   P2(4, 3, "tan"),   P2(4, 5, "e"),     \
    P2(4, 6, "d"),     P2(4, 7, "c"),                                                              \
    P2(5, 0, "hex"),   P2(5, 1, "deg"),   P2(5, 2, "ln"),    P2(5, 3, "log"),   P2(5, 5, "r"),     \
    P2(5, 6, "f"),     P2(5, 7, "v"),                                                              \
    P2(6, 0, "exp"),   P2(6, 1, "pow"),   P2(6, 2, "sqrt"),  P2(6, 3, "sq"),    P2(6, 5, "t"),     \
    P2(6, 6, "g"),     P2(6, 7, "b"),                                                              \
    IA(0, 1, "cce"),   IA(0, 2, "stat"),  IA(0, 3, "fse"),   IA(0, 4, "down"),  IA(0, 5, "y"),     \
    IA(0, 6, "h"),     IA(0, 7, "n"),                                                              \
    IA(1, 2, "rpar"),  IA(1, 3, "recip"), IA(1, 4, "up"),    IA(1, 5, "u"),     IA(1, 6, "j"),     \
    IA(1, 7, "m"),                                                                                 \
    IA(2, 3, "lpar"),  IA(2, 4, "left"),  IA(2, 5, "i"),     IA(2, 6, "k"),     IA(2, 7, "spc"),   \
    IA(3, 4, "right"), IA(3, 5, "o"),     IA(3, 6, "l"),     IA(3, 7, "enter"),                    \
    IA(4, 5, "p"),     IA(4, 6, "comma"), IA(4, 7, "basic"),                                       \
    IA(5, 7, "cal")

#define PC1403_MEMORY P2(0, 4, "xm"), P2(1, 4, "rm"), P2(2, 4, "mplus")

const Sc61860Keyboard::Key kPc1403Keys[] = {PC1403_COMMON, PC1403_MEMORY};

// The PC-1460: the PC-1403's and LOCK, matrix code 1A, which locks SHIFT
// [ROM:pc1460/extrom00.bin@5051].
const Sc61860Keyboard::Key kPc1460Keys[] = {PC1403_COMMON, PC1403_MEMORY, IA(5, 6, "lock")};

// The PC-1475 (the export model): the PC-1403's codes, DEL, backspace and INS
// on its memory keys, which they are in CAL mode
// [ROM:pc1475/b0-1475.rom@434D], [ROM:pc1475/b6-1475.rom@58F1]. The jumper KS8
// to IA8 makes it the Japanese model [ROM:pc1475/b1-1475.rom@462C].
const Sc61860Keyboard::Key kPc1475Keys[] = {PC1403_COMMON, P2(0, 4, "del"), P2(1, 4, "bs"), P2(2, 4, "ins")};

// The keys the PC-1401 generation shares: the alphabetic block, the cursor,
// mode and number keys, and the C·CE key; IB5 x IA7 has no key. The matrix
// in PC-140x-Keyboard.md, PC-1401 / PC-1402, derived from the ROM.
#define PC1401_COMMON                                                                                              \
    IA(0, 1, "7"),     IA(0, 2, "1"),     IA(0, 3, "4"),     IA(0, 4, "down"),  IA(0, 5, "r"),                    \
    IA(0, 6, "f"),     IA(0, 7, "v"),                                                                             \
    IA(1, 2, "comma"), IA(1, 3, "p"),     IA(1, 4, "up"),    IA(1, 5, "t"),     IA(1, 6, "g"),                    \
    IA(1, 7, "b"),                                                                                                \
    IA(2, 3, "o"),     IA(2, 4, "left"),  IA(2, 5, "y"),     IA(2, 6, "h"),     IA(2, 7, "n"),                    \
    IA(3, 4, "right"), IA(3, 5, "u"),     IA(3, 6, "j"),     IA(3, 7, "m"),                                       \
    IA(4, 5, "i"),     IA(4, 6, "k"),     IA(4, 7, "spc"),                                                        \
    IA(5, 6, "l"),     IA(5, 7, "enter"),                                                                         \
    IA(6, 7, "0"),                                                                                                \
    P2(0, 0, "sign"),  P2(0, 1, "8"),     P2(0, 2, "2"),     P2(0, 3, "5"),     P2(0, 4, "cal"),                  \
    P2(0, 5, "q"),     P2(0, 6, "a"),     P2(0, 7, "z"),                                                          \
    P2(1, 0, "dot"),   P2(1, 1, "9"),     P2(1, 2, "3"),     P2(1, 3, "6"),     P2(1, 4, "basic"),                \
    P2(1, 5, "w"),     P2(1, 6, "s"),     P2(1, 7, "x"),                                                          \
    P2(2, 0, "plus"),  P2(2, 1, "div"),   P2(2, 2, "minus"), P2(2, 3, "mul"),   P2(2, 4, "def"),                  \
    P2(2, 5, "e"),     P2(2, 6, "d"),     P2(2, 7, "c"),                                                          \
    P2(3, 6, "xm"),    P2(3, 7, "eq"),    P2(4, 7, "mplus"), P2(5, 0, "cce"),   P2(5, 6, "shift"),                \
    P2(5, 7, "rm")

const Sc61860Keyboard::Key kPc1401Keys[] = {
    PC1401_COMMON,
    P2(3, 0, "rpar"),  P2(3, 1, "lpar"),  P2(3, 2, "sq"),    P2(3, 3, "sqrt"),  P2(3, 4, "pow"),   P2(3, 5, "exp"),
    P2(4, 0, "stat"),  P2(4, 1, "recip"), P2(4, 2, "log"),   P2(4, 3, "ln"),    P2(4, 4, "deg"),   P2(4, 5, "hex"),
    P2(5, 1, "fse"),   P2(5, 2, "tan"),   P2(5, 3, "cos"),   P2(5, 4, "sin"),   P2(5, 5, "hyp"),
};

// The PC-1421: its financial keys where the PC-1401 has its function keys;
// ( and ) are RM and M+ in BASIC. Derived from its key tables, which give
// the same codes at these positions (PC-140x-Keyboard.md; bas-1421.rom 8246,
// 8294).
const Sc61860Keyboard::Key kPc1421Keys[] = {
    PC1401_COMMON,
    P2(3, 0, "sqrt"),  P2(3, 1, "recip"), P2(3, 2, "pow"),   P2(3, 3, "mar"),   P2(3, 4, "sel"),   P2(3, 5, "cst"),
    P2(4, 0, "pct"),   P2(4, 1, "pmt"),   P2(4, 2, "fv"),    P2(4, 3, "pv"),    P2(4, 4, "fin-i"), P2(4, 5, "fin-n"),
    P2(5, 1, "cfi"),   P2(5, 2, "acc"),   P2(5, 3, "p1p2"),  P2(5, 4, "amrt"),  P2(5, 5, "comp"),
};

// What the PC-1350 and the PC-1360 share: the keys of their strobes 1-6.
#define PC1350_COMMON \
    P2(0, 6, "shift"), P2(0, 5, "def"),       P2(0, 4, "sml"),   P2(0, 3, "comma"), P2(0, 2, "semicolon"),  \
    P2(0, 1, "colon"), P2(0, 0, "rpar"),                                                                    \
    P2(1, 6, "q"),     P2(1, 5, "a"),         P2(1, 4, "z"),     P2(1, 3, "minus"), P2(1, 2, "mul"),        \
    P2(1, 1, "div"),   P2(1, 0, "lpar"),                                                                    \
    P2(2, 6, "w"),     P2(2, 5, "s"),         P2(2, 4, "x"),     P2(2, 3, "plus"),  P2(2, 2, "3"),          \
    P2(2, 1, "6"),     P2(2, 0, "9"),                                                                       \
    P2(3, 6, "e"),     P2(3, 5, "d"),         P2(3, 4, "c"),     P2(3, 3, "dot"),   P2(3, 2, "2"),          \
    P2(3, 1, "5"),     P2(3, 0, "8"),                                                                       \
    P2(4, 6, "r"),     P2(4, 5, "f"),         P2(4, 4, "v"),     P2(4, 3, "0"),     P2(4, 2, "1"),          \
    P2(4, 1, "4"),     P2(4, 0, "7"),                                                                       \
    P2(5, 6, "t"),     P2(5, 5, "g"),         P2(5, 4, "b"),     P2(5, 3, "right"), P2(5, 2, "left"),       \
    P2(5, 1, "down"),  P2(5, 0, "up")

// The PC-1350: the codes of its ROM's key scan (phase 1 IA1-IA6 x the lines
// above, phase 2 KO1-KO6 x IA1-IA7, [ROM:pc1350/cpu-1350.rom@0436]) and its
// key table [ROM:pc1350/bas-1350.rom@8403].
const Sc61860Keyboard::Key kPc1350Keys[] = {
    IA(0, 6, "y"),     IA(0, 5, "h"),         IA(0, 4, "n"),     IA(0, 3, "del"),   IA(0, 2, "ins"),
    IA(1, 6, "u"),     IA(1, 5, "j"),         IA(1, 4, "m"),     IA(1, 3, "mode"),
    IA(2, 6, "i"),     IA(2, 5, "k"),         IA(2, 4, "spc"),   IA(2, 3, "cls"),
    IA(3, 6, "o"),     IA(3, 5, "l"),         IA(3, 4, "enter"),
    IA(4, 6, "p"),     IA(4, 5, "eq"),
    PC1350_COMMON,
};

// The PC-1360 (the export model): read off the codes of its ROM's key scan
// (phase 1 IA1-IA6 x the lines above, phase 2 KS1-KS7 x IA1-IA7,
// [ROM:pc1360/cpu-1360.rom@00B5]) and its key code table
// [ROM:pc1360/B0-1360.rom@46C0]. Matrix places whose code does nothing on
// the export model are left out. The POWER switch at OFF joins IA7 and IA8,
// which the ROM reads with IA7 driven and no strobe
// [ROM:pc1360/cpu-1360.rom@0139]; the scan never strobes IA7, so it sees no
// key there.
const Sc61860Keyboard::Key kPc1360Keys[] = {
    IA(0, 6, "u"),     IA(0, 5, "j"),         IA(0, 4, "m"),     IA(0, 3, "mode"),
    IA(1, 6, "i"),     IA(1, 5, "k"),         IA(1, 4, "spc"),   IA(1, 3, "cls"),
    IA(2, 6, "o"),     IA(2, 5, "l"),         IA(2, 4, "enter"),
    IA(3, 6, "p"),     IA(3, 5, "eq"),
    PC1350_COMMON,
    P2(6, 6, "y"),     P2(6, 5, "h"),         P2(6, 4, "n"),     P2(6, 3, "del"),   P2(6, 2, "ins"),
};

// The PC-1261 (the export model): the codes of its ROM's key scan (phase 1
// IA1-IA7 x the lines above, phase 2 IB1-IB3 x IA1-IA8,
// [ROM:pc1261/cpu-1261.rom@03C1]) and its key table
// [ROM:pc1261/bas-1261.rom@83A0]. IA4 x IA5 (code 15) has no key.
const Sc61860Keyboard::Key kPc1261Keys[] = {
    IA(0, 7, "v"),     IA(0, 6, "f"),     IA(0, 5, "r"),     IA(0, 4, "up"),    IA(0, 3, "4"),     IA(0, 2, "1"),
    IA(0, 1, "7"),
    IA(1, 7, "b"),     IA(1, 6, "g"),     IA(1, 5, "t"),     IA(1, 4, "left"),  IA(1, 3, "p"),     IA(1, 2, "eq"),
    IA(2, 7, "n"),     IA(2, 6, "h"),     IA(2, 5, "y"),     IA(2, 4, "right"), IA(2, 3, "o"),
    IA(3, 7, "m"),     IA(3, 6, "j"),     IA(3, 5, "u"),
    IA(4, 7, "spc"),   IA(4, 6, "k"),     IA(4, 5, "i"),
    IA(5, 7, "enter"), IA(5, 6, "l"),
    IA(6, 7, "0"),
    P2(0, 7, "c"),     P2(0, 6, "d"),     P2(0, 5, "e"),     P2(0, 4, "down"),  P2(0, 3, "div"),   P2(0, 2, "mul"),
    P2(0, 1, "cce"),   P2(0, 0, "minus"),
    P2(1, 7, "x"),     P2(1, 6, "s"),     P2(1, 5, "w"),     P2(1, 4, "shift"), P2(1, 3, "6"),     P2(1, 2, "3"),
    P2(1, 1, "9"),     P2(1, 0, "plus"),
    P2(2, 7, "z"),     P2(2, 6, "a"),     P2(2, 5, "q"),     P2(2, 4, "def"),   P2(2, 3, "5"),     P2(2, 2, "2"),
    P2(2, 1, "8"),     P2(2, 0, "dot"),
};
constexpr Sc61860Keyboard::Position kPc1261Positions[] = {{"run", 0x00, 8}, {"pro", 0x02, 2}, {"rsv", 0x01, 1}};

#undef PC1403_COMMON
#undef PC1403_MEMORY
#undef PC1401_COMMON
#undef PC1350_COMMON
#undef P2
#undef IA

} // namespace

const Sc61860Keyboard::Matrix& Sc61860Keyboard::pc1403() {
    static const Matrix m{kPc1403Keys, PowerSwitch::JoinsIa7Ia8};
    return m;
}

const Sc61860Keyboard::Matrix& Sc61860Keyboard::pc1460() {
    static const Matrix m{kPc1460Keys, PowerSwitch::JoinsIa7Ia8};
    return m;
}

const Sc61860Keyboard::Matrix& Sc61860Keyboard::pc1475() {
    static const Matrix m{kPc1475Keys, PowerSwitch::JoinsIa7Ia8};
    return m;
}

const Sc61860Keyboard::Matrix& Sc61860Keyboard::pc1401() {
    static const Matrix m{kPc1401Keys, PowerSwitch::RaisesIb1};
    return m;
}

const Sc61860Keyboard::Matrix& Sc61860Keyboard::pc1421() {
    static const Matrix m{kPc1421Keys, PowerSwitch::RaisesIb1};
    return m;
}

// KO7 to IA8: the link of the export model. The ROM reads it at each start;
// without it the machine is the Japanese one, with the same ROM
// [ROM:pc1350/cpu-1350.rom@04F2].
constexpr Sc61860Keyboard::Key kPc1350Link{"export link", true, 6, 7};

const Sc61860Keyboard::Matrix& Sc61860Keyboard::pc1350() {
    static const Matrix m{kPc1350Keys, PowerSwitch::JoinsIa7Ia8, &kPc1350Link};
    return m;
}

// KS8 to IA7: the jumper of the export model, which the ROM reads at its
// start to choose its key tables and messages [ROM:pc1360/B3-1360.rom@45A2].
constexpr Sc61860Keyboard::Key kPc1360Jumper{"export jumper", true, 7, 6};

const Sc61860Keyboard::Matrix& Sc61860Keyboard::pc1360() {
    static const Matrix m{kPc1360Keys, PowerSwitch::JoinsIa7Ia8, &kPc1360Jumper};
    return m;
}

const Sc61860Keyboard::Matrix& Sc61860Keyboard::pc1261() {
    static const Matrix m{kPc1261Keys, PowerSwitch::JoinsIb4Ia8, nullptr, kPc1261Positions};
    return m;
}

std::vector<std::string> Sc61860Keyboard::names(const Matrix& m) {
    std::vector<std::string> out;
    for (const Key& k : m.keys) out.emplace_back(k.name);
    out.emplace_back(kBrk);
    for (const Position& p : m.positions) out.emplace_back(p.name);
    if (!m.positions.empty()) out.emplace_back(kMode);
    return out;
}

void Sc61860Keyboard::modeKey(bool shifted) {
    constexpr std::size_t kRun = 0, kPro = 1, kRsv = 2;
    if (powerOff_ || matrix_->positions.empty()) return;
    position_ = shifted ? kRsv : position_ == kRun ? kPro : kRun;
}

bool Sc61860Keyboard::press(std::string_view name, bool down) {
    if (name == kBrk) {
        brk_ = down;
        return true;
    }
    const auto keys = matrix_->keys;
    for (std::size_t i = 0; i < keys.size(); ++i)
        if (name == keys[i].name) {
            if (down) held_.insert(i);
            else held_.erase(i);
            return true;
        }
    for (std::size_t i = 0; i < matrix_->positions.size(); ++i)
        if (name == matrix_->positions[i].name) {
            if (down) position_ = i;
            return true;
        }
    return false;
}

std::uint8_t Sc61860Keyboard::senseIa(std::uint8_t iaDriven, std::uint8_t phase2Driven) const {
    std::uint8_t v = iaDriven;
    auto join = [&](std::uint8_t a, std::uint8_t b) {
        if (iaDriven & (1u << a)) v = static_cast<std::uint8_t>(v | (1u << b));
        if (iaDriven & (1u << b)) v = static_cast<std::uint8_t>(v | (1u << a));
    };
    for (std::size_t i : held_) {
        const Key& k = matrix_->keys[i];
        if (k.phase2) {
            if (phase2Driven & (1u << k.strobe)) v = static_cast<std::uint8_t>(v | (1u << k.sense));
        } else {
            join(k.strobe, k.sense);
        }
    }
    if (powerOff_ && matrix_->power == PowerSwitch::JoinsIa7Ia8) join(6, 7);
    if (powerOff_ && matrix_->power == PowerSwitch::JoinsIb4Ia8 && (phase2Driven & 0x08)) v |= 0x80;
    if (const Key* j = matrix_->jumper; j && jumper_ && (phase2Driven & (1u << j->strobe)))
        v = static_cast<std::uint8_t>(v | (1u << j->sense));
    return v;
}

} // namespace c1403
