#include "qt6/ProgramLoading.hpp"
#include "opening/ProgramPart.hpp"
#include "qt6/CodeAddressDialog.hpp"
#include "qt6/Shell.hpp"
#include "settings/Declaration.hpp"
#include "shell/ShellProduct.hpp"
#include "typing/TypingTopics.hpp"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QInputDialog>
#include <QMainWindow>
#include <QMessageBox>
#include <QStringList>
#include <utility>

namespace calcu::qt6 {

ProgramLoading::ProgramLoading(Shell& shell) : QObject(&shell), shell_(shell) {
    connect(&shell_.host(), &SessionHost::programOpened, this, &ProgramLoading::opened);
}

void ProgramLoading::choose(bool code) {
    const QString title = code ? tr("Load Machine Code") : tr("Load BASIC Program");
    const std::string kind = code ? settings::family::kMachineCodeFolder : settings::family::kBasicProgramsFolder;
    const QString filter = QString::fromStdString(shell::programFileFilter(shell_.product(), code));
    const QString path = shell_.choosers().file(&shell_.window(), title, shell_.startFolder(kind), filter);
    if (path.isEmpty()) return;
    shell_.rememberFolder(kind, path);
    const auto bytes = readChosen(path, title);
    if (!bytes) return;
    if (code) loadCode(QFileInfo(path).fileName(), *bytes);
    else loadBasic(QFileInfo(path).fileName(), *bytes);
}

std::optional<QByteArray> ProgramLoading::readChosen(const QString& path, const QString& title) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning("%s cannot be read: %s", qPrintable(path), qPrintable(file.errorString()));
        QMessageBox::warning(&shell_.window(), title, tr("Could not read %1: %2").arg(path, file.errorString()));
        return std::nullopt;
    }
    return file.readAll();
}

std::optional<sessions::Value::Object> ProgramLoading::programArgs(const QString& name, const QByteArray& raw,
                                                                   const QString& title, std::optional<int> chosen) {
    sessions::Value::Object args{{"bytes", sessions::Value(sessions::Value::Bytes(raw.begin(), raw.end()))},
                                 {"name", sessions::Value(name.toStdString())}};
    if (chosen) {
        args.push_back({"file", sessions::Value(*chosen)});
        return args;
    }
    // A container of several programs asks which one.
    const sessions::ReplyMessage kind =
        shell_.host().askNow(opening::kProgramKindRequest, sessions::Value::object({{"bytes", args.front().value}}));
    const std::optional<int> file = pickProgram(title, name, sessions::payloadAs<opening::ProgramKindReply>(kind.result));
    if (!file) return std::nullopt;
    if (*file > 0) args.push_back({"file", sessions::Value(*file)});
    return args;
}

std::optional<int> ProgramLoading::pickProgram(const QString& title, const QString& name, const opening::ProgramKindReply* k) {
    if (!k || k->tapeFiles.size() <= 1) return 0;
    QStringList names;
    for (std::size_t i = 0; i < k->tapeFiles.size(); ++i)
        names << QStringLiteral("%1. %2").arg(i + 1).arg(QString::fromStdString(k->tapeFiles[i]));
    bool ok = false;
    const QString picked = QInputDialog::getItem(&shell_.window(), title,
                                                 tr("%1 holds %2 files. Load which one?").arg(name).arg(names.size()),
                                                 names, 0, false, &ok);
    if (!ok) return std::nullopt;
    return static_cast<int>(names.indexOf(picked)) + 1;
}

void ProgramLoading::loadBasic(const QString& name, const QByteArray& bytes, std::optional<int> file) {
    const QString title = tr("Load BASIC Program");
    std::optional<sessions::Value::Object> args = programArgs(name, bytes, title, file);
    if (!args) return;
    shell_.sendChecked(opening::kLoadBasicCommand, sessions::Value(std::move(*args)));
}

void ProgramLoading::loadCode(const QString& name, const QByteArray& bytes, std::optional<int> file) {
    const QString title = tr("Load Machine Code");
    std::optional<sessions::Value::Object> args = programArgs(name, bytes, title, file);
    if (!args) return;
    // The one plan: a refusal is the warning; headerless code asks the
    // address.
    const sessions::ReplyMessage planned = shell_.host().askNow(opening::kCodePlanRequest, sessions::Value(*args));
    const auto* plan = sessions::payloadAs<opening::CodePlanReply>(planned.result);
    QWidget* parent = &shell_.window();
    if (!planned.done || !plan) {
        qInfo("Load Machine Code: %s: %s", qPrintable(name), planned.reason.c_str());
        QMessageBox::warning(parent, title, QString::fromStdString(planned.reason));
        return;
    }
    if (plan->needsAddress) {
        CodeAddressDialog dialog(
            parent, [this](const sessions::RequestName& n, sessions::Value a) { return shell_.host().askNow(n, std::move(a)); },
            sessions::Value(*args), *plan);
        if (dialog.exec() != QDialog::Accepted) return;
        args->push_back({"address", sessions::Value(dialog.address().toStdString())});
    } else if (!plan->refusal.empty()) {
        qInfo("Load Machine Code: %s: %s", qPrintable(name), plan->refusal.c_str());
        QMessageBox::warning(parent, title, name + QStringLiteral(": ") + QString::fromStdString(plan->refusal));
        return;
    }
    shell_.host().send(opening::kLoadCodeCommand, sessions::Value(std::move(*args)),
                       [this, parent, title, name](const sessions::ReplyMessage& r) {
                           const auto* loaded = sessions::payloadAs<opening::CodeLoadedReply>(r.result);
                           if (!r.done || !loaded) {
                               qInfo("Load Machine Code: %s: %s", qPrintable(name), r.reason.c_str());
                               QMessageBox::warning(parent, title, QString::fromStdString(r.reason));
                               return;
                           }
                           showCodeLoaded(*loaded);
                       });
}

void ProgramLoading::showCodeLoaded(const opening::CodeLoadedReply& loaded) {
    QString html = QStringLiteral("<p>%1.</p>").arg(QString::fromStdString(loaded.summary).toHtmlEscaped());
    // The advice the loader gives, each part only where it has one.
    if (!loaded.newCommand.empty() || !loaded.newNote.empty()) {
        html += QStringLiteral("<p>%1<br>").arg(tr("Keep BASIC from overwriting it:").toHtmlEscaped());
        if (!loaded.newCommand.empty())
            html += QStringLiteral("<b><tt>%1</tt></b><br>").arg(QString::fromStdString(loaded.newCommand).toHtmlEscaped());
        html += QStringLiteral("<small>%1</small></p>").arg(QString::fromStdString(loaded.newNote).toHtmlEscaped());
    }
    if (!loaded.callCommand.empty() || !loaded.callNote.empty())
        html += QStringLiteral("<p>%1<br><b><tt>%2</tt></b><br><small>%3</small></p>")
                    .arg(tr("Start it:").toHtmlEscaped(), QString::fromStdString(loaded.callCommand).toHtmlEscaped(),
                         QString::fromStdString(loaded.callNote).toHtmlEscaped());

    QMessageBox box(QMessageBox::Information, tr("Machine Code Loaded"), html, QMessageBox::Ok, &shell_.window());
    box.setTextFormat(Qt::RichText);
    box.setTextInteractionFlags(Qt::TextSelectableByMouse);
    box.exec();

    // The proposed starting command typed, ready to run: the user presses ENTER.
    if (!loaded.callCommand.empty()) shell_.host().send(typing::kPaste, sessions::Value::object({{"text", loaded.callCommand}}));
}

void ProgramLoading::opened(const QString& name, const QByteArray& bytes, const QString& kind) {
    if (flow_) {
        qInfo().noquote() << "Open: a program load is asking already;" << name << "is not opened.";
        return;
    }
    flow_ = true;
    const std::string codeKind(opening::programKindName(opening::ProgramKind::MachineCode));
    bool code = kind.toStdString() == codeKind;
    std::optional<int> chosen;
    // A container of several programs asks which one; the program chosen
    // goes to the flow of its own kind.
    const sessions::ReplyMessage r = shell_.host().askNow(
        opening::kProgramKindRequest,
        sessions::Value::object({{"bytes", sessions::Value(sessions::Value::Bytes(bytes.begin(), bytes.end()))}}));
    const auto* k = sessions::payloadAs<opening::ProgramKindReply>(r.result);
    const std::optional<int> file = pickProgram(tr("Open"), name, k);
    if (!file) {
        flow_ = false;
        return;
    }
    if (*file > 0) {
        chosen = *file;
        const auto n = static_cast<std::size_t>(*file - 1);
        if (n < k->tapePrograms.size()) code = k->tapePrograms[n] == codeKind;
    }
    if (code) loadCode(name, bytes, chosen);
    else loadBasic(name, bytes, chosen);
    flow_ = false;
}

} // namespace calcu::qt6
