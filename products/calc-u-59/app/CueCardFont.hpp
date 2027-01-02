#pragma once

// The widths of the cue cards' font (the frontends' bundled "Calc-U 59 Card"),
// for app/CueCardDrawing. Both are written by faceplate/build_card_font.py.

namespace cu59 {

/// The font's family and PostScript name, as every frontend asks for it.
inline constexpr const char* kCueCardFontFamily = "Calc-U 59 Card";
inline constexpr const char* kCueCardFontPostScript = "CalcU59Card-Bold";

/// A character's width as a part of the font size. The font has no kerning: a
/// text is as wide as the sum. A character it lacks gets an estimate.
double cueCardCharWidth(char32_t cp);

} // namespace cu59
