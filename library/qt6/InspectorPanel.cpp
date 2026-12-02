#include "qt6/InspectorPanel.hpp"

#include <QFont>
#include <QHBoxLayout>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QStyle>
#include <QTextCursor>
#include <algorithm>

#include "control/ControlState.hpp"
#include "debugger/Inspector.hpp"
#include "qt6/SessionHost.hpp"

namespace calcu::qt6 {

namespace {

std::string textOf(const sessions::Value* v) { return v && v->string() ? *v->string() : std::string(); }

} // namespace

InspectorPanel::InspectorPanel(const shell::Chrome& chrome, SessionHost& host, const QString& name, QWidget* parent)
    : PanelFrame(chrome, tr("INSPECTOR"), parent), host_(host), name_(name) {
    setObjectName(name);
    output_ = addOutput();
    output_->setObjectName(name + QStringLiteral("-output"));
    // Tables don't wrap; a table wider than the panel needs a scroll bar the
    // user can see (macOS hides overlay scroll bars until one scrolls).
    output_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    connect(output_, &QPlainTextEdit::copyAvailable, this, &InspectorPanel::outputSelectionChanged);
    QFont mono = output_->font();
    mono.setPointSize(11);
    output_->setFont(mono);
    output_->setMinimumHeight(120);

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
    connect(memory_->menu(), &QMenu::aboutToShow, this, [this] { fillMenu(memory_->menu(), "memory"); });
    connect(dump_->menu(), &QMenu::aboutToShow, this, [this] { fillMenu(dump_->menu(), "dump"); });
    // Shown once the machine has views of their group (refreshPills).
    memory_->hide();
    dump_->hide();
    QHBoxLayout* row = buttons();
    row->addWidget(memory_);
    row->addWidget(dump_);
    row->addStretch(1);
    row->addWidget(clear_);
    connect(clear_, &QPushButton::clicked, this, &InspectorPanel::clear);

    // A new machine may have other views: the pills follow the control state.
    connect(&host_, &SessionHost::topicChanged, this, [this](const QString& topic) {
        if (topic.toStdString() == control::kControlStateTopic.value) refreshPills();
    });
    applyChrome();
    refreshPills();
}

InspectorPanel::~InspectorPanel() = default;

QPushButton* InspectorPanel::addPill(const QString& text, const QString& objectName, const QString& toolTip) {
    auto* b = new QPushButton(text, buttons()->parentWidget());
    b->setObjectName(objectName);
    b->setFocusPolicy(Qt::NoFocus);
    if (!toolTip.isEmpty()) b->setToolTip(toolTip);
    buttons()->insertWidget(buttons()->indexOf(clear_), b);
    return b;
}

std::vector<InspectorPanel::Entry> InspectorPanel::menu() const {
    std::vector<Entry> out;
    const sessions::ReplyMessage r = host_.askNow(debugger::kInspectorMenuRequest);
    if (!r.done || !r.result) return out;
    const sessions::Value v = r.result->toValue();
    const sessions::Value* entries = v.find("entries");
    if (!entries || !entries->elements()) return out;
    for (const sessions::Value& e : *entries->elements()) {
        const sessions::Value* on = e.find("enabled");
        out.push_back({textOf(e.find("name")), textOf(e.find("title")), textOf(e.find("group")),
                       !on || !on->boolean() || *on->boolean()});
    }
    return out;
}

void InspectorPanel::refreshPills() {
    const std::vector<Entry> entries = menu();
    std::vector<std::string> names;
    bool memory = false, dump = false;
    for (const Entry& e : entries) {
        if (e.group == "pill") names.push_back(e.name);
        memory = memory || e.group == "memory";
        dump = dump || e.group == "dump";
    }
    memory_->setVisible(memory);
    dump_->setVisible(dump);
    if (names == viewPillNames_) return;
    for (QPushButton* b : viewPills_) b->deleteLater();
    viewPills_.clear();
    viewPillNames_ = names;
    int at = 0;
    for (const Entry& e : entries) {
        if (e.group != "pill") continue;
        auto* b = new QPushButton(QString::fromStdString(e.title), buttons()->parentWidget());
        b->setObjectName(name_ + QStringLiteral(".") + QString::fromStdString(e.name));
        b->setFocusPolicy(Qt::NoFocus);
        const std::string view = e.name;
        connect(b, &QPushButton::clicked, this, [this, view] { showView(view); });
        buttons()->insertWidget(at++, b);
        viewPills_.push_back(b);
    }
}

void InspectorPanel::fillMenu(QMenu* m, const std::string& group) {
    m->clear();
    for (const Entry& e : menu()) {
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
    const sessions::Value v = r.result->toValue();
    const sessions::Value* lines = v.find("lines");
    if (!lines || !lines->elements() || lines->elements()->empty()) return;
    // One ring entry, so a long dump isn't cut to the last page.
    std::string text;
    for (const sessions::Value& l : *lines->elements()) {
        if (!text.empty()) text += '\n';
        text += textOf(&l);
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
}

void InspectorPanel::clear() {
    head_ = 0;
    lastShownHead_ = 0;
    output_->setPlainText(QString());
    clear_->setEnabled(false);
}

QString InspectorPanel::selectedOutputText() const {
    // QTextCursor uses U+2029 as the paragraph separator.
    return output_->textCursor().selectedText().replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
}

} // namespace calcu::qt6
