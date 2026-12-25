#pragma once
#include <utility>
#include <vector>

#include "Machine/Models1403.hpp"
#include "harness/DisplayText.hpp"

namespace c1403 {

// The displays' glyphs, one font per FontSpec of the models, from the ROMs'
// character generators (displayFont in Product1403). A font stays empty
// without its ROM.
struct DisplayFont1403 {
    std::vector<std::pair<const FontSpec*, calcu::harness::GlyphFont>> fonts;
    // The model's; for another one's the first model's.
    const calcu::harness::GlyphFont& of(const calcu::machine::ModelId& m) const {
        const Model1403* model = modelOf(m.value);
        for (const auto& [spec, font] : fonts)
            if (model && spec == model->font) return font;
        static const calcu::harness::GlyphFont kNone;
        return fonts.empty() ? kNone : fonts.front().second;
    }
};

} // namespace c1403
