#pragma once
#include <cstdint>
#include <span>

// What a model's row (Models1403) points to beside its hardware: the display
// font in its ROM, the characters on keys of their own, the ROM code the
// debugger steps through. Plain data; the app layer makes the library's types
// of the fonts and the keys.

namespace c1403 {

// Glyphs of five bytes one after the other from `address`, for the characters
// from `first` on.
struct GlyphRun {
    std::uint16_t address;
    char32_t first;
    int count = 1;
};

// A ROM file with a character generator, its first byte seen at `base`;
// `mirrored`: byte 0 of a glyph is the rightmost column.
struct GlyphSource {
    const char* file;
    std::uint16_t base;
    bool mirrored;
    std::span<const GlyphRun> runs;
};

// A display's font: the first of its sources that is there. `left`: the
// first cell's dot column.
struct FontSpec {
    int cellWidth, cellHeight, left;
    std::span<const GlyphSource> sources;
};
extern const FontSpec kPc140xFont, kPc1360Font, kPc1350Font, kPc1261Font, kPc1475Font;

// A character a model types on keys of its own, after SHIFT where `shift`;
// `key` nullptr: it has none for it.
struct CharKey {
    char32_t c;
    const char* key;
    bool shift;
};
// The PC-1360 and the PC-1350; the PC-1421; the PC-1261.
extern const std::span<const CharKey> kPc1360CharKeys, kPc1421CharKeys, kPc1261CharKeys;

// ROM code that only passes control on, from `first` to `last`; `bank`: in
// that ROM bank (its latch value) alone, -1 in any.
struct CodeRange {
    std::uint16_t first, last;
    int bank = -1;
};
extern const std::span<const CodeRange> kPc1403FarCalls, kPc1460FarCalls, kPc1360FarCalls, kPc1475FarCalls;

} // namespace c1403
