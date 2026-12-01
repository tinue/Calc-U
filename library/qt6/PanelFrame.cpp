#include "qt6/PanelFrame.hpp"

#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QVBoxLayout>

#include "qt6/ChromeStyle.hpp"
#include "qt6/FixedFont.hpp"

namespace calcu::qt6 {

PanelFrame::PanelFrame(const shell::Chrome& chrome, const QString& title, QWidget* parent)
    : QWidget(parent), chrome_(chrome) {
    outer_ = new QVBoxLayout(this);
    outer_->setContentsMargins(0, 0, 0, 0);
    outer_->setSpacing(0);

    header_ = new QLabel(title, this);
    header_->setAlignment(Qt::AlignCenter);
    QFont headerFont = header_->font();
    headerFont.setBold(true);
    headerFont.setPointSize(headerFont.pointSize() - 1);
    header_->setFont(headerFont);
    outer_->addWidget(header_);

    buttonBar_ = new QWidget(this);
    buttonBar_->setObjectName(QStringLiteral("panel-buttons"));
    buttonBar_->setAttribute(Qt::WA_StyledBackground, true);
    buttons_ = new QHBoxLayout(buttonBar_);
    buttons_->setContentsMargins(10, 0, 10, 0);
    buttons_->setSpacing(8);
    outer_->addWidget(buttonBar_);
}

void PanelFrame::addToBody(QWidget* w, int stretch) {
    w->setParent(this);
    outer_->insertWidget(outer_->count() - 1, w, stretch);   // before the button bar
}

QPlainTextEdit* PanelFrame::addOutput(int stretch) {
    auto* out = new QPlainTextEdit(this);
    out->setReadOnly(true);
    out->setLineWrapMode(QPlainTextEdit::NoWrap);
    out->setFocusPolicy(Qt::NoFocus);
    out->setFont(fixedFont());
    addToBody(out, stretch);
    outputs_.push_back(out);
    return out;
}

void PanelFrame::applyChrome() {
    namespace ch = calcu::qt6::chrome;
    const shell::ChromeColours& c = chrome_.colours(ch::darkAppearance(this));
    header_->setStyleSheet(ch::header(c, chrome_.sizes));
    for (QPlainTextEdit* out : outputs_) out->setStyleSheet(ch::output(c, QStringLiteral("QPlainTextEdit")));
    buttonBar_->setStyleSheet(ch::panelButtons(c, chrome_.sizes, QStringLiteral("QPushButton")));
    chromeChanged(c);
}

void PanelFrame::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange) applyChrome();
}

} // namespace calcu::qt6
