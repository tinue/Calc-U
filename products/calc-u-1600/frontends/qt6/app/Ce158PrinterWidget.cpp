#include "Ce158PrinterWidget.hpp"
#include "qt6/FixedFont.hpp"
#include "AppPaths.hpp"
#include "app/SharpChrome.hpp"
#include "qt6/ChromeStyle.hpp"
#include "MachineController.hpp"
#include "Connector/PrintableBytes.hpp"
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTextCursor>
#include <QVBoxLayout>

Ce158PrinterWidget::Ce158PrinterWidget(MachineController* controller, QWidget* parent)
    : PanelFrame(cu1600::sharpChrome(), tr("CE-158"), parent), m_controller(controller) {
    m_serialLabel = new QLabel(this);
    m_serialLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_serialLabel->setWordWrap(true);
    m_serialLabel->setContentsMargins(8, 4, 8, 4);
    m_serialLabel->setFocusPolicy(Qt::NoFocus);
    addToBody(m_serialLabel);

    m_output = addOutput();
    m_output->setPlaceholderText(tr("Parallel-port output (OPN \"LPRT\" / PRINT#-9) appears here."));

    QWidget* bar = buttons()->parentWidget();
    m_saveButton = new QPushButton(tr("Save…"), bar);
    m_saveButton->setToolTip(tr("Save the printed bytes, exactly as sent, to a file."));
    m_saveButton->setFocusPolicy(Qt::NoFocus);
    m_saveButton->setObjectName(QStringLiteral("ce158printer.save"));
    m_clearButton = new QPushButton(tr("Clear"), bar);
    m_clearButton->setToolTip(tr("Tear off the paper (clears the printed output)."));
    m_clearButton->setFocusPolicy(Qt::NoFocus);
    m_clearButton->setObjectName(QStringLiteral("ce158printer.clear"));
    buttons()->addWidget(m_saveButton);
    buttons()->addWidget(m_clearButton);
    buttons()->addStretch(1);

    connect(m_saveButton, &QPushButton::clicked, this, &Ce158PrinterWidget::saveToFile);
    connect(m_clearButton, &QPushButton::clicked, this, &Ce158PrinterWidget::clearOutput);
    connect(m_controller, &MachineController::serialLinksChanged, this, &Ce158PrinterWidget::refreshSerialLabel);

    applyChrome();
    updateButtons();
    refreshSerialLabel();
}

void Ce158PrinterWidget::chromeChanged(const calcu::shell::ChromeColours& c) {
    namespace ch = calcu::qt6::chrome;
    m_serialLabel->setStyleSheet(QString("background-color: %1; color: %2;").arg(ch::qcss(c.buttonBar), ch::qcss(c.outputText)));
}

void Ce158PrinterWidget::onFrameTick() {
    const std::vector<std::uint8_t> bytes = m_controller->drainCE158PrinterOutput();
    if (!bytes.empty()) {
        appendBytes(QByteArray(reinterpret_cast<const char*>(bytes.data()), static_cast<qsizetype>(bytes.size())));
    }
}

void Ce158PrinterWidget::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    refreshSerialLabel();
}

void Ce158PrinterWidget::refreshSerialLabel() {
    const QString path = m_controller->ce158SerialLinkStatus();
    m_serialLabel->setText(path.isEmpty() ? tr("RS-232C: no host port (the pseudo-terminal could not be opened)")
                                          : tr("RS-232C: %1").arg(AppPaths::displayPath(path)));
}

void Ce158PrinterWidget::updateButtons() {
    m_saveButton->setEnabled(!m_printed.isEmpty());
    m_clearButton->setEnabled(!m_printed.isEmpty());
}

void Ce158PrinterWidget::appendBytes(const QByteArray& bytes) {
    const bool wasEmpty = m_printed.isEmpty();
    m_printed.append(bytes);
    if (wasEmpty) updateButtons();
    const QString text = QString::fromStdString(printableBytes(
        reinterpret_cast<const std::uint8_t*>(bytes.constData()), static_cast<std::size_t>(bytes.size())));
    QScrollBar* bar = m_output->verticalScrollBar();
    const bool follow = bar->value() >= bar->maximum() - 4;
    QTextCursor cursor(m_output->document());
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(text);
    if (follow) bar->setValue(bar->maximum());
}

void Ce158PrinterWidget::saveToFile() {
    const QString path = QFileDialog::getSaveFileName(this, tr("Save Printer Output"), QStringLiteral("ce158-printout.txt"));
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(m_printed) != m_printed.size()) {
        qWarning("Saving the CE-158 printer output to %s failed: %s", qPrintable(path), qPrintable(file.errorString()));
        QMessageBox::warning(this, tr("Save Printer Output"), tr("Could not write %1.").arg(path));
    }
}

void Ce158PrinterWidget::clearOutput() {
    m_printed.clear();
    m_output->clear();
    updateButtons();
}
