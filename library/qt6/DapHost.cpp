#include "qt6/DapHost.hpp"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPointer>
#include <QPushButton>

#include "dap/DapPart.hpp"
#include "qt6/DapSocket.hpp"
#include "qt6/SessionHost.hpp"
#include "qt6/Shell.hpp"
#include "qt6/ShellSettingsDialog.hpp"
#include "shell/HostAppLog.hpp"

namespace calcu::qt6 {

DapHost::DapHost(SessionHost& host, calcu::dap::DapPart* part, QObject* parent)
    : QObject(parent), m_host(host), m_part(part) {
    if (m_part) m_socket = std::make_unique<DapSocket>(*m_part);
}

DapHost::~DapHost() { stop(); }

void DapHost::start() {
    if (m_socket) m_part->setTransport(m_socket.get());
}

void DapHost::stop() {
    if (m_socket) m_part->setTransport(nullptr);
    m_socket.reset();
}

std::optional<std::string> DapHost::setRunPort(long port) {
    std::optional<std::string> refused;
    m_host.send(calcu::dap::kDapPortCommand, sessions::Value::object({{"port", static_cast<std::int64_t>(port)}}),
                [&refused](const sessions::ReplyMessage& r) {
                    if (!r.done) refused = r.reason;
                });
    return refused;   // the command is carried out at once
}

namespace {
const QString kDapOption = QStringLiteral("dap");
}

void DapHost::addRunPortOption(QCommandLineParser& parser) {
    parser.addOption(QCommandLineOption(
        kDapOption, QStringLiteral("Accept a debugger on 127.0.0.1:<port> for this run (Settings unchanged)."),
        QStringLiteral("port")));
}

void DapHost::applyRunPortOption(const QCommandLineParser& parser) {
    if (!parser.isSet(kDapOption)) return;
    bool number = false;
    long port = parser.value(kDapOption).toLong(&number);
    if (!number) port = -1;   // refused as out of range
    if (const std::optional<std::string> refused = setRunPort(port))
        shell::hostAppLog().warn("--dap " + std::to_string(port) + ": " + *refused);
}

void DapHost::showStatusIn(Shell& shell) {
    connect(&m_host, &SessionHost::called, this, [this, guarded = QPointer<Shell>(&shell)] {
        if (!guarded) return;
        if (!guarded->settingsShown()) return;
        if (ShellSettingsDialog* d = guarded->settingsDialog()) refreshSettings(*d);
        else showStates(*guarded);
    });
}

void DapHost::showStates(Shell& shell) {
    const auto* s = m_host.state<calcu::dap::DapStatus>(calcu::dap::kDapTopic);
    shell::SettingState state, port;
    const std::string at = s ? " on port " + std::to_string(s->port) : std::string();
    state.text = !s ? "Off" : s->client ? "VS Code connected" + at : s->listening ? "Waiting for VS Code" + at : s->status;
    state.connected = state.enabled = client();
    if (!state.enabled) state.reason = "VS Code is not connected";
    port.enabled = !client();
    if (!port.enabled) port.reason = "Disconnect first to change the port";
    shell.setSettingState("debug.status", std::move(state));
    shell.setSettingState("debug.dap-port", std::move(port));
}

QString DapHost::status() const {
    const auto* s = m_host.state<calcu::dap::DapStatus>(calcu::dap::kDapTopic);
    return s ? QString::fromStdString(s->status) : tr("Off");
}

bool DapHost::client() const {
    const auto* s = m_host.state<calcu::dap::DapStatus>(calcu::dap::kDapTopic);
    return s && s->client;
}

void DapHost::disconnectClient() { m_host.send(calcu::dap::kDapDisconnectCommand); }

void DapHost::refreshSettings(ShellSettingsDialog& dialog) {
    for (QGroupBox* box : dialog.findChildren<QGroupBox*>()) {
        auto* form = qobject_cast<QFormLayout*>(box->layout());
        if (!form || box->title() != QLatin1String("Debugger")) continue;
        auto* status = box->findChild<QLabel*>(QStringLiteral("debug-status"));
        if (!status) {
            status = new QLabel(box);
            status->setObjectName(QStringLiteral("debug-status"));
            status->setTextInteractionFlags(Qt::TextSelectableByMouse);
            form->addRow(tr("Status:"), status);
        }
        const QString text = this->status();
        if (status->text() != text) status->setText(text);
        auto* disconnect = box->findChild<QPushButton*>(QStringLiteral("debug-disconnect"));
        if (!disconnect) {
            disconnect = new QPushButton(tr("Disconnect"), box);
            disconnect->setObjectName(QStringLiteral("debug-disconnect"));
            disconnect->setToolTip(tr("Drop the attached debugger; the calculator runs on"));
            connect(disconnect, &QPushButton::clicked, this, &DapHost::disconnectClient);
            form->addRow(QString(), disconnect);
        }
        disconnect->setEnabled(client());
    }
}

} // namespace calcu::qt6
