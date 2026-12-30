#include "LedRenderer.hpp"
#include "SevenSegment.hpp"
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <algorithm>
#include <cmath>
#include <vector>

namespace LedRenderer {

namespace {

/// Three box-blur passes in each direction, each over 2r + 1 pixels: a Gaussian
/// of the standard deviation √(r² + r), on a premultiplied ARGB32 image.
void blur(QImage& img, int r) {
    const int w = img.width(), h = img.height();
    std::vector<uint32_t> tmp(static_cast<size_t>(std::max(w, h)));
    auto pass = [&](uint32_t* line, int n, int stride) {
        for (int i = 0; i < n; ++i) tmp[static_cast<size_t>(i)] = line[i * stride];
        uint32_t acc[4] = {0, 0, 0, 0};
        auto add = [&](uint32_t px, int sign) {
            for (int c = 0; c < 4; ++c) acc[c] += static_cast<uint32_t>(sign) * ((px >> (c * 8)) & 0xFF);
        };
        int window = 2 * r + 1;
        for (int i = -r; i <= r; ++i) add(tmp[static_cast<size_t>(std::clamp(i, 0, n - 1))], 1);
        for (int i = 0; i < n; ++i) {
            uint32_t out = 0;
            for (int c = 0; c < 4; ++c) out |= ((acc[c] / static_cast<uint32_t>(window)) & 0xFF) << (c * 8);
            line[i * stride] = out;
            add(tmp[static_cast<size_t>(std::clamp(i - r, 0, n - 1))], -1);
            add(tmp[static_cast<size_t>(std::clamp(i + r + 1, 0, n - 1))], 1);
        }
    };
    for (int k = 0; k < 3; ++k) {
        for (int y = 0; y < h; ++y) pass(reinterpret_cast<uint32_t*>(img.scanLine(y)), w, 1);
        auto* base = reinterpret_cast<uint32_t*>(img.bits());
        int stride = img.bytesPerLine() / 4;
        for (int x = 0; x < w; ++x) pass(base + x, h, stride);
    }
}

QColor rgba(const cu59::LedColour& c, double a) { return QColor::fromRgbF(c.r, c.g, c.b, a); }

/// What lights at one opacity (digit brightness, or the fading "C"; the
/// decimal point's own), and its glow.
struct Lit { QPainterPath path, glow; double opacity; };

void add(QPainterPath& path, const std::vector<cu59::LedShape>& shapes, double x, double y) {
    for (const auto& shape : shapes) {
        QPolygonF poly;
        for (const auto& pt : shape) poly << QPointF(x + pt.x, y + pt.y);
        path.addPolygon(poly);
        path.closeSubpath();
    }
}

} // namespace

namespace {

void render(QPainter& p, const QRectF& rect, const cu59::LedFrame& d, double calcOpacity, cu59::LedStyle style) {
    p.fillRect(rect, rgba(cu59::kLedBackground, 1));
    const double w = rect.width() / 12.0;
    const cu59::LedGeometry g = cu59::ledGeometry(style, w, rect.height());

    std::vector<Lit> lit;
    QPainterPath dark;             // unlit segments
    auto light = [&](double opacity) -> Lit& {
        Lit& l = lit.emplace_back(Lit{{}, {}, opacity});
        l.path.setFillRule(Qt::WindingFill);
        l.glow.setFillRule(Qt::WindingFill);
        return l;
    };
    for (int i = 0; i < 12; ++i) {
        const double x = rect.left() + (11 - i) * w, y = rect.top();
        const cu59::LedCell cell = cu59::ledCell(i, d.segments[i], d.digitLevel[i], calcOpacity);
        if (cell.segments) {
            Lit& l = light(cell.opacity);
            for (size_t bit = 0; bit < 7; ++bit)
                if ((cell.segments >> bit) & 1) {
                    add(l.path, g.segments[bit].shapes, x, y);
                    add(l.glow, g.segments[bit].glow, x, y);
                }
        }
        if (g.inactiveAlpha > 0)
            for (size_t bit = 0; bit < 7; ++bit)
                if (!((cell.segments >> bit) & 1)) add(dark, g.segments[bit].shapes, x, y);
        if (d.dpLevel[i] > 0) {
            Lit& l = light(d.dpLevel[i] / 255.0);
            add(l.path, g.decimalPoint.shapes, x, y);
            add(l.glow, g.decimalPoint.glow, x, y);
        }
    }

    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.fillPath(dark, rgba(g.inactive, g.inactiveAlpha));

    // Glow layers, rendered offscreen at device resolution and blurred.
    const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    auto glowLayer = [&](int boxRadius, double layerOpacity) {
        QImage img((rect.size() * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
        if (img.isNull()) return;
        img.setDevicePixelRatio(dpr);
        img.fill(Qt::transparent);
        QPainter q(&img);
        q.setRenderHint(QPainter::Antialiasing);
        q.translate(-rect.topLeft());
        for (const auto& l : lit) q.fillPath(l.glow, rgba(g.glow, l.opacity));
        q.end();
        blur(img, boxRadius);
        p.setOpacity(layerOpacity);
        p.drawImage(rect.topLeft(), img);
        p.setOpacity(1.0);
    };
    if (!lit.empty()) {
        if (style == cu59::LedStyle::Modernized) {
            // A tighter glow than the numbers say: the look of this frontend.
            auto tight = [&](double deviation) { return std::max(1, static_cast<int>(std::lround(deviation * dpr / 1.7))); };
            glowLayer(tight(g.glowBlur), g.glowOpacity);
            glowLayer(tight(g.bloomBlur), 1.0);
        } else {
            const double s = g.glowBlur * dpr;
            glowLayer(static_cast<int>(std::lround(std::sqrt(s * s + 0.25) - 0.5)), g.glowOpacity);
        }
    }
    for (const auto& l : lit) p.fillPath(l.path, rgba(g.active, l.opacity));
    p.restore();
}

/// Rendered displays by everything they depend on. The blurred glow is the
/// costly part; a static display, or a running program's C indicator cycling
/// through its opacities, comes from here.
struct CacheKey {
    cu59::LedFrame display;
    int opacityStep;   ///< C indicator opacity in 1/64 steps
    int style;
    QSize pixels;
    bool operator==(const CacheKey& o) const {
        return display == o.display && opacityStep == o.opacityStep && style == o.style && pixels == o.pixels;
    }
};

struct CacheEntry { CacheKey key; QImage image; };

std::vector<CacheEntry>& cache() {
    static std::vector<CacheEntry> entries;  // most recently used last
    return entries;
}

constexpr size_t kCacheSize = 24;

} // namespace

void paint(QPainter& p, const QRectF& rect, const cu59::LedFrame& d, double calcOpacity, cu59::LedStyle style) {
    const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    CacheKey key{d, static_cast<int>(std::lround(calcOpacity * 64)), static_cast<int>(style), (rect.size() * dpr).toSize()};
    auto& entries = cache();
    auto it = std::find_if(entries.begin(), entries.end(), [&](const CacheEntry& e) { return e.key == key; });
    if (it == entries.end()) {
        QImage img(key.pixels, QImage::Format_ARGB32_Premultiplied);
        if (img.isNull()) return;
        img.setDevicePixelRatio(dpr);
        img.fill(Qt::transparent);
        QPainter ip(&img);
        render(ip, QRectF(QPointF(0, 0), rect.size()), d, key.opacityStep / 64.0, style);
        ip.end();
        if (entries.size() >= kCacheSize) entries.erase(entries.begin());
        entries.push_back({key, std::move(img)});
    } else if (it + 1 != entries.end()) {
        std::rotate(it, it + 1, entries.end());  // most recently used last
    }
    p.drawImage(rect.topLeft(), entries.back().image);
}

} // namespace LedRenderer
