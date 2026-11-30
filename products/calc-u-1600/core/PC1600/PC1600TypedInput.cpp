#include "PC1600/PC1600TypedInput.hpp"

#include "PC1600/PC1600Machine.hpp"

KeyLatches pc1600ReadLatches(PC1600Machine& machine) {
    KeyLatches l;
    l.shift = (machine.memory().peek(0xF64E) & 0x02) != 0;
    l.kbii = (machine.memory().peek(0xF3C6) & 0x80) != 0;
    return l;
}
