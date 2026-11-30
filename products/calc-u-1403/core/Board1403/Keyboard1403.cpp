#include "Board1403/Keyboard1403.hpp"

namespace c1403 {

namespace {

// KO n (0-based) x IA m (0-based), from the matrix in PC-140x-Keyboard.md.
#define KO(n, m, name) {name, true, n, m}
// IA s x IA m (s < m), the phase-1 keys.
#define IA(s, m, name) {name, false, s, m}

const std::vector<Keyboard1403::Key> kKeys = {
    KO(0, 0, "7"),     KO(0, 1, "8"),     KO(0, 2, "9"),     KO(0, 3, "div"),   KO(0, 4, "xm"),
    KO(1, 0, "4"),     KO(1, 1, "5"),     KO(1, 2, "6"),     KO(1, 3, "mul"),   KO(1, 4, "rm"),
    KO(1, 5, "shift"), KO(1, 6, "def"),   KO(1, 7, "sml"),
    KO(2, 0, "1"),     KO(2, 1, "2"),     KO(2, 2, "3"),     KO(2, 3, "minus"), KO(2, 4, "mplus"),
    KO(2, 5, "q"),     KO(2, 6, "a"),     KO(2, 7, "z"),
    KO(3, 0, "0"),     KO(3, 1, "sign"),  KO(3, 2, "dot"),   KO(3, 3, "plus"),  KO(3, 4, "eq"),
    KO(3, 5, "w"),     KO(3, 6, "s"),     KO(3, 7, "x"),
    KO(4, 0, "hyp"),   KO(4, 1, "sin"),   KO(4, 2, "cos"),   KO(4, 3, "tan"),   KO(4, 5, "e"),
    KO(4, 6, "d"),     KO(4, 7, "c"),
    KO(5, 0, "hex"),   KO(5, 1, "deg"),   KO(5, 2, "ln"),    KO(5, 3, "log"),   KO(5, 5, "r"),
    KO(5, 6, "f"),     KO(5, 7, "v"),
    KO(6, 0, "exp"),   KO(6, 1, "pow"),   KO(6, 2, "sqrt"),  KO(6, 3, "sq"),    KO(6, 5, "t"),
    KO(6, 6, "g"),     KO(6, 7, "b"),
    IA(0, 1, "cce"),   IA(0, 2, "stat"),  IA(0, 3, "fse"),   IA(0, 4, "down"),  IA(0, 5, "y"),
    IA(0, 6, "h"),     IA(0, 7, "n"),
    IA(1, 2, "rpar"),  IA(1, 3, "recip"), IA(1, 4, "up"),    IA(1, 5, "u"),     IA(1, 6, "j"),
    IA(1, 7, "m"),
    IA(2, 3, "lpar"),  IA(2, 4, "left"),  IA(2, 5, "i"),     IA(2, 6, "k"),     IA(2, 7, "spc"),
    IA(3, 4, "right"), IA(3, 5, "o"),     IA(3, 6, "l"),     IA(3, 7, "enter"),
    IA(4, 5, "p"),     IA(4, 6, "comma"), IA(4, 7, "basic"),
    IA(5, 7, "cal"),
};

#undef KO
#undef IA

} // namespace

const std::vector<Keyboard1403::Key>& Keyboard1403::keys() { return kKeys; }

std::vector<std::string> Keyboard1403::names() {
    std::vector<std::string> out;
    for (const Key& k : kKeys) out.emplace_back(k.name);
    out.emplace_back(kBrk);
    return out;
}

bool Keyboard1403::press(std::string_view name, bool down) {
    if (name == kBrk) {
        brk_ = down;
        return true;
    }
    for (std::size_t i = 0; i < kKeys.size(); ++i)
        if (name == kKeys[i].name) {
            if (down) held_.insert(i);
            else held_.erase(i);
            return true;
        }
    return false;
}

std::uint8_t Keyboard1403::senseIa(std::uint8_t iaDriven, std::uint8_t koDriven) const {
    std::uint8_t v = iaDriven;
    auto join = [&](std::uint8_t a, std::uint8_t b) {
        if (iaDriven & (1u << a)) v = static_cast<std::uint8_t>(v | (1u << b));
        if (iaDriven & (1u << b)) v = static_cast<std::uint8_t>(v | (1u << a));
    };
    for (std::size_t i : held_) {
        const Key& k = kKeys[i];
        if (k.strobeIsKo) {
            if (koDriven & (1u << k.strobe)) v = static_cast<std::uint8_t>(v | (1u << k.sense));
        } else {
            join(k.strobe, k.sense);
        }
    }
    if (powerOff_) join(6, 7);   // OFF: IA7-IA8
    return v;
}

} // namespace c1403
