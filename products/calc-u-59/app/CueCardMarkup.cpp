#include "CueCardMarkup.hpp"
#include "CueCard.hpp"
#include <optional>
#include <utility>

namespace cu59 {

namespace {

using Kind = CueCardMarkup::Kind;

/// The letter a small raised (true) or lowered character stands for.
std::optional<std::pair<char, bool>> scriptLetter(char32_t c) {
    switch (c) {
    case 0x00B9: return {{'1', true}};
    case 0x00B2: return {{'2', true}};
    case 0x00B3: return {{'3', true}};
    case 0x2070: return {{'0', true}};
    case 0x207A: return {{'+', true}};
    case 0x207B: return {{'-', true}};
    case 0x207F: return {{'n', true}};
    case 0x1D40: return {{'T', true}};
    case 0x02E3: return {{'x', true}};
    case 0x02B8: return {{'y', true}};
    case 0x1DBB: return {{'z', true}};
    case 0x208A: return {{'+', false}};
    case 0x208B: return {{'-', false}};
    case 0x1D62: return {{'i', false}};
    case 0x2C7C: return {{'j', false}};
    case 0x2090: return {{'a', false}};
    case 0x2091: return {{'e', false}};
    case 0x2092: return {{'o', false}};
    case 0x2093: return {{'x', false}};
    case 0x1D67: return {{'y', false}};   // a gamma, which stood for the y UTF-8 has not
    case 0x2099: return {{'n', false}};
    case 0x2098: return {{'m', false}};
    case 0x2096: return {{'k', false}};
    default: break;
    }
    if (c >= 0x2074 && c <= 0x2079) return {{static_cast<char>('4' + (c - 0x2074)), true}};
    if (c >= 0x2080 && c <= 0x2089) return {{static_cast<char>('0' + (c - 0x2080)), false}};
    return std::nullopt;
}

struct Command { std::string_view name; Kind kind; int groups; };
constexpr Command kCommands[] = {
    {"\\key", Kind::Key, 1},   {"\\small", Kind::Small, 1}, {"\\bar", Kind::Bar, 1},
    {"\\angl", Kind::Angl, 1}, {"\\root", Kind::Root, 2},   {"\\stack", Kind::Stack, 2},
};

class Parser {
public:
    explicit Parser(std::string_view s) : m_s(s) {}
    std::vector<CueCardMarkup> run() {
        while (m_at < m_s.size()) {
            if (script() || command()) continue;
            std::size_t next = m_at;
            const char32_t c = nextCodepoint(m_s, next);
            if (const auto l = scriptLetter(c)) {
                addScript(l->second, {CueCardMarkup{Kind::Text, std::string(1, l->first), {}, {}}});
            } else if (c == 0x0232 || c == 0x0233) {   // Ȳ, ȳ in one character
                flush();
                m_out.push_back({Kind::Bar, {}, {CueCardMarkup{Kind::Text, c == 0x0232 ? "Y" : "y", {}, {}}}, {}});
            } else if ((c == 0x0305 || c == 0x0304) && m_lastChar < m_text.size()) {
                CueCardMarkup under{Kind::Text, m_text.substr(m_lastChar), {}, {}};
                m_text.resize(m_lastChar);
                flush();
                m_out.push_back({Kind::Bar, {}, {std::move(under)}, {}});
            } else {
                m_lastChar = m_text.size();
                m_text += m_s.substr(m_at, next - m_at);
            }
            m_at = next;
        }
        flush();
        return std::move(m_out);
    }

private:
    /// The `{…}` at `at`, which moves behind it.
    std::optional<std::string_view> group(std::size_t& at) const {
        if (at >= m_s.size() || m_s[at] != '{') return std::nullopt;
        int depth = 0;
        for (std::size_t i = at; i < m_s.size(); ++i) {
            if (m_s[i] == '{') ++depth;
            if (m_s[i] == '}' && --depth == 0) {
                const auto in = m_s.substr(at + 1, i - at - 1);
                at = i + 1;
                return in;
            }
        }
        return std::nullopt;
    }
    bool script() {
        if (m_s[m_at] != '_' && m_s[m_at] != '^') return false;
        std::size_t at = m_at + 1;
        const auto in = group(at);
        if (!in) return false;
        addScript(m_s[m_at] == '^', parseCueCardMarkup(*in));
        m_at = at;
        return true;
    }
    bool command() {
        for (const Command& c : kCommands) {
            if (m_s.substr(m_at, c.name.size()) != c.name) continue;
            std::size_t at = m_at + c.name.size();
            const auto first = group(at);
            const auto second = first && c.groups == 2 ? group(at) : std::nullopt;
            if (!first || (c.groups == 2 && !second)) return false;
            flush();
            m_out.push_back({c.kind, {}, parseCueCardMarkup(*first), second ? parseCueCardMarkup(*second) : std::vector<CueCardMarkup>{}});
            m_at = at;
            return true;
        }
        return false;
    }
    // Scripts that follow each other belong together: a_{i}_{j}^{-1}.
    void addScript(bool above, std::vector<CueCardMarkup> in) {
        flush();
        if (m_out.empty() || m_out.back().kind != Kind::Scripts) m_out.push_back({Kind::Scripts, {}, {}, {}});
        auto& to = above ? m_out.back().second : m_out.back().first;
        for (CueCardMarkup& n : in) {
            if (n.kind == Kind::Text && !to.empty() && to.back().kind == Kind::Text) to.back().text += n.text;
            else to.push_back(std::move(n));
        }
    }
    void flush() {
        if (!m_text.empty()) m_out.push_back({Kind::Text, std::exchange(m_text, {}), {}, {}});
        m_lastChar = 0;
    }

    std::string_view m_s;
    std::size_t m_at = 0;
    std::string m_text;
    std::size_t m_lastChar = 0;   // where the last character of m_text begins
    std::vector<CueCardMarkup> m_out;
};

/// A script as UTF-8 has it, else as it is.
std::string plainScript(char sign, const std::string& s) {
    std::string out;
    for (const char c : s) {
        const std::string token = std::string(1, sign) + "{" + c + "}", small = expandMathTokens(token);
        if (small == token) return s;
        out += small;
    }
    return out;
}

std::string plain(const std::vector<CueCardMarkup>& nodes) {
    std::string out;
    for (const CueCardMarkup& n : nodes) {
        const std::string a = plain(n.first), b = plain(n.second);
        switch (n.kind) {
        case Kind::Text: out += n.text; break;
        case Kind::Scripts: out += plainScript('_', a) + plainScript('^', b); break;
        case Kind::Bar: out += a + "\u0305"; break;
        case Kind::Root: out += plainScript('^', a) + "√" + b; break;
        case Kind::Stack: out += a + "," + b; break;
        case Kind::Small:
        case Kind::Key:
        case Kind::Angl: out += a; break;
        }
    }
    return out;
}

} // namespace

char32_t nextCodepoint(std::string_view text, std::size_t& at) {
    const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
    const unsigned char c = byte(at);
    const std::size_t n = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
    char32_t cp = n == 1 ? c : c & (0xFF >> (n + 1));
    std::size_t i = 1;
    for (; i < n && at + i < text.size() && (byte(at + i) & 0xC0) == 0x80; ++i) cp = (cp << 6) | (byte(at + i) & 0x3F);
    at += i;
    return cp;
}

std::vector<CueCardMarkup> parseCueCardMarkup(std::string_view text) { return Parser(text).run(); }

std::string cueCardPlainText(std::string_view text) { return plain(parseCueCardMarkup(text)); }

} // namespace cu59
