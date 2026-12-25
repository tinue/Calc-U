#include "qt6/FaceplateView.hpp"
#include "qt6/ChromeStyle.hpp"

#include <QPainter>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QTimer>
#include <algorithm>
#include <utility>

namespace calcu::qt6 {

namespace {
constexpr int kFlashMs = 150;   // long enough to see, short as a tap
QRect toQRect(const shell::PaneRect& r) { return QRect(r.x, r.y, r.w, r.h); }
} // namespace

FaceplateView::FaceplateView(const shell::Chrome& chrome, QWidget* parent) : QWidget(parent), chrome_(chrome) {}

void FaceplateView::setFaceplate(const shell::FaceplateLayout& layout, const QString& art) {
    if (art_ == art && layout_ == &layout) return;
    art_ = art;
    artPixmap_.load(art);
    layout_ = &layout;
    overlays_.clear();
    const QString folder = art.left(art.lastIndexOf(QLatin1Char('/')) + 1);
    for (std::size_t i = 0; i < layout.switchCount; ++i) {
        const shell::FaceplateSwitch& s = layout.switches[i];
        auto& pictures = overlays_.emplace_back();
        for (std::size_t p = 0; p < s.positionCount; ++p)
            if (s.positions[p].overlay)
                pictures.emplace(s.positions[p].position, QPixmap(folder + QString::fromUtf8(s.positions[p].overlay)));
    }
    positions_.assign(layout.switchCount, {});
    compose();
    held_.clear();
    flashed_.clear();
    pressX_ = pressY_ = -1;
    updateGeometry();
    relayout();
    update();
}

// The overlays go onto the art at its own size, so the art is scaled once
// as a whole and an overlay's edge cannot show.
void FaceplateView::compose() {
    std::vector<std::pair<std::size_t, const QPixmap*>> shown;
    for (std::size_t i = 0; layout_ && i < positions_.size(); ++i)
        if (const auto at = overlays_[i].find(positions_[i]); at != overlays_[i].end() && !at->second.isNull())
            shown.emplace_back(i, &at->second);
    if (shown.empty()) {
        pixmap_ = artPixmap_;
        return;
    }
    pixmap_ = artPixmap_.copy();
    QPainter painter(&pixmap_);
    for (const auto& [i, overlay] : shown)
        painter.drawPixmap(QPointF(layout_->switches[i].x, layout_->switches[i].y), *overlay);
}

void FaceplateView::setSwitch(const std::string& name, const std::string& position) {
    if (!layout_) return;
    bool changed = false;
    for (std::size_t i = 0; i < positions_.size(); ++i)
        if (name == layout_->switches[i].name && positions_[i] != position) {
            positions_[i] = position;
            changed = true;
        }
    if (!changed) return;
    compose();
    update();
}

bool FaceplateView::overlayShown(const std::string& name) const {
    for (std::size_t i = 0; layout_ && i < positions_.size(); ++i)
        if (name == layout_->switches[i].name) return shell::overlayAt(layout_->switches[i], positions_[i]) != nullptr;
    return false;
}

QPoint FaceplateView::switchCentre(const QString& name) const {
    for (std::size_t i = 0; layout_ && i < fitted_.switches.size(); ++i)
        if (name.toStdString() == layout_->switches[i].name) return toQRect(fitted_.switches[i]).center();
    return QPoint(-1, -1);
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
    if (layout_ && shell::switchAt(*layout_, artX, artY) >= 0) return true;
    pressX_ = artX;
    pressY_ = artY;
    return false;
}

void FaceplateView::mousePressEvent(QMouseEvent* event) {
    const double s = scale();
    const QPointF at = (event->position() - origin()) / (s > 0 ? s : 1.0);
    const int i = layout_ && event->button() == Qt::LeftButton ? shell::switchAt(*layout_, at.x(), at.y()) : -1;
    if (i < 0) {
        QWidget::mousePressEvent(event);
        return;
    }
    emit switchPressed(QString::fromUtf8(layout_->switches[static_cast<std::size_t>(i)].name));
    event->accept();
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
