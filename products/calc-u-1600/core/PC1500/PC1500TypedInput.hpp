#pragma once
#include <cctype>
#include <cstdint>
#include <string>

#include "../SharpShiftedSymbols.hpp"
#include "PC1500Keyboard.hpp"

// ── Typed-text helpers shared by every scripted PC-1500 input path ───────
//
// the typing engine's PC-1500 profile (app/SharpTyping) turns a host
// character into a PC-1500 keystroke. Machine-free, so the app layer can
// resolve keys without a machine class.

/// Maps a host character to the PC-1500 key that types it. `needsShift`
/// is set when SHIFT must be tapped first (SHIFT is a one-shot latch on
/// this hardware): a-z (a physical PC-1500 has one keycap per letter and
/// SHIFT selects lowercase -- NOT the persistent SML toggle) and the
/// shared "second legend" punctuation (SharpShiftedSymbols.hpp). "^", Pi
/// and the square-root glyph are deliberately unmapped. Returns false for
/// a character with no key.
inline bool pc1500ResolveTypedChar(char c, std::string* baseKey, bool* needsShift) {
    if (c >= 'a' && c <= 'z') {
        *baseKey = std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        *needsShift = true;
        return true;
    }
    if (sharpShiftedSymbolBaseKey(c, baseKey)) {
        *needsShift = true;
        return true;
    }
    *needsShift = false;
    if (c == ' ') {
        *baseKey = "space";
    } else {
        *baseKey = std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    }
    return PC1500Keyboard::keyFromName(*baseKey) != PC1500Keyboard::Key::Unknown;
}
