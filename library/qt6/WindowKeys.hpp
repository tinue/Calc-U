#pragma once
#include "qt6/HostKeys.hpp"
#include <QMetaObject>
#include <QVariant>
#include <Qt>
#include <functional>
#include <optional>

class QEvent;
class QInputMethodEvent;
class QKeyEvent;
class QWidget;

// A main window's host keyboard (Calc-U-1600, Calc-U-1403): the window
// takes the keys and the input method's text itself and hands them on as
// the session's host-key-down, host-key-up and host-text (HostKeys). The
// window calls these from its own event handlers, after its product's own
// keys (Calc-U-1600's SHIFT tap). Every held key comes up (focus-lost) when
// the window stops being the active window or the focus moves to another
// widget (a combo box, a dialog), where its release would land.

namespace calcu::qt6 {

class SessionHost;

class WindowKeys {
public:
    // The window takes the focus and takes part in input-method composition,
    // or dead keys never compose: a composed character comes as
    // inputMethod()'s commit string. `released`: the product's own after the
    // held keys came up.
    WindowKeys(QWidget& window, SessionHost& host, std::function<void()> released = {});
    // Before the window goes: ~QWidget clears the focus and so emits
    // focusChanged.
    ~WindowKeys();
    WindowKeys(const WindowKeys&) = delete;
    WindowKeys& operator=(const WindowKeys&) = delete;

    // True: the event is taken (accepted). False: the window's base class
    // gets it too (QWidget::keyPressEvent): a bare modifier, a key the
    // press did not record, a shortcut no action claimed. An auto-repeat is
    // taken and dropped: a key held is held, not repeated.
    bool press(QKeyEvent& event);
    bool release(QKeyEvent& event);
    // The preedit isn't shown; the committed text goes to the session, which
    // types each character by the keyboard map (one with no key is dropped).
    void inputMethod(QInputMethodEvent& event);
    // The window's answer, none for the queries of the base class. No text
    // cursor: input-method popups go to `lcd`, where the typing shows.
    std::optional<QVariant> inputMethodQuery(Qt::InputMethodQuery query, const QWidget* lcd) const;
    // The window's changeEvent: it stopped being the active window.
    void changed(const QEvent& event);
    // Every held key comes up.
    void releaseHeld();

private:
    QWidget& window_;
    SessionHost& host_;
    std::function<void()> released_;
    HostKeys keys_;
    QMetaObject::Connection focusChanged_;
};

} // namespace calcu::qt6
