#include "qt6/ProgramLoading.hpp"
#include "opening/ProgramPart.hpp"
#include "qt6/CodeAddressDialog.hpp"
#include "qt6/FileOpening.hpp"
#include "qt6/Shell.hpp"
#include "sessions/Args.hpp"
#include "settings/Declaration.hpp"
#include "shell/ShellProduct.hpp"

#include <QDebug>
#include <QInputDialog>
#include <QMainWindow>
#include <QMessageBox>
#include <QStringList>
#include <utility>

namespace calcu::qt6 {

ProgramLoading::ProgramLoading(Shell& shell) : QObject(&shell), shell_(shell) {
    connect(&shell_.host(), &SessionHost::programOpened, this, &ProgramLoading::opened);
}

void ProgramLoading::choose() {
    const std::string kind = settings::family::kProgramsFolder;
    const QString filter = QString::fromStdString(shell::programFileFilter(shell_.product()));
    const QString path = shell_.choosers().file(&shell_.window(), tr("Load Program"), shell_.startFolder(kind), filter);
    if (path.isEmpty()) return;
    shell_.rememberFolder(kind, path);
    // The session tells what it is, as for a drop; a program comes back as
    // `program-opened` (opened()), a refusal as a notice.
    opening::OpenRequest request = openRequest(path, opening::Way::Dialog, {});
    request.program = true;
    shell_.host().send(opening::kOpenCommand, request.toValue());
}

sessions::Value::Object ProgramLoading::programArgs(const QString& name, const QByteArray& raw, int file) {
    sessions::Value::Object args{{"bytes", sessions::Value(sessions::Value::Bytes(raw.begin(), raw.end()))},
                                 {"name", sessions::Value(name.toStdString())}};
    if (file > 0) args.push_back({"file", sessions::Value(file)});   // 0: the only program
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

void ProgramLoading::loadBasic(const QString& name, const QByteArray& bytes, int file) {
    shell_.sendChecked(opening::kLoadBasicCommand, sessions::Value(programArgs(name, bytes, file)));
}

void ProgramLoading::loadCode(const QString& name, const QByteArray& bytes, int file,
                              const std::vector<std::string>& usage) {
    const QString title = tr("Load Machine Code");
    sessions::Value::Object args = programArgs(name, bytes, file);
    if (!usage.empty()) args.push_back({"usage", sessions::textsValue(usage)});
    // The one plan: a refusal is the warning; headerless code asks the
    // address.
    const sessions::ReplyMessage planned = shell_.host().askNow(opening::kCodePlanRequest, sessions::Value(args));
    const auto* plan = sessions::payloadAs<opening::CodePlanReply>(planned.result);
    QWidget* parent = &shell_.window();
    if (!planned.done || !plan) {
        qInfo("Load Machine Code: %s: %s", qPrintable(name), planned.reason.c_str());
        QMessageBox::warning(parent, title, QString::fromStdString(planned.reason));
        return;
    }
    if (plan->needsAddress) {
        CodeAddressDialog dialog(parent, shell_.host(), sessions::Value(args), *plan);
        if (dialog.exec() != QDialog::Accepted) return;
        args.push_back({"address", sessions::Value(dialog.address().toStdString())});
    } else if (!plan->refusal.empty()) {
        qInfo("Load Machine Code: %s: %s", qPrintable(name), plan->refusal.c_str());
        QMessageBox::warning(parent, title, name + QStringLiteral(": ") + QString::fromStdString(plan->refusal));
        return;
    }
    // Code whose file names where to start is started (`run`), and the
    // machine is the user's again as soon as its CALL is typed (`wait`:
    // false), whatever the code does; what was loaded and how to start it
    // is in the INSPECTOR (the session's `inspector-text`).
    args.push_back({"run", sessions::Value(true)});
    args.push_back({"wait", sessions::Value(false)});
    shell_.host().send(opening::kLoadCodeCommand, sessions::Value(std::move(args)),
                       [parent, title, name](const sessions::ReplyMessage& r) {
                           if (r.done) return;
                           qInfo("Load Machine Code: %s: %s", qPrintable(name), r.reason.c_str());
                           QMessageBox::warning(parent, title, QString::fromStdString(r.reason));
                       });
}

void ProgramLoading::opened(const QString& name, const QByteArray& bytes, const QString& kind,
                            const std::vector<std::string>& usage) {
    if (flow_) {
        qInfo().noquote() << "Open: a program load is asking already;" << name << "is not opened.";
        return;
    }
    flow_ = true;
    const std::string codeKind(opening::programKindName(opening::ProgramKind::MachineCode));
    bool code = kind.toStdString() == codeKind;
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
        const auto n = static_cast<std::size_t>(*file - 1);
        if (n < k->tapePrograms.size()) code = k->tapePrograms[n] == codeKind;
    }
    // The choice is made: the flow does not ask the kind again.
    if (code) loadCode(name, bytes, *file, usage);
    else loadBasic(name, bytes, *file);
    flow_ = false;
}

} // namespace calcu::qt6
