#include "CueCardDrawing.hpp"
#include "CueCardFont.hpp"
#include "CueCardMarkup.hpp"
#include "KeyboardLayout.hpp"
#include <algorithm>
#include <cmath>

namespace cu59 {

namespace {

using Item = CueCardDrawItem;
using Kind = CueCardDrawItem::Kind;
using Markup = CueCardMarkup;

// All as parts of the font size the piece stands in.
constexpr double kAscent = 0.70;          // of a capital letter
constexpr double kScript = 0.66;          // a sub- or superscript's size
constexpr double kSubDrop = 0.16;
constexpr double kSuperRise = 0.34;
constexpr double kSuperRiseStacked = 0.47;   // above a subscript, clear of its dots
constexpr double kSmall = 0.68;
constexpr double kSmallRise = 0.05;
constexpr double kStroke = 0.075;
constexpr double kOverlineGap = 0.10;
constexpr double kKeyText = 0.86;
constexpr double kKeyMinText = 2.08;      // the widest key name (WRT): all keys have the same box
constexpr double kKeyPad = 0.08;
constexpr double kKeyMargin = 0.07;
constexpr double kKeyTop = 0.84, kKeyBottom = 0.18;
constexpr double kStack = 0.60;

// Of a text too wide for its cell.
constexpr double kMinCondense = 0.80;
constexpr double kMinShrink = 0.40;

/// A piece of text laid out from its own (0, 0) on the baseline.
struct Box {
    double width = 0, ascent = 0;
    std::vector<Item> items;
};

void moveInto(Box& out, Box in, double dx, double dy) {
    for (Item& i : in.items) {
        i.x += dx;
        i.y += dy;
        for (CueCardPoint& p : i.points) p = {p.x + dx, p.y + dy};
        out.items.push_back(std::move(i));
    }
    out.ascent = std::max(out.ascent, in.ascent - dy);
}

void addLine(Box& out, std::vector<CueCardPoint> points, double width, bool closed = false) {
    Item i;
    i.kind = Kind::Line;
    i.points = std::move(points);
    i.width = width;
    i.closed = closed;
    out.items.push_back(std::move(i));
}

double plainWidth(std::string_view text, double size) {
    double w = 0;
    for (std::size_t i = 0; i < text.size();) w += cueCardCharWidth(nextCodepoint(text, i));
    return w * size;
}

Box layOut(const std::vector<Markup>& nodes, double size);

Box layOut(const Markup& n, double size) {
    Box b;
    switch (n.kind) {
    case Markup::Kind::Text: {
        Item i;
        i.text = n.text;
        i.size = size;
        b.width = plainWidth(n.text, size);
        b.ascent = kAscent * size;
        b.items.push_back(std::move(i));
        break;
    }
    case Markup::Kind::Scripts: {   // first: below, second: above
        Box sub = layOut(n.first, size * kScript), super = layOut(n.second, size * kScript);
        b.width = std::max(sub.width, super.width);
        moveInto(b, std::move(sub), 0, size * kSubDrop);
        moveInto(b, std::move(super), 0, -size * (n.first.empty() ? kSuperRise : kSuperRiseStacked));
        break;
    }
    case Markup::Kind::Small: {
        Box in = layOut(n.first, size * kSmall);
        b.width = in.width;
        moveInto(b, std::move(in), 0, -size * kSmallRise);
        break;
    }
    case Markup::Kind::Key: {
        Box in = layOut(n.first, size * kKeyText);
        const double left = size * kKeyMargin, text = std::max(in.width, size * kKeyMinText);
        const double right = left + text + 2 * size * kKeyPad;
        b.width = right + left;
        moveInto(b, std::move(in), (b.width - in.width) / 2, -size * 0.03);
        addLine(b, {{left, -size * kKeyTop}, {right, -size * kKeyTop}, {right, size * kKeyBottom}, {left, size * kKeyBottom}},
                size * kStroke, true);
        b.ascent = size * kKeyTop;
        break;
    }
    case Markup::Kind::Bar: {
        Box in = layOut(n.first, size);
        const double y = -(in.ascent + size * kOverlineGap);
        b.width = in.width;
        moveInto(b, std::move(in), 0, 0);
        addLine(b, {{size * 0.02, y}, {b.width - size * 0.02, y}}, size * kStroke);
        b.ascent = -y + size * kStroke;
        break;
    }
    case Markup::Kind::Angl: {
        Box in = layOut(n.first, size);
        const double y = -(in.ascent + size * kOverlineGap), x = in.width + size * 0.03;
        b.width = in.width + size * 0.16;
        moveInto(b, std::move(in), 0, 0);
        addLine(b, {{0, y}, {x, y}, {x, size * 0.10}}, size * kStroke);
        b.ascent = -y + size * kStroke;
        break;
    }
    case Markup::Kind::Root: {   // first: the index, second: the radicand
        Box index = layOut(n.first, size * 0.55), in = layOut(n.second, size);
        const double x = index.width * 0.75, tick = size * 0.42, y = -(in.ascent + size * 0.13);
        b.width = x + tick + in.width + size * 0.05;
        moveInto(b, std::move(index), 0, -size * 0.42);
        addLine(b, {{x, -size * 0.30}, {x + tick * 0.30, -size * 0.38}, {x + tick * 0.58, size * 0.06}, {x + tick * 0.95, y}, {b.width - size * 0.02, y}},
                size * kStroke);
        moveInto(b, std::move(in), x + tick, 0);
        b.ascent = -y + size * kStroke;
        break;
    }
    case Markup::Kind::Stack: {   // first: above, second: below
        Box top = layOut(n.first, size * kStack), low = layOut(n.second, size * kStack);
        b.width = std::max(top.width, low.width) + size * 0.08;
        moveInto(b, std::move(top), (b.width - top.width) / 2, -size * 0.42);
        moveInto(b, std::move(low), (b.width - low.width) / 2, size * 0.10);
        break;
    }
    }
    return b;
}

Box layOut(const std::vector<Markup>& nodes, double size) {
    Box b;
    for (const Markup& n : nodes) {
        Box in = layOut(n, size);
        const double w = in.width;
        moveInto(b, std::move(in), b.width, 0);
        b.width += w;
    }
    return b;
}

double rightEdge(const Item& i) {
    if (i.kind == Kind::Text) return i.x + plainWidth(i.text, i.size);
    double r = 0;
    for (const CueCardPoint& p : i.points) r = std::max(r, p.x);
    return r;
}

/// Cut to `limit`, with "…" at the end.
void elide(Box& b, double limit, double size) {
    const double dots = plainWidth("…", size), room = limit - dots;
    std::vector<Item> kept;
    double end = 0;
    for (Item& i : b.items) {
        if (rightEdge(i) > room) {
            if (i.kind != Kind::Text || i.x >= room) continue;
            std::size_t cut = 0;
            for (std::size_t at = 0; at < i.text.size();) {
                nextCodepoint(i.text, at);
                if (i.x + plainWidth(std::string_view(i.text).substr(0, at), i.size) > room) break;
                cut = at;
            }
            if (cut == 0) continue;
            i.text.resize(cut);
        }
        end = std::max(end, rightEdge(i));
        kept.push_back(std::move(i));
    }
    Item d;
    d.text = "…";
    d.size = size;
    d.x = end;
    kept.push_back(std::move(d));
    b.items = std::move(kept);
    b.width = end + dots;
}

class Drawing {
public:
    explicit Drawing(uint32_t ink) : m_ink(ink) {}
    std::vector<Item> items;

    /// One line of text in a frame around its centre: too wide, it is
    /// condensed, then made smaller, then cut. Its width on the card.
    double text(const std::string& s, double size, TextAlign align, double cx, double cy, double width) {
        if (s.empty() || width <= 0) return 0;
        Box b = layOut(parseCueCardMarkup(s), size);
        if (b.width > width / (kMinCondense * kMinShrink)) elide(b, width / (kMinCondense * kMinShrink), size);
        const double over = b.width > 0 ? width / b.width : 1;
        const double scaleX = std::clamp(over, kMinCondense, 1.0);
        const double shrink = std::min(1.0, over / scaleX);
        const double sx = scaleX * shrink, w = b.width * sx;
        const double x = align == TextAlign::Left ? cx - width / 2 : align == TextAlign::Right ? cx + width / 2 - w : cx - w / 2;
        const double y = cy + size * shrink * kAscent / 2;
        for (Item& i : b.items) {
            i.color = m_ink;
            i.x = x + i.x * sx;
            i.y = y + i.y * shrink;
            i.size *= shrink;
            i.scaleX = scaleX;
            i.width *= shrink;
            for (CueCardPoint& p : i.points) p = {x + p.x * sx, y + p.y * shrink};
            items.push_back(std::move(i));
        }
        return w;
    }
    void rect(double x, double y, double w, double h, uint32_t color, double alpha = 1, double radiusLeft = 0, double radiusRight = 0) {
        Item i;
        i.kind = Kind::Rect;
        i.x = x, i.y = y, i.w = w, i.h = h;
        i.color = color;
        i.alpha = alpha;
        i.radiusLeft = radiusLeft, i.radiusRight = radiusRight;
        items.push_back(std::move(i));
    }
    void frame(double x, double y, double w, double h, double width) {
        Item i;
        i.kind = Kind::Line;
        i.points = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
        i.closed = true;
        i.width = width;
        i.color = m_ink;
        items.push_back(std::move(i));
    }
    void badge(const std::optional<int>& bank, const CueCardFrame& f, double size) {
        if (!bank) return;
        const uint32_t ink = std::exchange(m_ink, 0x000000);
        text(std::to_string(*bank), size, TextAlign::Center, f.cx, f.cy, f.width);
        m_ink = ink;
    }

private:
    uint32_t m_ink;
};

} // namespace

double cueCardTextWidth(std::string_view text, double size) { return layOut(parseCueCardMarkup(text), size).width; }

std::vector<CueCardDrawItem> cueCardDrawing(const CueCardContent& card, double w, double h, std::optional<int> litCorner) {
    const CueCardLayout& L = cueCardLayout(card.template_);
    const CueCardGeometry g = cueCardGeometry(card.template_, w, h);
    Drawing d(cueCardInk(card));

    if (L.hasId) {
        const double id = d.text(card.id, g.titleFontSize, TextAlign::Right, g.gridCenter, g.titleY, g.gridWidth);
        const double room = g.gridWidth - (id > 0 ? id + g.titleFontSize * 0.5 : 0);
        d.text(card.title, g.titleFontSize, TextAlign::Left, g.gridLeft + room / 2, g.titleY, room);
    } else {
        d.text(card.title, g.titleFontSize, TextAlign::Center, w / 2, g.titleY, g.titleWidth);
    }
    if (card.template_ == CueCardTemplate::MagnetCard) {
        d.badge(card.bankLeft, g.bankLeft, g.bankFontSize);
        d.badge(card.bankRight, g.bankRight, g.bankFontSize);
    }

    auto gridRow = [&](int row, double y) {
        const std::vector<LabelSpan> spans = labelSpans(card, row);
        if (L.drawsDividers)   // in an empty row too, as printed
            for (int i : dividersBetween(spans))
                d.rect(cueCardDividerX(L, i, w) - g.dividerWidth / 2, y - g.dividerHeight / 2, g.dividerWidth, g.dividerHeight,
                       kCueCardDividerColor);
        for (const LabelSpan& s : spans) {
            const CueCardFrame f = cueCardSpanFrame(L, s, y, w);
            d.text(s.label, g.gridFontSize, TextAlign::Center, f.cx, f.cy, f.width - w * 0.014);
        }
    };
    auto rowText = [&](const std::string& s, TextAlign align, const CueCardFrame& f) {
        if (s.empty()) return;
        d.text(s, g.gridFontSize, align, f.cx, f.cy, f.width);
        if (card.style == CardButtonStyle::Button) {
            const double line = g.gridFontSize * 1.2;
            d.frame(f.cx - f.width / 2 - g.buttonPadX, f.cy - line / 2 - g.buttonPadY, f.width + 2 * g.buttonPadX,
                    line + 2 * g.buttonPadY, 1);
        }
    };
    // Each row: its text, or its labels.
    if (!card.row1.empty()) rowText(card.row1, card.row1Align, {g.gridCenter, g.gridY0, g.gridWidth, 0});
    else gridRow(0, g.gridY0);
    if (!card.row2R.empty()) {
        rowText(card.row2, card.row2Align, g.row2Left);
        rowText(card.row2R, card.row2RAlign, g.row2Right);
    } else if (!card.row2.empty()) {
        rowText(card.row2, card.row2Align, {g.gridCenter, g.gridY1, g.gridWidth, 0});
    } else {
        gridRow(1, g.gridY1);
    }

    d.rect(0, 0, w, g.washHeight, kCueCardWashColor, kCueCardWashAlpha);

    if (litCorner) {   // above the wash: the corner, the art's arrow and the bank again
        const CardCornerGeometry c = cardCornerGeometry(*litCorner, w, h);
        d.rect(c.x, c.y, c.width, c.height, kCardCornerLitRGB, 1, *litCorner == 0 ? c.radius : 0, *litCorner == 0 ? 0 : c.radius);
        CueCardDrawItem arrow;
        arrow.kind = Kind::Polygon;
        for (const CardCornerPoint& p : c.arrow) arrow.points.push_back({p.x, p.y});
        d.items.push_back(std::move(arrow));
        if (*litCorner == 0) d.badge(card.bankLeft, g.bankLeft, g.bankFontSize);
        else d.badge(card.bankRight, g.bankRight, g.bankFontSize);
    }
    return std::move(d.items);
}

} // namespace cu59
