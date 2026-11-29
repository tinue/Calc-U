#include "qt6/FaceplateView.hpp"
#include "qt6/ChromeStyle.hpp"

#include <QPainter>
#include <QResizeEvent>
#include <QTimer>
#include <algorithm>

namespace calcu::qt6 {

namespace {
constexpr int kFlashMs = 150;   // long enough to see, short as a tap
QRect toQRect(const shell::PaneRect& r) { return QRect(r.x, r.y, r.w, r.h); }
} // namespace

FaceplateView::FaceplateView(const shell::Chrome& chrome, QWidget* parent) : QWidget(parent), chrome_(chrome) {}

void FaceplateView::setFaceplate(const shell::FaceplateLayout& layout, const QString& art) {
    if (art_ == art && layout_ == &layout) return;
    art_ = art;
    pixmap_.load(art);
    layout_ = &layout;
    held_.clear();
    flashed_.clear();
    pressX_ = pressY_ = -1;
    updateGeometry();
    relayout();
    update();
}

void FaceplateView::setLcd(QWidget* lcd) {
    lcd_ = lcd;
    if (lcd_) lcd_->setParent(this);
    relayout();
}

void FaceplateView::setHeldKeys(std::vector<std::string> keys) {
    if (keys == held_) return;
    held_ = std::move(keys);
    update();
}

void FaceplateView::flashKey(const std::string& name) {
    flashed_.push_back(name);
    update();
    QTimer::singleShot(kFlashMs, this, [this, name] {
        const auto it = std::find(flashed_.begin(), flashed_.end(), name);
        if (it != flashed_.end()) flashed_.erase(it);
        update();
    });
}

std::vector<std::string> FaceplateView::shownKeys() const {
    std::vector<std::string> shown = held_;
    for (const std::string& k : flashed_)
        if (std::find(shown.begin(), shown.end(), k) == shown.end()) shown.push_back(k);
    return shown;
}

int FaceplateView::heightForWidth(int w) const { return layout_ ? shell::heightForWidth(*layout_, w) : w; }

QSize FaceplateView::sizeHint() const {
    const int w = 800;
    return QSize(w, heightForWidth(w));
}

double FaceplateView::scale() const {
    if (!layout_ || !fitted_.art.valid() || layout_->imageWidth <= 0) return 1.0;
    return fitted_.art.w / layout_->imageWidth;
}

double FaceplateView::artWidth() const { return fitted_.art.valid() ? fitted_.art.w : 0; }

QPointF FaceplateView::origin() const { return QPointF(fitted_.art.x, fitted_.art.y); }

QPoint FaceplateView::keyCentre(const QString& name) const {
    if (!layout_) return QPoint(-1, -1);
    const int i = shell::keyIndex(*layout_, name.toStdString());
    if (i < 0 || i >= static_cast<int>(fitted_.keys.size())) return QPoint(-1, -1);
    return toQRect(fitted_.keys[static_cast<std::size_t>(i)]).center();
}

bool FaceplateView::notePress(double artX, double artY) {
    pressX_ = artX;
    pressY_ = artY;
    return false;
}

Shell::FaceplateGeometry FaceplateView::geometry() {
    return {[this] { return scale(); }, [this] { return origin(); },
            [this](double x, double y) { return notePress(x, y); }};
}

void FaceplateView::relayout() {
    fitted_ = layout_ ? shell::fitLayout(*layout_, width(), height()) : shell::FittedLayout{};
    if (lcd_ && fitted_.art.valid()) lcd_->setGeometry(toQRect(fitted_.lcd));
    emit artChanged();
}

void FaceplateView::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    if (!pixmap_.isNull() && fitted_.art.valid()) {
        // A smooth scale of the large art: a fast one reads softer and
        // rougher, most of all at a fractional display scale (125 %, 150 %).
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawPixmap(toQRect(fitted_.art), pixmap_);
    }
    // The keys live input holds: the chrome's overlay on each one's own area.
    if (!layout_) return;
    const QColor held = chrome::qcolour(chrome_.light.named(shell::colour::kKeyPressed));
    for (const std::string& k : shownKeys()) {
        const int i = shell::heldKeyIndex(*layout_, k, pressX_, pressY_);
        if (i >= 0 && i < static_cast<int>(fitted_.keys.size()))
            painter.fillRect(toQRect(fitted_.keys[static_cast<std::size_t>(i)]), held);
    }
}

void FaceplateView::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    relayout();
}

} // namespace calcu::qt6
