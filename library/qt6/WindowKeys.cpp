#include "qt6/WindowKeys.hpp"

#include "qt6/SessionHost.hpp"
#include "typing/TypingTopics.hpp"

#include <QApplication>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QRect>
#include <QWidget>
#include <utility>

namespace calcu::qt6 {

// The app-wide filter is only installed while a tap is armed (at most
// kShiftTapMaxMs), not for the window's life: it sees every event of every
// object, just to catch a Shift-click.
class WindowKeys::ClickWatch : public QObject {
public:
    explicit ClickWatch(WindowKeys& keys) : keys_(keys) {}

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::MouseButtonPress) keys_.disarmShiftTap();
        return QObject::eventFilter(watched, event);
    }

private:
    WindowKeys& keys_;
};

WindowKeys::WindowKeys(QWidget& window, SessionHost& host, std::function<void(const std::string& key)> flash)
    : window_(window), host_(host), flash_(std::move(flash)), clickWatch_(std::make_unique<ClickWatch>(*this)) {
    window_.setFocusPolicy(Qt::StrongFocus);
    window_.setAttribute(Qt::WA_InputMethodEnabled);
    focusChanged_ = QObject::connect(qApp, &QApplication::focusChanged, &window_, [this] { releaseHeld(); });
}

WindowKeys::~WindowKeys() {
    QObject::disconnect(focusChanged_);
    disarmShiftTap();
}

bool WindowKeys::press(QKeyEvent& event) {
    if (event.isAutoRepeat()) {
        event.accept();
        return true;
    }
    // A Shift press arms the tap; any other key (letters, Cmd/Ctrl/Alt,
    // Shift+Delete, ...) means Shift is being used as a modifier.
    if (event.key() == Qt::Key_Shift) {
        armShiftTap();
        return false;
    }
    disarmShiftTap();
    // The host key as Qt reports it; the product's keyboard map in the
    // session decides what it types. A bare modifier (the Cmd of a second
    // Cmd-V, Cmd-Tab) is no key: it does not stop a paste.
    const auto down = keys_.press(event);
    if (!down) return false;
    host_.hostKeyDown(*down);
    if (commandModifier(event.modifiers())) return false;   // a shortcut no action claimed
    event.accept();
    return true;
}

bool WindowKeys::release(QKeyEvent& event) {
    if (!event.isAutoRepeat() && event.key() == Qt::Key_Shift) {
        const bool tapped = shiftTapArmed_ && shiftTapClock_.elapsed() <= kShiftTapMaxMs;
        disarmShiftTap();
        if (tapped) {
            const auto key = sessions::Value::object({{"key", std::string(kShiftKey)}, {"pointer", 0}});
            host_.send(typing::kScreenKeyDown, key);
            host_.send(typing::kScreenKeyUp, key);
            if (flash_) flash_(kShiftKey);   // too short for the held keys to show
            event.accept();
            return true;
        }
    }
    if (event.isAutoRepeat()) {
        event.accept();
        return true;
    }
    const auto up = keys_.release(event);
    if (!up) return false;
    host_.hostKeyUp(*up);
    event.accept();
    return true;
}

void WindowKeys::inputMethod(QInputMethodEvent& event) {
    disarmShiftTap();
    if (!event.commitString().isEmpty()) host_.hostText(event.commitString().toStdString());
    event.accept();
}

std::optional<QVariant> WindowKeys::inputMethodQuery(Qt::InputMethodQuery query, const QWidget* lcd) const {
    switch (query) {
    case Qt::ImEnabled:
        return true;
    case Qt::ImHints:
        return static_cast<int>(Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase);
    case Qt::ImCursorRectangle:
        if (lcd) return QRect(lcd->mapTo(&window_, QPoint(0, 0)), lcd->size());
        return QRect();
    default:
        return std::nullopt;
    }
}

void WindowKeys::changed(const QEvent& event) {
    if (event.type() == QEvent::ActivationChange && !window_.isActiveWindow()) releaseHeld();
}

void WindowKeys::releaseHeld() {
    host_.focusLost();
    keys_.clear();
    disarmShiftTap();
}

void WindowKeys::armShiftTap() {
    if (!shiftTapArmed_) qApp->installEventFilter(clickWatch_.get());
    shiftTapArmed_ = true;
    shiftTapClock_.start();
}

void WindowKeys::disarmShiftTap() {
    if (!shiftTapArmed_) return;
    shiftTapArmed_ = false;
    qApp->removeEventFilter(clickWatch_.get());
}

} // namespace calcu::qt6
