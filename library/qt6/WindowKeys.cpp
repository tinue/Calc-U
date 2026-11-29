#include "qt6/WindowKeys.hpp"

#include "qt6/SessionHost.hpp"

#include <QApplication>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QRect>
#include <QWidget>
#include <utility>

namespace calcu::qt6 {

WindowKeys::WindowKeys(QWidget& window, SessionHost& host, std::function<void()> released)
    : window_(window), host_(host), released_(std::move(released)) {
    window_.setFocusPolicy(Qt::StrongFocus);
    window_.setAttribute(Qt::WA_InputMethodEnabled);
    focusChanged_ = QObject::connect(qApp, &QApplication::focusChanged, &window_, [this] { releaseHeld(); });
}

WindowKeys::~WindowKeys() { QObject::disconnect(focusChanged_); }

bool WindowKeys::press(QKeyEvent& event) {
    if (event.isAutoRepeat()) {
        event.accept();
        return true;
    }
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
    if (released_) released_();
}

} // namespace calcu::qt6
