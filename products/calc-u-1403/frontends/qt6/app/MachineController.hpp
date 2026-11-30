#pragma once
#include <QObject>
#include <memory>

#include "AppPart1403.hpp"
#include "qt6/ProductHost.hpp"
#include "qt6/SessionHost.hpp"
#include "sessions/AppSession.hpp"

// ── MachineController: the product's glue around the session host ─────────
//
// Makes Calc-U-1403's app session (make1403Session on the ROM lookup of the
// bundled folder, the settings and places of AppPaths::folders(), the
// shell's SettingsPart) and the Qt6 component set's SessionHost over it
// (calcu::qt6::ProductHost), which hosts it on the GUI thread (the 60 Hz
// timer, the listener, the host services, harness attach). The shell and
// the window draw from the host and send to it.
class MachineController : public QObject {
    Q_OBJECT
public:
    explicit MachineController(QObject* parent = nullptr);
    ~MachineController() override;

    calcu::qt6::SessionHost& host() { return m_session->host(); }
    c1403::AppPart1403& app() { return m_session->part(); }
    calcu::sessions::AppSession& session() { return m_session->session(); }

    // The start: the host's timer, then `start`. A missing ROM file gives
    // the topic roms-missing; the shell shows it.
    void start() { m_session->start(); }

private:
    std::unique_ptr<calcu::qt6::ProductHost<c1403::AppPart1403>> m_session;
};
