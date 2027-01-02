#pragma once
#include "CueCard.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// A cue card laid out for a w × h card: everything on top of the template
// artwork, as a list a frontend only paints, in this order. The texts are
// placed by the widths of the cards' own font (app/CueCardFont), so a card
// looks the same in every frontend. The markup of the texts:
// docs/formats/cue-card.md §4.

namespace cu59 {

struct CueCardPoint { double x, y; };

struct CueCardDrawItem {
    enum class Kind {
        Text,      ///< `text` from (x, y), y its baseline, at font size `size`, its width scaled by `scaleX`
        Line,      ///< a line `width` wide through `points`, `closed` or open, flat ends, mitred corners
        Rect,      ///< x, y, w, h filled; `radiusLeft` / `radiusRight` round its upper corners
        Polygon,   ///< `points` filled
    };
    Kind kind = Kind::Text;
    uint32_t color = 0;   ///< 0xRRGGBB
    double alpha = 1;
    double x = 0, y = 0, w = 0, h = 0;
    std::string text;
    double size = 0, scaleX = 1;
    double width = 0;
    bool closed = false;
    double radiusLeft = 0, radiusRight = 0;
    std::vector<CueCardPoint> points;
};

/// `litCorner`: the side of a fitted magnetic card being read; its corner is lit.
std::vector<CueCardDrawItem> cueCardDrawing(const CueCardContent& card, double width, double height,
                                            std::optional<int> litCorner = std::nullopt);

/// The width of a text with its markup at this font size.
double cueCardTextWidth(std::string_view text, double size);

} // namespace cu59
