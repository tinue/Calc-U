#include "presets/HostValues.hpp"

#include <vector>

namespace calcu::presets {

namespace {

enum class Field { Year, Month, Day, Hour, Minute, Second };

// A piece of the text: literal, or a placeholder with its width (0: as is).
struct Piece {
    std::string literal;
    std::optional<Field> field;
    int width = 0;
};

std::string_view trimmed(std::string_view s) {
    while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
    while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
    return s;
}

std::optional<Field> fieldNamed(std::string_view n) {
    if (n == "year") return Field::Year;
    if (n == "month") return Field::Month;
    if (n == "day") return Field::Day;
    if (n == "hour") return Field::Hour;
    if (n == "minute") return Field::Minute;
    if (n == "second") return Field::Second;
    return std::nullopt;
}

// The pieces of `text`, or the first mistake.
std::optional<std::string> split(std::string_view text, std::vector<Piece>* out) {
    std::string literal;
    for (std::size_t i = 0; i < text.size();) {
        if (text.compare(i, 2, "{{") != 0) {
            literal += text[i++];
            continue;
        }
        const std::size_t close = text.find("}}", i + 2);
        if (close == std::string_view::npos) return "A {{ is not closed by }}.";
        const std::string_view inner = text.substr(i + 2, close - i - 2);
        const std::string_view whole = text.substr(i, close + 2 - i);
        const std::size_t colon = inner.find(':');
        const std::string_view name = trimmed(inner.substr(0, colon));
        const std::optional<Field> f = fieldNamed(name);
        if (!f)
            return std::string(whole) + " is no host value; there are year, month, day, hour, minute and second.";
        int width = 0;
        if (colon != std::string_view::npos) {
            const std::string_view fmt = trimmed(inner.substr(colon + 1));
            const bool ok = fmt.size() == 2 && fmt[0] == '0' && fmt[1] >= '1' && fmt[1] <= '9';
            if (!ok) return std::string(whole) + " has no format of the form :0N (the width N, 1-9, padded with zeros).";
            width = fmt[1] - '0';
        }
        if (out) {
            out->push_back(Piece{std::move(literal), std::nullopt, 0});
            literal.clear();
            out->push_back(Piece{{}, f, width});
        }
        i = close + 2;
    }
    if (out) out->push_back(Piece{std::move(literal), std::nullopt, 0});
    return std::nullopt;
}

int valueOf(Field f, const peripherals::HostDateTime& t) {
    switch (f) {
    case Field::Year: return t.year;
    case Field::Month: return t.month;
    case Field::Day: return t.day;
    case Field::Hour: return t.hour;
    case Field::Minute: return t.minute;
    case Field::Second: return t.second;
    }
    return 0;
}

} // namespace

std::optional<std::string> hostValuesError(std::string_view text) { return split(text, nullptr); }

std::string withoutHostValues(std::string_view text) {
    std::vector<Piece> pieces;
    if (split(text, &pieces)) return std::string(text);
    std::string out;
    for (const Piece& p : pieces) out += p.literal;
    return out;
}

std::string fillHostValues(std::string_view text, const peripherals::HostDateTime& t) {
    std::vector<Piece> pieces;
    if (split(text, &pieces)) return std::string(text);
    std::string out;
    for (const Piece& p : pieces) {
        out += p.literal;
        if (!p.field) continue;
        std::string digits = std::to_string(valueOf(*p.field, t));
        if (static_cast<int>(digits.size()) < p.width) digits.insert(0, static_cast<std::size_t>(p.width) - digits.size(), '0');
        out += digits;
    }
    return out;
}

} // namespace calcu::presets
