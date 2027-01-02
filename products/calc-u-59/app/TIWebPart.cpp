#include "TIWebPart.hpp"
#include "TIChrome.hpp"
#include "CueCardDrawing.hpp"
#include "CueCardMarkup.hpp"
#include "DebugText.hpp"
#include "KeyIds.hpp"
#include "typing/TypingTopics.hpp"
#include "SevenSegment.hpp"
#include "presets/PresetsPart.hpp"
#include "LedGeometry.hpp"
#include "TIShellProduct.hpp"
#include "KeyboardLayout.hpp"
#include "RomHeatmap.hpp"
#include "shell/ValueForms.hpp"
#include "settings/AtomicFile.hpp"
#include "sessions/Args.hpp"
#include "sessions/LibraryTopics.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace cu59 {

using namespace calcu;
using sessions::CommandOutcome;
using sessions::Done;
using sessions::Refused;
using sessions::ReplyMessage;
using sessions::SessionContext;
using sessions::StartOperation;
using sessions::Value;
namespace fs = std::filesystem;
using sessions::bytesArg;
using sessions::flagArg;
using sessions::realArg;
using sessions::textArg;

namespace {

std::string hexColor(uint32_t rgb) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "#%06x", rgb & 0xFFFFFFu);
    return buf;
}
Value rect(double x, double y, double w, double h) { return Value(Value::Array{Value(x), Value(y), Value(w), Value(h)}); }

ReplyMessage answer(std::string_view kind, Value v) {
    ReplyMessage r;
    r.done = true;
    r.result = sessions::valuePayload(kind, std::move(v));
    return r;
}

// The classic LED style's shapes for a w × h digit cell: a part is {shapes,
// glow}, a shape a flat list x, y, x, y, …
Value webLedGeometry(double w, double h) {
    const LedGeometry g = ledGeometry(LedStyle::Classic, w, h);
    auto shapes = [](const std::vector<LedShape>& list) {
        Value::Array out;
        for (const LedShape& s : list) {
            Value::Array points;
            for (const LedPoint& p : s) {
                points.push_back(Value(p.x));
                points.push_back(Value(p.y));
            }
            out.push_back(Value(std::move(points)));
        }
        return Value(std::move(out));
    };
    auto part = [&](const LedPart& p) { return Value::object({{"shapes", shapes(p.shapes)}, {"glow", shapes(p.glow)}}); };
    auto rgb = [](const LedColour& c) { return Value(Value::Array{Value(c.r * 255), Value(c.g * 255), Value(c.b * 255)}); };
    Value::Array segments;
    for (const LedPart& s : g.segments) segments.push_back(part(s));
    return Value::object({{"segments", Value(std::move(segments))},
                          {"dp", part(g.decimalPoint)},
                          {"active", rgb(g.active)},
                          {"glow", rgb(g.glow)},
                          {"glowBlur", g.glowBlur},
                          {"glowOpacity", g.glowOpacity},
                          {"background", rgb(kLedBackground)}});
}

// What the PWA shows in a window of this size (layout="auto"), as the iOS
// app does. A browser can't see a fold, so a half-open foldable counts as
// its whole window.
// The debug tabs' headers (app/DebugText's debugHeader): {calculator, cpu,
// narrowBelow}, each {title, narrowTitle, buttons: [{id, label, narrowLabel,
// colour: "#rrggbb"}]}.
Value webDebugHeaders() {
    auto one = [](bool cpu) {
        const DebugHeader h = debugHeader(cpu);
        Value::Array buttons;
        for (const auto& b : h.buttons) {
            char colour[8];
            std::snprintf(colour, sizeof colour, "#%06x", static_cast<unsigned>(b.colour));
            buttons.push_back(Value::object({{"id", b.id}, {"label", b.label}, {"narrowLabel", b.narrowLabel}, {"colour", std::string(colour)}}));
        }
        return Value::object({{"title", h.title}, {"narrowTitle", h.narrowTitle}, {"buttons", Value(std::move(buttons))}});
    };
    return Value::object({{"calculator", one(false)}, {"cpu", one(true)}, {"narrowBelow", kDebugHeaderNarrowBelow}});
}

} // namespace

TIWebPart::TIWebPart() = default;

TIWebPart::~TIWebPart() = default;

void TIWebPart::bind(TIAppPart& app) { m_app = &app; }

calcu::shell::ModelSetup TIWebPart::shellSetup(const Value& a) {
    const ShellFrontend f = textArg(a, "layout") == "portrait" ? ShellFrontend::WebPortrait : ShellFrontend::WebWide;
    calcu::shell::ModelSetup setup;
    setup.product = shellProduct(textArg(a, "version"), textArg(a, "build"));
    setup.spec = settingsSpec(f, calcu::shell::about(setup.product).version);
    return setup;
}

void TIWebPart::attach(sessions::SessionSetup& s) {
    // TIAppPart's topics (declared before: the part is behind it), drawn in the page's form.
    m_calcIndicator = &s.stateTopic(topics::kCalcIndicator);
    m_cueCard = &s.stateTopic(topics::kCueCard);
    m_display = &s.stateTopic(topics::kWebDisplay);
    m_cue = &s.stateTopic(topics::kWebCueCard);
    m_font = &s.stateTopic(topics::kWebDebugFont);

    auto cmd = [&s](const char* name, std::function<CommandOutcome(const Value&, SessionContext&)> f) {
        s.command(sessions::CommandName{name}, std::move(f));
    };
    auto done = [](auto&& f) {
        return [f](const Value& a, SessionContext&) -> CommandOutcome {
            f(a);
            return Done{};
        };
    };

    // The start is the library's `start {model, preset}` (the model by its
    // name, the preset as a bundle path `examples:<path>`): the page sends it.

    // The page's own key grid (the portrait layout's buttons) and the host
    // keys are the library's typing commands (screen-key-down/-up,
    // host-key-down/-up), which the page sends itself.
    // The sizes the page draws at.
    cmd("c59.web.cue-card-size", done([this](const Value& a) {
        m_cardW = realArg(a, "width");
        m_cardH = realArg(a, "height");
        m_cueDirty = true;
    }));
    cmd("c59.web.debug-width", done([this](const Value& a) {
        m_debugFont = debugPanelFontSize(realArg(a, "width"));
        m_debugFontDirty = true;
    }));

    auto req = [&s](const char* name, std::function<ReplyMessage(const Value&)> f) {
        s.request(sessions::RequestName{name}, [f = std::move(f)](const Value& a, SessionContext&) { return f(a); });
    };
    // The product's data for the page (its help address, the uploads'
    // accept list) and the chrome (TIChrome); the page adds its acts.
    req("c59.shell-product", [](const Value& a) {
        const calcu::shell::ShellProduct p = shellProduct(textArg(a, "version"), textArg(a, "build"));
        return answer("c59.shell-product", Value::object({{"product", calcu::shell::toValue(p)},
                                                          {"chrome", calcu::shell::toValue(tiChrome())}}));
    });
    // The faceplate of a model: the hit map (base image pixels), the
    // card area and the canvas (faceplateMapValue), and what the page draws
    // with: each key's own rectangle by key ID (the pressed key, the key
    // buttons) and the card's two corners (fractions of the card).
    req("c59.faceplate-map", [](const Value& a) {
        Value v = faceplateMapValue(calcu::machine::ModelId{textArg(a, "model")});
        Value::Array keys;
        for (int row = 0; row < 9; ++row)
            for (int col = 0; col < 5; ++col) {
                const auto id = keyIdAt(matrixCode(row, col));
                if (!id) continue;
                const NRect& k = kKeyRects[row][col];
                keys.push_back(Value::object({{"name", id->value},
                                              {"x", k.x * kCanvasWidth},
                                              {"y", (kKeyboardYStart + k.y * kKeyboardYScale) * kCanvasHeight},
                                              {"w", k.w * kCanvasWidth},
                                              {"h", k.h * kKeyboardYScale * kCanvasHeight}}));
            }
        Value::Array corners;
        for (int side : {0, 1}) {
            const NRect r = cardCornerRect(side);
            corners.push_back(rect(r.x, r.y, r.w, r.h));
        }
        Value::Object o = *v.members();
        o.push_back({"keyRects", Value(std::move(keys))});
        o.push_back({"cardCorners", Value(std::move(corners))});
        return answer("c59.faceplate-map", Value(std::move(o)));
    });
    // The ROM heatmap's grid and colours (the debug panel's CPU tab).
    req("c59.heatmap-grid", [](const Value&) {
        Value::Array colors;   // [r, g, b] per heat step
        for (int i = 0; i < 6; ++i)
            colors.push_back(Value(Value::Array{Value(kHeatColors[i].r), Value(kHeatColors[i].g), Value(kHeatColors[i].b)}));
        return answer("c59.heatmap-grid", Value::object({{"cols", kHeatmapCols}, {"rows", kHeatmapRows}, {"colors", Value(std::move(colors))}}));
    });
    req("c59.led-geometry", [](const Value& a) { return answer("c59.led-geometry", webLedGeometry(realArg(a, "w"), realArg(a, "h"))); });
    req("c59.debug-headers", [](const Value&) { return answer("c59.debug-headers", webDebugHeaders()); });
}

void TIWebPart::afterCall(SessionContext&, calcu::pacing::WallTime) { drain(); }

// The page's forms of the product topics whose value changed since they were
// last drawn (and the cue card when the page's card size changed).
void TIWebPart::drain() {
    if (!m_app || !m_calcIndicator) return;
    auto set = [](sessions::StateTopic* t, std::string_view kind, Value v) { t->set(sessions::valuePayload(kind, std::move(v))); };
    auto changed = [](const sessions::StateTopic& source, sessions::PayloadPtr& drawn) {
        const sessions::PayloadPtr& now = source.current();
        if (!now || (drawn && drawn->equals(*now))) return false;
        drawn = now;
        return true;
    };

    if (changed(*m_calcIndicator, m_calcIndicatorDrawn)) {
        // Per cell (0 = rightmost) its segment mask, brightness and decimal
        // point (0–1), flat: [segments, level, dp] × 12, as float32 bytes.
        const auto& led = *sessions::payloadAs<TICalcIndicatorState>(m_calcIndicatorDrawn);
        const LedFrame& d = led.led;
        float cells[36];
        for (int i = 0; i < 12; ++i) {
            const LedCell cell = ledCell(i, d.segments[i], d.digitLevel[i], led.calcIndicatorOpacity);
            cells[i * 3] = cell.segments;
            cells[i * 3 + 1] = static_cast<float>(cell.opacity);
            cells[i * 3 + 2] = d.dpLevel[i] / 255.0f;
        }
        Value::Bytes raw(sizeof cells);
        std::memcpy(raw.data(), cells, sizeof cells);
        set(m_display, "c59.web.display", Value(std::move(raw)));
    }
    if (changed(*m_cueCard, m_cueDrawn) || (m_cueDirty && m_cueDrawn)) {   // the lit corner too
        m_cueDirty = false;
        set(m_cue, "c59.web.cue-card", cueCard(*sessions::payloadAs<TICueCardState>(m_cueDrawn)));
    }
    if (m_debugFontDirty) {
        m_debugFontDirty = false;
        set(m_font, "c59.web.debug-font", Value(m_debugFont));
    }
}

// ── Cue card: the drawing of app/CueCardDrawing for m_cardW × m_cardH ────────
Value TIWebPart::cueCard(const TICueCardState& state) const {
    const auto& card = state.card;
    if (!card || m_cardW <= 0) return Value();
    const double w = m_cardW, h = m_cardH;
    using Kind = CueCardDrawItem::Kind;
    Value::Array items;
    for (const CueCardDrawItem& i : cueCardDrawing(*card, w, h, state.litCorner)) {
        Value::Array points;
        for (const CueCardPoint& p : i.points) {
            points.emplace_back(p.x);
            points.emplace_back(p.y);
        }
        const std::string color = hexColor(i.color);
        switch (i.kind) {
        case Kind::Text:
            items.push_back(Value::object({{"kind", "text"}, {"text", i.text}, {"x", i.x}, {"y", i.y}, {"size", i.size},
                                           {"scale-x", i.scaleX}, {"color", color}}));
            break;
        case Kind::Line:
            items.push_back(Value::object({{"kind", "line"}, {"points", Value(std::move(points))}, {"closed", i.closed},
                                           {"width", i.width}, {"color", color}}));
            break;
        case Kind::Rect:
            items.push_back(Value::object({{"kind", "rect"}, {"rect", rect(i.x, i.y, i.w, i.h)},
                                           {"radii", rect(i.radiusLeft, i.radiusRight, 0, 0)}, {"color", color}, {"alpha", i.alpha}}));
            break;
        case Kind::Polygon:
            items.push_back(Value::object({{"kind", "polygon"}, {"points", Value(std::move(points))}, {"color", color}}));
            break;
        }
    }
    // Plain text of the card, for assistive technology and tests.
    std::string label = cueCardPlainText(card->title);
    for (const auto& l : card->labels)
        if (!l.empty() && l != kCueCardInvisibleMarker) label += " " + cueCardPlainText(l);
    for (const auto* s : {&card->row1, &card->row2, &card->row2R})
        if (!s->empty()) label += " " + cueCardPlainText(*s);
    return Value::object({{"template", std::string(toString(card->template_))},
                          {"width", w},
                          {"height", h},
                          {"items", Value(std::move(items))},
                          {"label", label},
                          {"picks-program", state.picksProgram()}});
}

} // namespace cu59
