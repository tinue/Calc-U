#include "qt6/DotMatrixLcd.hpp"
#include "qt6/ChromeStyle.hpp"
#include "qt6/FixedFont.hpp"

#include <QFont>
#include <QFontMetrics>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <variant>

namespace calcu::qt6 {

namespace {

using Style = shell::DotMatrixIndicator::Style;
using Align = shell::DotMatrixIndicator::Align;

int alignFlags(Align a) {
    switch (a) {
        case Align::Middle: return Qt::AlignLeft | Qt::AlignVCenter;
        case Align::Centre: return Qt::AlignCenter;
        case Align::Top: break;
    }
    return Qt::AlignLeft | Qt::AlignTop;
}

} // namespace

DotMatrixLcd::DotMatrixLcd(const shell::Chrome& chrome, QWidget* parent) : QWidget(parent), chrome_(chrome) {
    setAutoFillBackground(false);
    setAttribute(Qt::WA_TransparentForMouseEvents);   // the faceplate's pointer
}

void DotMatrixLcd::setPanel(const shell::DotMatrixLayout& layout) {
    layout_ = &layout;
    update();
}

void DotMatrixLcd::setOutput(const machine::DisplayOutput& output) {
    output_ = output;
    update();
}

void DotMatrixLcd::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    // Antialiased fills: hard-edged dots look blocky at the LCD's small pitch.
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (!layout_) return;
    painter.fillRect(rect(), chrome::qcolour(chrome_.light.named(layout_->background)));
    if (!output_.on) return;
    const double left = layout_->padX;
    const double sx = (width() - 2 * layout_->padX) / layout_->width;
    const double sy = height() / layout_->height;
    paintIndicators(painter, left, sx, sy);
    paintDots(painter, left, sx, sy);
}

void DotMatrixLcd::paintIndicators(QPainter& painter, double left, double sx, double sy) {
    const QColor background = chrome::qcolour(chrome_.light.named(layout_->background));
    const QColor ink = chrome::qcolour(chrome_.light.named(layout_->ink));
    const double fontSize = layout_->fontSize * sy;
    for (const shell::LitIndicator& lit : shell::litIndicators(*layout_, output_)) {
        const shell::DotMatrixIndicator& s = *lit.slot;
        // Its ink blended over the glass by its brightness.
        painter.setOpacity(std::clamp(static_cast<double>(lit.brightness), 0.0, 1.0));
        const QColor colour = s.colour.empty() ? ink : chrome::qcolour(chrome_.light.named(s.colour));
        const QRectF box(left + s.x * sx, s.y * sy, s.w * sx, s.h * sy);
        if (s.style == Style::Dot) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(colour);
            painter.drawEllipse(QRectF(box.x(), box.y(), box.height(), box.height()));
            continue;
        }
        if (s.style == Style::Bar) {
            painter.fillRect(box, colour);
            continue;
        }
        QFont font = fixedFont();   // only size and weight set: cheap at 60 Hz
        font.setWeight(static_cast<QFont::Weight>(layout_->fontWeight));
        font.setPixelSize(std::max(1, static_cast<int>(fontSize * s.scale)));
        painter.setFont(font);
        const QString text = QString::fromStdString(lit.text);
        const QColor textColour = s.textColour.empty() ? background : chrome::qcolour(chrome_.light.named(s.textColour));
        if (s.fitBox) {
            // The text's ink stretched to the box less its inset; an inverted one on the box itself.
            if (s.style == Style::Inverted) painter.fillRect(box, colour);
            QPainterPath path;
            path.addText(0, 0, font, text);
            const QRectF ink = path.boundingRect();
            if (ink.width() <= 0 || ink.height() <= 0) continue;
            const QRectF to = box.adjusted(s.insetX * sx, s.insetY * sy, -s.insetX * sx, -s.insetY * sy);
            painter.save();
            painter.translate(to.topLeft());
            painter.scale(to.width() / ink.width(), to.height() / ink.height());
            painter.translate(-ink.topLeft());
            painter.fillPath(path, s.style == Style::Inverted ? textColour : colour);
            painter.restore();
            continue;
        }
        if (s.fitWidth) {
            // Scaled across the box's width, centred in it; an inverted one on the box itself.
            if (s.style == Style::Inverted) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(colour);
                painter.drawRoundedRect(box, 2, 2);
            }
            const double advance = QFontMetricsF(font).horizontalAdvance(text);
            if (advance <= 0) continue;
            painter.save();
            painter.translate(box.center().x(), box.top());
            painter.scale(box.width() / advance, 1);
            painter.setPen(s.style == Style::Inverted ? textColour : colour);
            painter.drawText(QRectF(-advance / 2, 0, advance, box.height()), Qt::AlignCenter, text);
            painter.restore();
            continue;
        }
        if (s.style == Style::Inverted) {
            // A filled rounded box in the colour, the text in the background colour.
            const QRectF textRect = QFontMetrics(font).boundingRect(text);
            const QRectF back(box.x() - 2, box.y() + (box.height() - textRect.height()) / 2 - 2, textRect.width() + 4,
                              textRect.height() + 4);
            painter.setPen(Qt::NoPen);
            painter.setBrush(colour);
            painter.drawRoundedRect(back, 2, 2);
            painter.setPen(textColour);
        } else {
            painter.setPen(colour);
        }
        painter.drawText(box, alignFlags(s.align), text);
    }
    painter.setOpacity(1.0);
}

void DotMatrixLcd::paintDots(QPainter& painter, double left, double sx, double sy) {
    const auto* frame = std::get_if<machine::DotMatrixFrame>(&output_.frame);
    if (!frame || frame->width <= 0 || frame->height <= 0) return;
    const shell::DotGrid& g = layout_->dots;
    const bool cells = g.cellColumns > 0 && g.cellStride >= g.cellColumns;
    // The pitch cell of frame column `col`, character gaps counted.
    const auto cellColumn = [&](int col) {
        return cells ? col / g.cellColumns * g.cellStride + col % g.cellColumns : col;
    };
    const double areaX = left + g.x * sx, areaY = g.y * sy;
    const double pitchX = g.pitchX > 0 ? g.pitchX * sx : g.w * sx / (cellColumn(frame->width - 1) + 1);
    const double pitchY = g.pitchY > 0 ? g.pitchY * sy : g.h * sy / frame->height;
    const bool sized = g.dotW > 0 && g.dotH > 0;
    const double dotW = sized ? g.dotW * sx : std::min(pitchX, pitchY) * g.dotFill;
    const double dotH = sized ? g.dotH * sy : dotW;

    const QColor ink = chrome::qcolour(chrome_.light.named(layout_->ink));
    const bool light = frame->brightness.size() == frame->dots.size();
    painter.setPen(Qt::NoPen);
    painter.setBrush(ink);
    for (int row = 0; row < frame->height; ++row) {
        for (int col = 0; col < frame->width; ++col) {
            const std::size_t at = static_cast<std::size_t>(row) * frame->width + col;
            if (light ? frame->brightness[at] <= 0.0f : !frame->dots[at]) continue;
            if (light) {
                // The ink's alpha times the dot's brightness, over the glass.
                QColor c = ink;
                c.setAlphaF(ink.alphaF() * std::clamp(static_cast<double>(frame->brightness[at]), 0.0, 1.0));
                painter.setBrush(c);
            }
            const double cx = areaX + (cellColumn(col) + 0.5) * pitchX;
            const double cy = areaY + (row + 0.5) * pitchY;
            painter.drawRect(QRectF(cx - dotW / 2, cy - dotH / 2, dotW, dotH));
        }
    }
}

} // namespace calcu::qt6
