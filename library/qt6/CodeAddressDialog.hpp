#pragma once
#include <QDialog>

#include "opening/ProgramLoader.hpp"
#include "sessions/Messages.hpp"
#include <functional>

class QDialogButtonBox;
class QLabel;
class QLineEdit;

// The start address of machine code without a header (Load Machine Code…
// and an opened file, ProgramLoading). What it says and whether an address
// holds come from the session's `code-plan` (opening/ProgramPart over the
// product's loader), asked again with each change of the text; Load is
// enabled only while the plan holds. `args` are the file's ({bytes, file?});
// `plan` is the first plan, without an address.
namespace calcu::qt6 {

class CodeAddressDialog : public QDialog {
    Q_OBJECT
public:
    using Ask = std::function<sessions::ReplyMessage(const sessions::RequestName&, sessions::Value)>;
    CodeAddressDialog(QWidget* parent, Ask ask, sessions::Value args, const opening::CodePlanReply& plan);

    // The address as the user typed it.
    QString address() const;

private:
    void refresh();

    Ask ask_;
    sessions::Value args_;
    QLineEdit* addressField_ = nullptr;
    QLabel* hint_ = nullptr;
    QDialogButtonBox* buttons_ = nullptr;
};

} // namespace calcu::qt6
