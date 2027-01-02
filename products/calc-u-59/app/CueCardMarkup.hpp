#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// The markup of a cue card's texts (docs/formats/cue-card.md §4), read into
// the pieces app/CueCardDrawing lays out.

namespace cu59 {

struct CueCardMarkup {
    enum class Kind {
        Text,      ///< `text`
        Scripts,   ///< `first` as subscript, `second` as superscript, one above the other
        Small,     ///< `first`
        Key,       ///< `first` in a key's box
        Bar,       ///< `first` under a line
        Angl,      ///< `first` under an actuarial angle
        Root,      ///< the root with index `first` of `second`
        Stack,     ///< `first` above `second`
    };
    Kind kind = Kind::Text;
    std::string text;
    std::vector<CueCardMarkup> first, second;
};

/// UTF-8's small raised and lowered characters become scripts and a combining
/// overline a bar, so that they look as the markup does. A command without
/// its `{…}` is text.
std::vector<CueCardMarkup> parseCueCardMarkup(std::string_view text);

/// The text without markup, scripts as UTF-8 has them, for a log, a label
/// for assistive technology or a name.
std::string cueCardPlainText(std::string_view text);

/// The codepoint at `at`, which moves behind it.
char32_t nextCodepoint(std::string_view text, std::size_t& at);

} // namespace cu59
