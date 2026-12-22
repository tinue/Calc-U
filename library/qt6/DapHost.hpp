#pragma once
#include <QObject>
#include <QString>

#include <memory>
#include <optional>
#include <string>

class QCommandLineParser;

namespace calcu::dap {
class DapPart;
}

namespace calcu::qt6 {

class DapSocket;
class SessionHost;
class Shell;
class ShellSettingsDialog;

// A Qt app's side of the DAP server (library/dap/): its socket
// (DapSocket), the run's port (--dap), and the server's state with Disconnect
// in the Settings, over the topic `dap` and its commands: rows of the
// Settings window (shell::debugServerBox), or lines added to the section
// Debugger of a product's dialog without pages. A product without a server
// (no part) gets none of it.
class DapHost final : public QObject {
    Q_OBJECT
public:
    // `part` null: no server.
    DapHost(SessionHost& host, calcu::dap::DapPart* part, QObject* parent = nullptr);
    ~DapHost() override;

    // The session has started: the part gets its socket and listens when the
    // settings or --dap say so.
    void start();
    // Before the session ends: no message reaches the part after it.
    void stop();
    // `--dap <port>` for this run; the refusal, also a notice.
    std::optional<std::string> setRunPort(long port);
    // The option `--dap <port>` of an app with a server, for its parser.
    static void addRunPortOption(QCommandLineParser& parser);
    // The parsed `--dap <port>`, when given, for this run (Settings
    // unchanged). A refusal (a port out of range, not a number) is said in
    // the app log (which shows on standard error too) and in a notice, and
    // the server is off.
    void applyRunPortOption(const QCommandLineParser& parser);
    QString status() const;
    bool client() const;
    void disconnectClient();   // Disconnect in the Settings
    // The status line and Disconnect, added to the Debugger section of the
    // shell's dialog while it is open.
    void refreshSettings(ShellSettingsDialog& dialog);
    // Keeps the state current in `shell`'s Settings: refreshed on each
    // host call while they are open.
    void showStatusIn(Shell& shell);

private:
    void showStates(Shell& shell);
    SessionHost& m_host;
    calcu::dap::DapPart* m_part;
    std::unique_ptr<DapSocket> m_socket;
};

} // namespace calcu::qt6
