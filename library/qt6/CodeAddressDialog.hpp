#pragma once
#include <QDialog>

#include "opening/ProgramLoader.hpp"
#include "sessions/Messages.hpp"

class QDialogButtonBox;
class QLabel;
class QLineEdit;

// The start address of machine code without a header (a program file
// opened by Load Program… or another way, ProgramLoading). What it says and whether an address
// holds come from the session's `code-plan` (opening/ProgramPart over the
// product's loader), asked again with each change of the text; Load is
// enabled only while the plan holds. `args` are the file's ({bytes, file?});
// `plan` is the first plan, without an address.
namespace calcu::qt6 {

class SessionHost;

class CodeAddressDialog : public QDialog {
    Q_OBJECT
public:
    CodeAddressDialog(QWidget* parent, SessionHost& host, sessions::Value args, const opening::CodePlanReply& plan);

    // The address as the user typed it.
    QString address() const;

private:
    void refresh();

    SessionHost& host_;
    sessions::Value args_;
    QLineEdit* addressField_ = nullptr;
    QLabel* hint_ = nullptr;
    QDialogButtonBox* buttons_ = nullptr;
};

} // namespace calcu::qt6
