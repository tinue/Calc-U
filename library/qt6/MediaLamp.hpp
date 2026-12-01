#pragma once
#include <QObject>
#include <QTimer>
#include <string>

#include "shell/Lamp.hpp"

// A media place's lamp on the Qt6 GUI (shell::LampHold): follows the
// session's `media-activity` and keeps the lamp lit the hold's moment
// after, on the steady clock; changed(lit) tells the control that draws it.

namespace calcu::qt6 {

class SessionHost;

class MediaLamp : public QObject {
    Q_OBJECT
public:
    MediaLamp(SessionHost&, std::string place, QObject* parent = nullptr);
    bool lit() const { return lit_; }

signals:
    void changed(bool lit);

private:
    void refresh();

    SessionHost& host_;
    std::string place_;
    shell::LampHold hold_;
    QTimer off_;
    bool lit_ = false;
};

} // namespace calcu::qt6
