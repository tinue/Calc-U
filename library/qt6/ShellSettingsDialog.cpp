#include "qt6/ShellSettingsDialog.hpp"
#include "qt6/SettingControls.hpp"
#include "qt6/Shell.hpp"
#include "shell/Inputs.hpp"
#include "shell/ObjectNames.hpp"
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace calcu::qt6 {

namespace {

using shell::DialogRow;
using Widget = DialogRow::Widget;

QString q(const std::string& s) { return QString::fromStdString(s); }


} // namespace

ShellSettingsDialog::ShellSettingsDialog(Shell& shell, QWidget* parent) : QDialog(parent), shell_(shell) {
    setObjectName(shell::names::kSettingsDialog);
    setWindowTitle(QString::fromUtf8(shell::kSettingsTitle));
    setWindowModality(Qt::WindowModal);   // fine: set-setting starts no operation
    auto* layout = new QVBoxLayout(this);
    content_ = new QWidget(this);
    contentLayout_ = new QVBoxLayout(content_);
    contentLayout_->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(content_);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);   // the only button
    buttons->setObjectName(shell::names::kSettingsClose);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

void ShellSettingsDialog::refresh() {
    shown_ = shell::dialog(shell_.inputs().settings, shell_.inputs().presetList, shell_.dialogSpec());
    const std::string structure = structureOf(shown_);
    if (structure != structure_) {
        structure_ = structure;
        rebuild();
    }
    update();
}

QWidget* ShellSettingsDialog::rowWidget(const shell::ShownRow& r, QWidget* parent) {
    const DialogRow row = r.row;
    const QString name = q(shell::names::setting(row.section, row.key));
    switch (row.widget) {
    case Widget::StartupModel:
    case Widget::Choice:
    case Widget::StartupPreset:
        return settingPicker(shell_, r, parent, this, [this] { update(); });
    case Widget::Folder: {   // the folder in use, Change…, Reset
        auto* w = new QWidget(parent);
        w->setObjectName(name);
        auto* l = new QHBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        auto* shown = new QLabel(w);
        shown->setObjectName(name + QStringLiteral("-shown"));
        shown->setTextInteractionFlags(Qt::TextSelectableByMouse);
        auto* change = new QPushButton(QStringLiteral("Change…"), w);
        change->setObjectName(name + QStringLiteral("-change"));
        auto* reset = new QPushButton(QStringLiteral("Reset"), w);
        reset->setObjectName(name + QStringLiteral("-reset"));
        l->addWidget(shown, 1);
        l->addWidget(change);
        l->addWidget(reset);
        connect(change, &QPushButton::clicked, this,
                [this, row] { chooseSettingFolder(shell_, row, this); });
        connect(reset, &QPushButton::clicked, this, [this, row] { sendSetting(shell_, row, {}); });
        return w;
    }
    case Widget::Integer:
        return settingNumber(shell_, r, parent);
    case Widget::Slider: {   // the number beside it
        auto* w = new QWidget(parent);
        auto* h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        auto* slider = settingSlider(shell_, r, w);
        auto* shown = new QLabel(w);
        shown->setObjectName(name + QStringLiteral("-shown"));
        shown->setMinimumWidth(shown->fontMetrics().horizontalAdvance(QStringLiteral("000")));
        shown->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        h->addWidget(slider, 1);
        h->addWidget(shown);
        connect(slider, &QSlider::valueChanged, shown, [shown](int v) { shown->setText(QString::number(v)); });
        return w;
    }
    case Widget::Text: {
        auto* edit = new QLineEdit(parent);
        edit->setObjectName(name);
        connect(edit, &QLineEdit::editingFinished, this, [this, row, edit] { sendSetting(shell_, row, edit->text().toStdString()); });
        return edit;
    }
    case Widget::Note: {
        auto* label = new QLabel(q(row.label), parent);
        label->setObjectName(name);
        label->setWordWrap(true);
        return label;
    }
    case Widget::Checkbox:
    case Widget::StartFolder:
    case Widget::Status:
    case Widget::SaveFolder:
    case Widget::FolderList:
        break;   // on pages only (ShellSettingsWindow)
    }
    return nullptr;
}

void ShellSettingsDialog::rebuild() {
    delete content_;
    content_ = new QWidget(this);
    contentLayout_ = new QVBoxLayout(content_);
    contentLayout_->setContentsMargins(0, 0, 0, 0);
    static_cast<QVBoxLayout*>(layout())->insertWidget(0, content_);
    for (const auto& sec : shown_) {   // a section without a row is not in the model
        auto* box = new QGroupBox(q(sec.title), content_);
        auto* form = new QFormLayout(box);
        for (const auto& r : sec.rows) {
            QWidget* w = rowWidget(r, box);
            if (r.row.widget == Widget::Note) form->addRow(w);
            else form->addRow(q(r.row.label), w);
        }
        contentLayout_->addWidget(box);
    }
}

void ShellSettingsDialog::update() {
    for (const auto& sec : shown_)
        for (const auto& r : sec.rows) {
            const QString name = q(shell::names::setting(r.row.section, r.row.key));
            switch (r.row.widget) {
            case Widget::StartupModel:
            case Widget::Choice:
            case Widget::StartupPreset:
                if (auto* box = content_->findChild<QComboBox*>(name))
                    showPicker(*box, r);
                break;
            case Widget::Folder:
                if (auto* shown = content_->findChild<QLabel*>(name + QStringLiteral("-shown"))) shown->setText(q(r.shown));
                if (auto* reset = content_->findChild<QPushButton*>(name + QStringLiteral("-reset")))
                    reset->setEnabled(r.resettable);   // only while it differs from the default
                break;
            case Widget::Integer:
                if (auto* spin = content_->findChild<QSpinBox*>(name))
                    showNumber(*spin, r);
                break;
            case Widget::Slider:
                if (auto* slider = content_->findChild<QSlider*>(name))
                    showSlider(*slider, r);
                if (auto* shown = content_->findChild<QLabel*>(name + QStringLiteral("-shown"))) shown->setText(q(r.value));
                break;
            case Widget::Text:
                if (auto* edit = content_->findChild<QLineEdit*>(name)) {
                    QSignalBlocker block(edit);
                    if (!edit->hasFocus()) edit->setText(q(r.value));
                }
                break;
            case Widget::Note:
            case Widget::Checkbox:
            case Widget::StartFolder:
            case Widget::Status:
            case Widget::SaveFolder:
            case Widget::FolderList:
                break;
            }
        }
}

} // namespace calcu::qt6
