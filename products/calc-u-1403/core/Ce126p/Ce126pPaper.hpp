#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "paper/PaperOutput.hpp"

// The CE-126P's paper: its description, the printer's own 256 codes (the
// 5 × 7 bitmaps and the character each stands for, generated from
// PC-1403-Ref Shared/data/ce126p-charset.csv by tools/gen_ce126p_font.py)
// and where a line's dots go.
//
// Geometry, measured on a 600 dpi scan of a print (PC-1403-Ref
// Shared/CE-126P.md, Hardware): dots 0.2766 mm across, 0.348 mm down; a
// position is 7 dot columns, the character's 5 first; 24 positions; a line
// 3.99 mm down the roll; the roll 57.4 mm wide, the first dot column's
// centre 6.29 mm from its left edge. The paper's unit is 0.01 mm.

namespace ce126ppaper {

using calcu::paper::Coord;

inline constexpr int kPositions = 24;
// In the paper's Coord (ten-thousandths of 0.01 mm).
inline constexpr Coord kDotAcross = 276'600;
inline constexpr Coord kDotDown = 348'000;
inline constexpr Coord kCell = 7 * kDotAcross;
inline constexpr Coord kLine = 3'990'000;
inline constexpr Coord kPaperWidth = 57'400'000;
inline constexpr Coord kFirstDot = 6'290'000;   // the first dot column's centre
// The print area: the 24 positions' 168 dot columns.
inline constexpr Coord kMargin = kFirstDot - kDotAcross / 2;
inline constexpr Coord kWidth = kPositions * kCell;

struct Glyph {
    std::array<std::uint8_t, 5> columns;   // bit 0 the top row
    const char* text;                      // UTF-8; "" for 0D, 0E, 0F
};
// By printer code.
extern const Glyph kGlyphs[256];

// The unit 1/100 mm, the 57.4 mm roll with the 24 positions as measured,
// dots 0.25 mm across, one darkness, pictures at 600 dpi, a text layer.
const calcu::paper::PaperDescription& description();

// The dots of a line of printer codes whose top is at `top`.
std::vector<calcu::paper::Dot> lineDots(const std::vector<std::uint8_t>& codes, Coord top);
// Its text: each code's character, the blanks at its end dropped.
std::string lineText(const std::vector<std::uint8_t>& codes);

} // namespace ce126ppaper
