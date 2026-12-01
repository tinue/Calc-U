#include "Ce126p/Ce126pPaper.hpp"

namespace ce126ppaper {

const Glyph kGlyphs[256] = {
#include "Ce126p/Ce126pFont.inc"
};

const calcu::paper::PaperDescription& description() {
    static const calcu::paper::PaperDescription d = [] {
        calcu::paper::PaperDescription p;
        p.unit = calcu::paper::Millimetres{1, 100};
        p.width = kPaperWidth;
        p.printableLeft = kMargin;
        p.printableWidth = kWidth;
        p.form = calcu::paper::MarkForm::Dots;
        p.dotDiameter = calcu::paper::units(25);
        p.darknessGreys = {255, 40};   // darkness 1: the thermal paper's dark grey
        p.pictureDotsPerInch = 600;
        p.textLayer = true;
        return p;
    }();
    return d;
}

std::vector<calcu::paper::Dot> lineDots(const std::vector<std::uint8_t>& codes, Coord top) {
    std::vector<calcu::paper::Dot> out;
    for (std::size_t i = 0; i < codes.size(); ++i) {
        const Glyph& g = kGlyphs[codes[i]];
        for (int c = 0; c < 5; ++c)
            for (int r = 0; r < 7; ++r)
                if (g.columns[static_cast<std::size_t>(c)] & (1u << r)) {
                    // The dot's centre: the character's 5 columns first in the position's 7.
                    const Coord x = kFirstDot + static_cast<Coord>(i) * kCell + c * kDotAcross;
                    const Coord y = top + r * kDotDown + kDotDown / 2;
                    out.push_back(calcu::paper::Dot{{x, y}, 1});
                }
    }
    return out;
}

std::string lineText(const std::vector<std::uint8_t>& codes) {
    std::string out;
    for (std::uint8_t code : codes) out += kGlyphs[code].text;
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

} // namespace ce126ppaper
