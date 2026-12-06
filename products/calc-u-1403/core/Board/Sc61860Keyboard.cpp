#include "Board/Sc61860Keyboard.hpp"

namespace c1403 {

namespace {

// Strobe n (0-based) x IA m (0-based): KO n on the PC-1403, IB n on the PC-1401.
#define P2(n, m, name) {name, true, n, m}
// IA s x IA m (s < m), the phase-1 keys.
#define IA(s, m, name) {name, false, s, m}

// The matrix in PC-140x-Keyboard.md, PC-1403 / PC-1403H.
const Sc61860Keyboard::Key kPc1403Keys[] = {
    P2(0, 0, "7"),     P2(0, 1, "8"),     P2(0, 2, "9"),     P2(0, 3, "div"),   P2(0, 4, "xm"),
    P2(1, 0, "4"),     P2(1, 1, "5"),     P2(1, 2, "6"),     P2(1, 3, "mul"),   P2(1, 4, "rm"),
    P2(1, 5, "shift"), P2(1, 6, "def"),   P2(1, 7, "sml"),
    P2(2, 0, "1"),     P2(2, 1, "2"),     P2(2, 2, "3"),     P2(2, 3, "minus"), P2(2, 4, "mplus"),
    P2(2, 5, "q"),     P2(2, 6, "a"),     P2(2, 7, "z"),
    P2(3, 0, "0"),     P2(3, 1, "sign"),  P2(3, 2, "dot"),   P2(3, 3, "plus"),  P2(3, 4, "eq"),
    P2(3, 5, "w"),     P2(3, 6, "s"),     P2(3, 7, "x"),
    P2(4, 0, "hyp"),   P2(4, 1, "sin"),   P2(4, 2, "cos"),   P2(4, 3, "tan"),   P2(4, 5, "e"),
    P2(4, 6, "d"),     P2(4, 7, "c"),
    P2(5, 0, "hex"),   P2(5, 1, "deg"),   P2(5, 2, "ln"),    P2(5, 3, "log"),   P2(5, 5, "r"),
    P2(5, 6, "f"),     P2(5, 7, "v"),
    P2(6, 0, "exp"),   P2(6, 1, "pow"),   P2(6, 2, "sqrt"),  P2(6, 3, "sq"),    P2(6, 5, "t"),
    P2(6, 6, "g"),     P2(6, 7, "b"),
    IA(0, 1, "cce"),   IA(0, 2, "stat"),  IA(0, 3, "fse"),   IA(0, 4, "down"),  IA(0, 5, "y"),
    IA(0, 6, "h"),     IA(0, 7, "n"),
    IA(1, 2, "rpar"),  IA(1, 3, "recip"), IA(1, 4, "up"),    IA(1, 5, "u"),     IA(1, 6, "j"),
    IA(1, 7, "m"),
    IA(2, 3, "lpar"),  IA(2, 4, "left"),  IA(2, 5, "i"),     IA(2, 6, "k"),     IA(2, 7, "spc"),
    IA(3, 4, "right"), IA(3, 5, "o"),     IA(3, 6, "l"),     IA(3, 7, "enter"),
    IA(4, 5, "p"),     IA(4, 6, "comma"), IA(4, 7, "basic"),
    IA(5, 7, "cal"),
};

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

#undef PC1401_COMMON
#undef P2
#undef IA

} // namespace

const Sc61860Keyboard::Matrix& Sc61860Keyboard::pc1403() {
    static const Matrix m{kPc1403Keys, PowerSwitch::JoinsIa7Ia8};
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

std::vector<std::string> Sc61860Keyboard::names(const Matrix& m) {
    std::vector<std::string> out;
    for (const Key& k : m.keys) out.emplace_back(k.name);
    out.emplace_back(kBrk);
    return out;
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
    return v;
}

} // namespace c1403
