#include "qt6/InspectorPanel.hpp"

#include <QEvent>
#include <QFontMetricsF>
#include <QHBoxLayout>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QScrollBar>
#include <QStyle>
#include <QTextCursor>
#include <algorithm>

#include "control/ControlState.hpp"
#include "debugger/Inspector.hpp"
#include "qt6/FixedFont.hpp"
#include "qt6/SessionHost.hpp"
#include "sessions/LibraryTopics.hpp"
#include "shell/TextFit.hpp"

namespace calcu::qt6 {

using debugger::InspectorEntry;
using debugger::InspectorGroup;

InspectorPanel::InspectorPanel(const shell::Chrome& chrome, SessionHost& host, const QString& name, QWidget* parent)
    : PanelFrame(chrome, tr("INSPECTOR"), parent), host_(host), name_(name) {
    setObjectName(name);
    output_ = addOutput();
    output_->setObjectName(name + QStringLiteral("-output"));
    // Tables don't wrap; a table wider than the panel needs a scroll bar the
    // user can see (macOS hides overlay scroll bars until one scrolls).
    output_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    connect(output_, &QPlainTextEdit::copyAvailable, this, &InspectorPanel::outputSelectionChanged);
    output_->setMinimumHeight(120);
    output_->installEventFilter(this);   // its width fits the text (fitToWidth)

    QWidget* bar = buttons()->parentWidget();
    memory_ = new QPushButton(tr("Memory ▾"), bar);
    dump_ = new QPushButton(tr("Dump ▾"), bar);
    clear_ = new QPushButton(bar);
    clear_->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
    clear_->setToolTip(tr("Clear"));
    clear_->setEnabled(false);
    memory_->setObjectName(name + QStringLiteral(".memory"));
    dump_->setObjectName(name + QStringLiteral(".dump"));
    clear_->setObjectName(name + QStringLiteral(".clear"));
    for (QPushButton* b : {memory_, dump_, clear_}) b->setFocusPolicy(Qt::NoFocus);
    memory_->setMenu(new QMenu(memory_));
    dump_->setMenu(new QMenu(dump_));
    connect(memory_->menu(), &QMenu::aboutToShow, this, [this] { fillMenu(memory_->menu(), InspectorGroup::Memory); });
    connect(dump_->menu(), &QMenu::aboutToShow, this, [this] { fillMenu(dump_->menu(), InspectorGroup::Dump); });
    // Shown once the machine has views of their group (refreshPills).
    memory_->hide();
    dump_->hide();
    QHBoxLayout* row = buttons();
    row->addWidget(memory_);
    row->addWidget(dump_);
    row->addStretch(1);
    row->addWidget(clear_);
    connect(clear_, &QPushButton::clicked, this, &InspectorPanel::clear);

    // What the session puts into the output of its own accord (a machine-code
    // load's advice), as a view's text, and the session's log.
    host_.addMessageHandler([self = QPointer<InspectorPanel>(this)](const sessions::Message& m) {
        const auto* s = std::get_if<sessions::StreamMessage>(&m);
        if (!self || !s) return;
        if (s->topic == sessions::kLogTopic) {
            std::vector<std::string> lines;
            for (const auto& p : s->appended)
                if (const auto* l = sessions::payloadAs<sessions::LogLine>(p)) lines.push_back(l->text);
            self->appendLines(lines);
            return;
        }
        if (s->topic != debugger::kInspectorTextTopic) return;
        for (const auto& p : s->appended)
            if (const auto* t = sessions::payloadAs<debugger::InspectorText>(p)) {
                if (t->clear) self->clear();
                self->appendLines(t->lines);
            }
    });

    // A new model may have other views: the pills follow the control state's model.
    connect(&host_, &SessionHost::topicChanged, this, [this](const QString& topic) {
        if (topic != QLatin1String(control::kControlStateTopic.value.c_str())) return;
        const auto* cs = host_.state<control::ControlState>(control::kControlStateTopic);
        const std::string model = cs ? cs->model.value : std::string();
        if (model == model_) return;
        model_ = model;
        refreshPills();
    });
    applyChrome();
    refreshPills();
}

InspectorPanel::~InspectorPanel() = default;

QPushButton* InspectorPanel::addPill(const QString& text, const QString& objectName, const QString& toolTip) {
    return insertPill(buttons()->indexOf(clear_), text, objectName, toolTip);
}

QPushButton* InspectorPanel::insertPill(int at, const QString& text, const QString& objectName, const QString& toolTip) {
    auto* b = new QPushButton(text, buttons()->parentWidget());
    b->setObjectName(objectName);
    b->setFocusPolicy(Qt::NoFocus);
    if (!toolTip.isEmpty()) b->setToolTip(toolTip);
    buttons()->insertWidget(at, b);
    return b;
}

std::vector<InspectorEntry> InspectorPanel::menu() const {
    const sessions::ReplyMessage r = host_.askNow(debugger::kInspectorMenuRequest);
    if (!r.done || !r.result) return {};
    return debugger::inspectorEntries(r.result->toValue());
}

void InspectorPanel::refreshPills() {
    const std::vector<InspectorEntry> entries = menu();
    std::vector<std::string> names;
    bool memory = false, dump = false;
    for (const InspectorEntry& e : entries) {
        if (e.group == InspectorGroup::Pill) names.push_back(e.name);
        memory = memory || e.group == InspectorGroup::Memory;
        dump = dump || e.group == InspectorGroup::Dump;
    }
    memory_->setVisible(memory);
    dump_->setVisible(dump);
    if (names == viewPillNames_) return;
    for (QPushButton* b : viewPills_) b->deleteLater();
    viewPills_.clear();
    viewPillNames_ = names;
    int at = 0;
    for (const InspectorEntry& e : entries) {
        if (e.group != InspectorGroup::Pill) continue;
        QPushButton* b = insertPill(at++, QString::fromStdString(e.title),
                                    name_ + QStringLiteral(".") + QString::fromStdString(e.name));
        const std::string view = e.name;
        connect(b, &QPushButton::clicked, this, [this, view] { showView(view); });
        viewPills_.push_back(b);
    }
}

void InspectorPanel::fillMenu(QMenu* m, InspectorGroup group) {
    m->clear();
    for (const InspectorEntry& e : menu()) {
        if (e.group != group) continue;
        QAction* a = m->addAction(QString::fromStdString(e.title));
        a->setEnabled(e.enabled);
        const std::string view = e.name;
        connect(a, &QAction::triggered, this, [this, view] { showView(view); });
    }
}

void InspectorPanel::showView(const std::string& name) {
    const sessions::ReplyMessage r =
        host_.askNow(debugger::kInspectorViewRequest, sessions::Value::object({{"view", name}}));
    if (!r.done || !r.result) return;
    appendLines(debugger::inspectorLines(r.result->toValue()));
}

void InspectorPanel::appendLines(const std::vector<std::string>& lines) {
    if (lines.empty()) return;
    // One ring entry, so a long dump isn't cut to the last page.
    std::string text;
    for (const std::string& l : lines) {
        if (!text.empty()) text += '\n';
        text += l;
    }
    append({text});
}

void InspectorPanel::append(const std::vector<std::string>& entries) {
    for (const std::string& e : entries) {
        ring_[head_ % kRingCap] = e;
        ++head_;
    }
    refreshOutput();
}

void InspectorPanel::refreshOutput() {
    const int head = head_;
    const int newSinceLast = head - lastShownHead_;
    lastShownHead_ = head;
    const int available = std::min(head, kRingCap);
    if (available <= 0) {
        widestLine_.clear();
        output_->setPlainText(QString());
        clear_->setEnabled(false);
        return;
    }
    const int shown = newSinceLast > kLinesPerPage ? std::min(kLinesPerPage, available)
                                                   : std::min(kLinesPerPage * kPageCap, available);
    const int start = head - shown;
    QString text;
    for (int i = 0; i < shown; ++i) {
        if (i > 0) text += '\n';
        text += QString::fromStdString(ring_[(start + i) % kRingCap]);
    }
    output_->setPlainText(text);
    // To the last line's start, not its end: a wide table or dump line would
    // otherwise scroll the view sideways to its right edge.
    QTextCursor cursor = output_->textCursor();
    cursor.movePosition(QTextCursor::End);
    cursor.movePosition(QTextCursor::StartOfBlock);
    output_->setTextCursor(cursor);
    output_->horizontalScrollBar()->setValue(0);
    clear_->setEnabled(true);
    // The font is fixed-width: the longest line is the widest.
    QStringView longest;
    for (const QStringView line : QStringView(text).split(QLatin1Char('\n')))
        if (line.size() > longest.size()) longest = line;
    widestLine_ = longest.toString();
    fitToWidth();
}

bool InspectorPanel::eventFilter(QObject* watched, QEvent* event) {
    if (watched == output_ && event->type() == QEvent::Resize) fitToWidth();
    return PanelFrame::eventFilter(watched, event);
}

void InspectorPanel::fitToWidth() {
    // The room whether the vertical scroll bar shows or not: a smaller font
    // that hides it must not make the room wider and the font larger again.
    QScrollBar* bar = output_->verticalScrollBar();
    const bool overlay = output_->style()->styleHint(QStyle::SH_ScrollBar_Transient, nullptr, bar) != 0;
    const int barWidth = overlay ? 0 : output_->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, bar);
    const double room = output_->contentsRect().width() - barWidth - 2 * output_->document()->documentMargin();
    QFont font = fixedFont();
    const int px = shell::fitTextSize(font.pixelSize(), room, [&](int size) {
        QFont f = font;
        f.setPixelSize(size);
        return QFontMetricsF(f).horizontalAdvance(widestLine_);
    });
    if (output_->font().pixelSize() == px) return;
    font.setPixelSize(px);
    output_->setFont(font);
}

void InspectorPanel::clear() {
    head_ = 0;
    lastShownHead_ = 0;
    widestLine_.clear();
    output_->setPlainText(QString());
    clear_->setEnabled(false);
}

QString InspectorPanel::selectedOutputText() const {
    // QTextCursor uses U+2029 as the paragraph separator.
    return output_->textCursor().selectedText().replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
}

} // namespace calcu::qt6
