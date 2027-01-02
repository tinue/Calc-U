#include "CueCardRenderer.hpp"
#include "ChromeStyle.hpp"
#include "CueCardDrawing.hpp"
#include "CueCardFont.hpp"
#include <QFont>
#include <QFontDatabase>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPolygonF>

namespace CueCardRenderer {

namespace {

const QPixmap& artwork(cu59::CueCardTemplate t) {
    static QHash<int, QPixmap> cache;
    int key = static_cast<int>(t);
    if (!cache.contains(key)) cache.insert(key, QPixmap(QStringLiteral(":/img/%1.png").arg(cu59::toString(t))));
    return cache[key];
}

// Drawn scaled: a QFont has whole pixel sizes only.
constexpr int kFontPixels = 100;

void drawText(QPainter& p, const cu59::CueCardDrawItem& i, const QColor& color) {
    p.save();
    p.translate(i.x, i.y);
    p.scale(i.size / kFontPixels * i.scaleX, i.size / kFontPixels);
    p.setFont(cardFont());
    p.setPen(color);
    p.drawText(QPointF(0, 0), QString::fromStdString(i.text));
    p.restore();
}

/// A rectangle whose upper corners may be rounded.
QPainterPath rectPath(const cu59::CueCardDrawItem& i) {
    const QRectF r(i.x, i.y, i.w, i.h);
    const double l = i.radiusLeft, t = i.radiusRight;
    QPainterPath path;
    path.moveTo(r.left(), r.bottom());
    path.lineTo(r.left(), r.top() + l);
    if (l > 0) path.arcTo(QRectF(r.left(), r.top(), 2 * l, 2 * l), 180, -90);
    path.lineTo(r.right() - t, r.top());
    if (t > 0) path.arcTo(QRectF(r.right() - 2 * t, r.top(), 2 * t, 2 * t), 90, -90);
    path.lineTo(r.right(), r.bottom());
    path.closeSubpath();
    return path;
}

} // namespace

const QFont& cardFont() {
    static const QFont font = [] {
        if (QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/CalcU59Card-Bold.ttf")) < 0)
            qWarning("cue card: the bundled font does not load");
        QFont f(QString::fromLatin1(cu59::kCueCardFontFamily));
        f.setBold(true);
        f.setPixelSize(kFontPixels);
        f.setHintingPreference(QFont::PreferNoHinting);
        return f;
    }();
    return font;
}

void paint(QPainter& p, const QRectF& rect, const cu59::CueCardContent& card, std::optional<int> litCorner) {
    p.save();
    p.setClipRect(rect);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawPixmap(rect, artwork(card.template_), QRectF());
    p.translate(rect.topLeft());

    using Kind = cu59::CueCardDrawItem::Kind;
    for (const cu59::CueCardDrawItem& i : cu59::cueCardDrawing(card, rect.width(), rect.height(), litCorner)) {
        const QColor color = ChromeStyle::fromRgb(i.color, i.alpha);
        QPolygonF points;
        for (const cu59::CueCardPoint& pt : i.points) points << QPointF(pt.x, pt.y);
        switch (i.kind) {
        case Kind::Text: drawText(p, i, color); break;
        case Kind::Line:
            p.setPen(QPen(color, i.width, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
            p.setBrush(Qt::NoBrush);
            if (i.closed) p.drawPolygon(points);
            else p.drawPolyline(points);
            break;
        case Kind::Rect: p.fillPath(rectPath(i), color); break;
        case Kind::Polygon:
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            p.drawPolygon(points);
            break;
        }
    }
    p.restore();
}

} // namespace CueCardRenderer
