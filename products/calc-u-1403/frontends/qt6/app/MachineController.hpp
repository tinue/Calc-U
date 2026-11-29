#pragma once
#include <QObject>
#include <memory>
#include <string>

#include "AppPart1403.hpp"
#include "qt6/ProductHost.hpp"
#include "qt6/SessionHost.hpp"
#include "sessions/AppSession.hpp"
#include "typing/HostKey.hpp"

// ── MachineController: the product's glue around the session host ─────────
//
// Makes Calc-U-1403's app session (make1403Session on the ROM lookup of the
// bundled folder, the settings and places of AppPaths::folders(), the
// shell's SettingsPart) and the Qt6 component set's SessionHost over it
// (calcu::qt6::ProductHost), which hosts it on the GUI thread (the 60 Hz
// timer, the listener, the host services, harness attach). The shell draws
// from the host; this class keeps the window's keys and its reads.
class MachineController : public QObject {
    Q_OBJECT
public:
    explicit MachineController(QObject* parent = nullptr);
    ~MachineController() override;

    calcu::qt6::SessionHost& host() { return m_session->host(); }
    c1403::AppPart1403& app() { return m_session->part(); }
    const c1403::AppPart1403& app() const { return m_session->part(); }
    calcu::sessions::AppSession& session() { return m_session->session(); }

    // The start: the host's timer, then `start`. A missing ROM file gives
    // the topic roms-missing; the shell shows it.
    void start() { m_session->start(); }

    template <class P> const P* state(const calcu::sessions::TopicName& t) const {
        const calcu::sessions::PayloadPtr* p = m_session->host().topics().state(t);
        return p ? calcu::sessions::payloadAs<P>(*p) : nullptr;
    }

    // ---- Keys: the library's typing part ----
    void hostKeyDown(const calcu::typing::HostKeyEvent& e);
    void hostKeyUp(const std::string& physical);
    void hostText(const std::string& utf8);   // the input method's commit
    void focusLost();                         // every held key comes up

    // The `display` topic's output; null before the first.
    const calcu::machine::DisplayOutput* display() const;

private:
    std::unique_ptr<calcu::qt6::ProductHost<c1403::AppPart1403>> m_session;
};
