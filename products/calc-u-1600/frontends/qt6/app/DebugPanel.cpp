#include "DebugPanel.hpp"
#include "qt6/FixedFont.hpp"

#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QStyle>
#include <QTextCursor>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdio>

#include "AppPaths.hpp"
#include "AppSettings.hpp"
#include "app/SharpChrome.hpp"
#include "qt6/ChromeStyle.hpp"
#include "Debug/Inspect/HexDump.hpp"
#include "MachineController.hpp"
#include "app/ModuleYamlDump.hpp"
#include "app/Text.hpp"

namespace {

using inspect::fmt;

}  // namespace

DebugPanel::DebugPanel(MachineController* controller, QWidget* parent)
    : PanelFrame(cu1600::sharpChrome(), tr("INSPECTOR"), parent), m_controller(controller) {
    // ── Output area ──────────────────────────────────────────────────
    m_output = addOutput();
    // Tables don't wrap; a table wider than the panel needs a scroll bar the
    // user can see (macOS hides overlay scroll bars until one scrolls).
    m_output->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    connect(m_output, &QPlainTextEdit::copyAvailable, this, &DebugPanel::outputSelectionChanged);
    QFont monoFont = m_output->font();
    monoFont.setPointSize(11);
    m_output->setFont(monoFont);
    m_output->setMinimumHeight(120);

    // ── Button bar ───────────────────────────────────────────────────
    QWidget* bar = buttons()->parentWidget();
    m_pointersButton = new QPushButton(tr("Pointers"), bar);
    m_memoryButton = new QPushButton(tr("Memory ▾"), bar);
    m_dumpButton = new QPushButton(tr("Dump ▾"), bar);
    m_moduleYamlButton = new QPushButton(tr("Module YAML"), bar);
    m_moduleYamlButton->setToolTip(tr("The module in each slot, as initial-content: YAML for a module definition"));
    m_clearButton = new QPushButton(bar);
    m_clearButton->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
    m_clearButton->setToolTip(tr("Clear"));
    m_clearButton->setEnabled(false);
    m_pointersButton->setObjectName(QStringLiteral("debugpanel.pointers"));
    m_memoryButton->setObjectName(QStringLiteral("debugpanel.memory"));
    m_dumpButton->setObjectName(QStringLiteral("debugpanel.dump"));
    m_moduleYamlButton->setObjectName(QStringLiteral("debugpanel.module-yaml"));
    m_clearButton->setObjectName(QStringLiteral("debugpanel.clear"));
    for (auto* b : {m_pointersButton, m_memoryButton, m_dumpButton, m_moduleYamlButton, m_clearButton}) {
        b->setFocusPolicy(Qt::NoFocus);
    }
    // The menus are filled each time they open: what they offer depends on
    // the model and on what is plugged in (inspect::MenuEntry).
    m_memoryButton->setMenu(new QMenu(m_memoryButton));
    m_dumpButton->setMenu(new QMenu(m_dumpButton));
    connect(m_memoryButton->menu(), &QMenu::aboutToShow, this, [this] { fillMenu(m_memoryButton->menu(), false); });
    connect(m_dumpButton->menu(), &QMenu::aboutToShow, this, [this] { fillMenu(m_dumpButton->menu(), true); });
    QHBoxLayout* row = buttons();
    row->addWidget(m_pointersButton);
    row->addWidget(m_memoryButton);
    row->addWidget(m_dumpButton);
    row->addStretch(1);
    row->addWidget(m_moduleYamlButton);
    row->addWidget(m_clearButton);

    connect(m_pointersButton, &QPushButton::clicked, this, [this] { showView(inspect::View::Pointers); });
    connect(m_moduleYamlButton, &QPushButton::clicked, this, &DebugPanel::debugDumpModuleAsYaml);
    connect(m_clearButton, &QPushButton::clicked, this, &DebugPanel::clearDebug);

    applyChrome();
}

QString DebugPanel::selectedOutputText() const {
    // QTextCursor uses U+2029 as the paragraph separator.
    return m_output->textCursor().selectedText().replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
}

DebugPanel::~DebugPanel() = default;

// ── Ring buffer / paging ──────────────────────────────────────────────

void DebugPanel::ringWrite(const std::string& line) {
    m_ringBuf[m_ringHead % kRingBufCap] = line;
    ++m_ringHead;
}

void DebugPanel::ringWriteAll(const std::vector<std::string>& lines) {
    for (const auto& line : lines) ringWrite(line);
    refreshDebugDisplay();
}

void DebugPanel::refreshDebugDisplay() {
    const int head = m_ringHead;
    const int newSinceLast = head - m_debugLastDisplayHead;
    m_debugLastDisplayHead = head;

    const int totalAvailable = std::min(head, kRingBufCap);
    if (totalAvailable <= 0) {
        m_output->setPlainText(QString());
        m_clearButton->setEnabled(false);
        return;
    }

    const int linesToShow = newSinceLast > kDisplayLinesPerPage
        ? std::min(kDisplayLinesPerPage, totalAvailable)
        : std::min(kDisplayLinesPerPage * kDisplayPageCap, totalAvailable);
    const int startPos = head - linesToShow;

    QString text;
    for (int i = 0; i < linesToShow; ++i) {
        if (i > 0) text += '\n';
        text += QString::fromStdString(m_ringBuf[(startPos + i) % kRingBufCap]);
    }
    m_output->setPlainText(text);
    // To the last line's start, not its end: a wide table or dump line would
    // otherwise scroll the view sideways to its right edge.
    QTextCursor cursor = m_output->textCursor();
    cursor.movePosition(QTextCursor::End);
    cursor.movePosition(QTextCursor::StartOfBlock);
    m_output->setTextCursor(cursor);
    m_output->horizontalScrollBar()->setValue(0);
    m_clearButton->setEnabled(true);
}

void DebugPanel::clearDebug() {
    m_ringHead = 0;
    m_debugLastDisplayHead = 0;
    m_output->setPlainText(QString());
    m_clearButton->setEnabled(false);
}

// ── Inspector views ────────────────────────────────────────────────────

void DebugPanel::fillMenu(QMenu* menu, bool dumps) {
    menu->clear();
    const bool pc1500 = !m_controller->app().isPC1600();
    for (const inspect::MenuEntry& e : m_controller->inspectorMenu(dumps)) {
        QAction* a = menu->addAction(QString::fromUtf8(inspect::viewTitle(e.view, pc1500)));
        a->setEnabled(e.enabled);
        const inspect::View v = e.view;
        connect(a, &QAction::triggered, this, [this, v] { showView(v); });
    }
}

void DebugPanel::showView(inspect::View view) {
    const std::vector<std::string> lines = m_controller->inspectorView(view);
    // One ring entry, so a long dump isn't cut to the last display page.
    if (!lines.empty()) ringWriteAll({cu1600::joinLines(lines)});
}

// ── Module YAML ─────────────────────────────────────────────────────────

void DebugPanel::debugDumpModuleAsYaml() { ringWriteAll(cu1600::moduleYamlDump(m_controller->app())); }
