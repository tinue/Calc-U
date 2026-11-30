#include "qt6/CodeAddressDialog.hpp"

#include "opening/ProgramPart.hpp"
#include "qt6/SessionHost.hpp"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

namespace calcu::qt6 {

CodeAddressDialog::CodeAddressDialog(QWidget* parent, SessionHost& host, sessions::Value args,
                                     const opening::CodePlanReply& plan)
    : QDialog(parent), host_(host), args_(std::move(args)) {
    setWindowTitle(tr("Load Machine Code"));
    setObjectName(QStringLiteral("dialog.machinecode"));
    // Wide enough that the wrapped notes read as sentences; the height
    // follows the text (refresh() re-fits it whenever the hint changes).
    setMinimumWidth(460);

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout();
    layout->addLayout(form);

    addressField_ = new QLineEdit(this);
    addressField_->setPlaceholderText(QString::fromStdString(plan.placeholder));
    addressField_->setText(QString::fromStdString(plan.proposed));
    form->addRow(tr("Start address:"), addressField_);
    connect(addressField_, &QLineEdit::textChanged, this, &CodeAddressDialog::refresh);
    form->addRow(tr("Length:"), new QLabel(tr("%1 bytes").arg(static_cast<qulonglong>(plan.length)), this));

    if (!plan.cpuNote.empty()) {
        auto* note = new QLabel(QString::fromStdString(plan.cpuNote), this);
        note->setWordWrap(true);
        layout->addWidget(note);
    }

    hint_ = new QLabel(this);
    hint_->setWordWrap(true);
    layout->addWidget(hint_);

    buttons_ = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons_->button(QDialogButtonBox::Ok)->setText(tr("Load"));
    layout->addWidget(buttons_);
    connect(buttons_, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);

    resize(minimumWidth(), height());
    refresh();
}

QString CodeAddressDialog::address() const { return addressField_->text(); }

void CodeAddressDialog::refresh() {
    // The plan with the typed address: its refusal, or where
    // the code would go; an empty field asks again, saying nothing.
    const std::string text = addressField_->text().toStdString();
    sessions::Value::Object o = *args_.members();
    o.push_back({"address", sessions::Value(text)});
    const sessions::ReplyMessage r = host_.askNow(opening::kCodePlanRequest, sessions::Value(std::move(o)));
    const auto* plan = sessions::payloadAs<opening::CodePlanReply>(r.result);
    bool holds = false;
    QString hint;
    if (!r.done) {
        hint = QString::fromStdString(r.reason);
    } else if (plan && !plan->needsAddress) {
        holds = plan->refusal.empty();
        hint = QString::fromStdString(holds ? plan->where : plan->refusal);
    }
    hint_->setText(hint);
    hint_->setVisible(!hint.isEmpty());
    buttons_->button(QDialogButtonBox::Ok)->setEnabled(holds);
    // Re-fit the height to the wrapped text at the current width, or a long
    // hint gets clipped.
    layout()->activate();
    const int h = layout()->hasHeightForWidth() ? layout()->totalHeightForWidth(width()) : sizeHint().height();
    resize(width(), std::max(h, layout()->totalMinimumSize().height()));
}

} // namespace calcu::qt6
