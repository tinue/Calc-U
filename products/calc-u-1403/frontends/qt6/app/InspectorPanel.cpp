#include "InspectorPanel.hpp"

#include "Chrome1403.hpp"
#include "qt6/ChromeStyle.hpp"
#include "qt6/FixedFont.hpp"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QVBoxLayout>

InspectorPanel::InspectorPanel(QWidget* parent) : QWidget(parent) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    m_header = new QLabel(tr("INSPECTOR"), this);
    m_header->setAlignment(Qt::AlignCenter);
    QFont headerFont = m_header->font();
    headerFont.setBold(true);
    headerFont.setPointSize(headerFont.pointSize() - 1);
    m_header->setFont(headerFont);
    outer->addWidget(m_header);

    m_output = new QPlainTextEdit(this);
    m_output->setObjectName(QStringLiteral("inspector-output"));
    m_output->setReadOnly(true);
    m_output->setLineWrapMode(QPlainTextEdit::NoWrap);
    // Never takes the keyboard from the window (which types into the calculator).
    m_output->setFocusPolicy(Qt::NoFocus);
    QFont mono = calcu::qt6::fixedFont();
    mono.setPointSize(11);
    m_output->setFont(mono);
    outer->addWidget(m_output, /*stretch=*/1);

    m_buttonBar = new QWidget(this);
    m_buttonBar->setObjectName(QStringLiteral("panel-buttons"));
    m_buttonBar->setAttribute(Qt::WA_StyledBackground, true);
    m_buttonBar->setFixedHeight(static_cast<int>(c1403::chrome1403().sizes.panelButtonsHeight));
    new QHBoxLayout(m_buttonBar);
    outer->addWidget(m_buttonBar);

    applyChrome();
}

void InspectorPanel::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange) applyChrome();
}

void InspectorPanel::applyChrome() {
    namespace ch = calcu::qt6::chrome;
    const calcu::shell::Chrome& chrome = c1403::chrome1403();
    const calcu::shell::ChromeColours& c = chrome.colours(ch::darkAppearance(this));
    m_header->setStyleSheet(ch::header(c, chrome.sizes));
    m_output->setStyleSheet(ch::output(c, QStringLiteral("QPlainTextEdit")));
    m_buttonBar->setStyleSheet(ch::panelButtons(c, chrome.sizes, QStringLiteral("QPushButton")));
}
