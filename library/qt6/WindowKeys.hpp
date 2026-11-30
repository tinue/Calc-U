#pragma once
#include "qt6/HostKeys.hpp"
#include <QElapsedTimer>
#include <QMetaObject>
#include <QVariant>
#include <Qt>
#include <functional>
#include <memory>
#include <optional>
#include <string>

class QEvent;
class QInputMethodEvent;
class QKeyEvent;
class QWidget;

// A main window's host keyboard (every Sharp: Calc-U-1600, Calc-U-1403):
// the window takes the keys and the input method's text itself and hands
// them on as the session's host-key-down, host-key-up and host-text
// (HostKeys). The window calls these from its own event handlers. Every
// held key comes up (focus-lost) when the window stops being the active
// window or the focus moves to another widget (a combo box, a dialog),
// where its release would land.
//
// The SHIFT tap: a host Shift pressed and released on its own within
// kShiftTapMaxMs is one press of the machine's SHIFT key (kShiftKey), as on
// the Web page (library/web/components/ShellClient.jsx). Shift with another
// key, a click or an input method's text is Shift as a modifier. A held
// Shift is no key of its own: it only changes the keys typed with it. The
// tap is measured in wall time, here in the frontend; the engine holds the
// press its minimum.

namespace calcu::qt6 {

class SessionHost;

class WindowKeys {
public:
    static constexpr const char* kShiftKey = "shift";   // the machine key a SHIFT tap presses
    static constexpr qint64 kShiftTapMaxMs = 400;        // the longest host-Shift press still a tap

    // The window takes the focus and takes part in input-method composition,
    // or dead keys never compose: a composed character comes as
    // inputMethod()'s commit string. `flash`: the faceplate draws the key
    // pressed for a moment (a SHIFT tap is too short for the held keys).
    WindowKeys(QWidget& window, SessionHost& host, std::function<void(const std::string& key)> flash);
    // Before the window goes: ~QWidget clears the focus and so emits
    // focusChanged.
    ~WindowKeys();
    WindowKeys(const WindowKeys&) = delete;
    WindowKeys& operator=(const WindowKeys&) = delete;

    // True: the event is taken (accepted). False: the window's base class
    // gets it too (QWidget::keyPressEvent): a bare modifier, a key the
    // press did not record, a shortcut no action claimed. An auto-repeat is
    // taken and dropped: a key held is held, not repeated. A bare Shift's
    // press is not taken (it arms the SHIFT tap); its release is taken when
    // it is the tap.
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
    // Every held key comes up, and the SHIFT tap with them (the Shift
    // release may land elsewhere).
    void releaseHeld();

private:
    class ClickWatch;
    QWidget& window_;
    SessionHost& host_;
    std::function<void(const std::string&)> flash_;
    HostKeys keys_;
    QMetaObject::Connection focusChanged_;
    // The SHIFT tap, armed by a bare Shift's press at shiftTapClock_'s start.
    bool shiftTapArmed_ = false;
    QElapsedTimer shiftTapClock_;
    std::unique_ptr<ClickWatch> clickWatch_;   // a click while armed is a Shift-click
    void armShiftTap();
    void disarmShiftTap();
};

} // namespace calcu::qt6
