#include "shell/DotMatrixLayout.hpp"

#include <algorithm>
#include <string_view>

namespace calcu::shell {

using sessions::Value;

namespace {

bool lit(const machine::DisplayOutput& frame, std::string_view name) {
    for (const auto& ind : frame.indicators)
        if (ind.name == name) return ind.on || ind.brightness.value_or(0.0f) > 0.0f;
    return false;
}

float brightnessOf(const machine::DisplayOutput& frame, std::string_view name) {
    for (const auto& ind : frame.indicators)
        if (ind.name == name) return ind.brightness.value_or(1.0f);
    return 1.0f;
}

using K = DotMatrixIndicator::Kind;
using S = DotMatrixIndicator::Style;
using A = DotMatrixIndicator::Align;

const char* kindName(K k) {
    switch (k) {
        case K::Join: return "join";
        case K::First: return "first";
        case K::Always: return "always";
        case K::Flag: break;
    }
    return "flag";
}

const char* styleName(S s) {
    switch (s) {
        case S::Inverted: return "inverted";
        case S::Dot: return "dot";
        case S::Bar: return "bar";
        case S::Text: break;
    }
    return "text";
}

const char* alignName(A a) {
    switch (a) {
        case A::Middle: return "middle";
        case A::Centre: return "centre";
        case A::Top: break;
    }
    return "top";
}

Value strings(const std::vector<std::string>& v) {
    Value::Array out;
    for (const auto& s : v) out.emplace_back(s);
    return Value(std::move(out));
}

} // namespace

std::vector<LitIndicator> litIndicators(const DotMatrixLayout& layout, const machine::DisplayOutput& frame) {
    std::vector<LitIndicator> out;
    for (const DotMatrixIndicator& s : layout.indicators) {
        switch (s.kind) {
            case K::Flag:
                if (!s.names.empty() && lit(frame, s.names[0]))
                    out.push_back({s.caption, &s, brightnessOf(frame, s.names[0])});
                break;
            case K::Join: {
                std::string text;
                float b = 0.0f;
                for (const auto& n : s.names)
                    if (lit(frame, n)) {
                        text += n;
                        b = std::max(b, brightnessOf(frame, n));
                    }
                if (!text.empty()) out.push_back({text, &s, b});
                break;
            }
            case K::First:
                for (const auto& n : s.names)
                    if (lit(frame, n)) {
                        out.push_back({n, &s, brightnessOf(frame, n)});
                        break;
                    }
                break;
            case K::Always:
                out.push_back({s.caption, &s, 1.0f});
                break;
        }
    }
    return out;
}

Value toValue(const DotMatrixLayout& l) {
    Value::Array indicators;
    for (const DotMatrixIndicator& s : l.indicators)
        indicators.push_back(Value::object({{"kind", kindName(s.kind)},
                                            {"names", strings(s.names)},
                                            {"caption", s.caption},
                                            {"x", s.x},
                                            {"y", s.y},
                                            {"w", s.w},
                                            {"h", s.h},
                                            {"align", alignName(s.align)},
                                            {"scale", s.scale},
                                            {"style", styleName(s.style)},
                                            {"colour", s.colour},
                                            {"fitWidth", s.fitWidth},
                                            {"fitBox", s.fitBox},
                                            {"insetX", s.insetX},
                                            {"insetY", s.insetY},
                                            {"textColour", s.textColour}}));
    const DotGrid& d = l.dots;
    return Value::object({{"width", l.width},
                          {"height", l.height},
                          {"padX", l.padX},
                          {"background", l.background},
                          {"ink", l.ink},
                          {"dots", Value::object({{"x", d.x},
                                                  {"y", d.y},
                                                  {"w", d.w},
                                                  {"h", d.h},
                                                  {"pitchX", d.pitchX},
                                                  {"pitchY", d.pitchY},
                                                  {"dotW", d.dotW},
                                                  {"dotH", d.dotH},
                                                  {"dotFill", d.dotFill},
                                                  {"cellColumns", d.cellColumns},
                                                  {"cellStride", d.cellStride}})},
                          {"fontSize", l.fontSize},
                          {"fontWeight", l.fontWeight},
                          {"indicators", Value(std::move(indicators))}});
}

} // namespace calcu::shell
