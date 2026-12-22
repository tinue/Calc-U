#include "qt6/ShellSettingsWindow.hpp"
#include "qt6/ChromeStyle.hpp"
#include "qt6/FixedFont.hpp"
#include "qt6/HostFolders.hpp"
#include "qt6/SettingControls.hpp"
#include "qt6/Shell.hpp"
#include "settings/WindowPlace.hpp"
#include "shell/Inputs.hpp"
#include "shell/ObjectNames.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <iterator>
#include <utility>

namespace calcu::qt6 {

namespace {

using shell::ChromeColours;
using Widget = shell::DialogRow::Widget;
namespace colour = shell::colour;

// The content of a window of 880 × 620 and of 840 × 440 with its title bar.
constexpr QSize kSize{880, 592}, kSmallest{840, 412};
constexpr int kListWidth = 188, kFootHeight = 46, kEntryHeight = 46;
constexpr int kLabelWidth = 132, kControlWidth = 240, kResetSize = 24, kRowGap = 10, kRowHeight = 36;

QString q(const std::string& s) { return QString::fromStdString(s); }
QColor colourOf(const ChromeColours& c, std::string_view name) { return chrome::qcolour(c.named(name)); }

QFont sized(QFont f, int px, bool bold = false, double spacing = 0, bool upper = false) {
    f.setPixelSize(px);
    f.setBold(bold);
    if (spacing > 0) f.setLetterSpacing(QFont::AbsoluteSpacing, spacing * px);
    if (upper) f.setCapitalization(QFont::AllUppercase);
    return f;
}

void setTextColour(QWidget* w, const QColor& c) {
    QPalette p = w->palette();
    p.setColor(QPalette::WindowText, c);
    w->setPalette(p);
}

// A ground of one colour with a line at one edge.
class Ground final : public QWidget {
public:
    Ground(QColor ground, QColor line, Qt::Edge edge, QWidget* parent)
        : QWidget(parent), ground_(ground), line_(line), edge_(edge) {}

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), ground_);
        p.fillRect(edge_ == Qt::RightEdge ? QRect(width() - 1, 0, 1, height()) : QRect(0, 0, width(), 1), line_);
    }

private:
    QColor ground_, line_;
    Qt::Edge edge_;
};

// A box of rows, its title set into the top border.
class Box final : public QWidget {
public:
    Box(const QString& title, const ChromeColours& c, QWidget* parent)
        : QWidget(parent), title_(title), window_(chrome::qcolour(c.window)), ground_(colourOf(c, colour::kControl)),
          border_(chrome::qcolour(c.outputBorder)), text_(chrome::qcolour(c.text)) {
        setAccessibleName(title);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(border_);
        p.setBrush(ground_);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 8.5, -0.5, -0.5), 6, 6);
        p.setFont(sized(font(), 12, true, 0.06, true));
        const QRect at(10, 0, p.fontMetrics().horizontalAdvance(title_) + 12, 17);
        p.fillRect(at, window_);
        p.setPen(text_);
        p.drawText(at, Qt::AlignCenter, title_);
    }

private:
    QString title_;
    QColor window_, ground_, border_, text_;
};

// The table of models: a header that stays in view, a row per group on
// alternating grounds, which scroll when the window is too low for them. The
// columns have their parts of the table's width in the header and in every
// row; the last one gives way to a scroll bar.
class ModelsTable final : public QWidget {
public:
    static constexpr int kHeaderHeight = 26, kIndent = 8;

    ModelsTable(const ChromeColours& c, QWidget* parent) : QWidget(parent), c_(c) {
        setObjectName(shell::names::kSettingsModels);
        auto* column = new QVBoxLayout(this);
        column->setContentsMargins(1, 1, 1, 1);
        column->setSpacing(0);
        header_ = newRow(chrome::qcolour(c.header), kHeaderHeight, this);
        for (const auto& m : shell::kModelColumns) {
            auto* l = new QLabel(QString::fromUtf8(m.title), header_);
            l->setFont(sized(font(), 11, true, 0.05, true));
            l->setIndent(kIndent);
            setTextColour(l, chrome::qcolour(c.headerText));
            addCell(header_, l);
        }
        column->addWidget(header_);
        scroll_ = new QScrollArea(this);
        scroll_->setFrameShape(QFrame::NoFrame);
        scroll_->setWidgetResizable(true);
        scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll_->setFocusPolicy(Qt::NoFocus);
        content_ = new QWidget;
        auto* rows = new QVBoxLayout(content_);
        rows->setContentsMargins(0, 0, 0, 0);
        rows->setSpacing(0);
        scroll_->setWidget(content_);
        column->addWidget(scroll_, 1);
    }
    QScrollArea* scroll() const { return scroll_; }
    // A row, filled with addCell().
    QWidget* addRow() {
        QWidget* row = newRow(rows_.size() % 2 ? colourOf(c_, colour::kTableRow) : chrome::qcolour(c_.output), kRowHeight, content_);
        content_->layout()->addWidget(row);
        rows_.push_back(row);
        const int height = kHeaderHeight + 2 + kRowHeight * static_cast<int>(rows_.size());
        setMaximumHeight(height);
        content_->setFixedHeight(height - kHeaderHeight - 2);
        return row;
    }
    static void addCell(QWidget* row, QWidget* cell) {
        auto* line = static_cast<QHBoxLayout*>(row->layout());
        line->addWidget(cell, line->count() + 1 == static_cast<int>(std::size(shell::kModelColumns)) ? 1 : 0);
    }

protected:
    void resizeEvent(QResizeEvent*) override {
        rows_.push_back(header_);
        for (QWidget* row : rows_)
            for (int i = 0; i + 1 < row->layout()->count(); ++i)
                row->layout()->itemAt(i)->widget()->setFixedWidth((width() - 2) * shell::kModelColumns[i].percent / 100);
        rows_.pop_back();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setPen(chrome::qcolour(c_.outputBorder));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
    }

private:
    static QWidget* newRow(const QColor& ground, int height, QWidget* parent) {
        auto* w = new Ground(ground, ground, Qt::TopEdge, parent);
        w->setFixedHeight(height);
        auto* line = new QHBoxLayout(w);
        line->setContentsMargins(0, 0, 0, 0);
        line->setSpacing(0);
        return w;
    }
    ChromeColours c_;
    QWidget* header_ = nullptr;
    QWidget* content_ = nullptr;
    QScrollArea* scroll_ = nullptr;
    std::vector<QWidget*> rows_;
};

// A path in one line, shortened in the middle; the whole one is its tooltip.
class PathLabel final : public QLabel {
public:
    enum class Look { Plain, Set, Followed };   // no frame; a field's; a dashed one without a ground

    PathLabel(const ChromeColours& c, QWidget* parent)
        : QLabel(parent), ground_(chrome::qcolour(c.output)), border_(chrome::qcolour(c.outputBorder)),
          text_(chrome::qcolour(c.outputText)), problemColour_(colourOf(c, colour::kAlert)) {
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setFixedHeight(26);
    }
    void show(const QString& path, Look look, bool problem = false) {
        look_ = look;
        problem_ = problem;
        setText(path);
        setToolTip(path);
        QWidget::update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        const int margin = look_ == Look::Plain ? 0 : 8;
        if (look_ != Look::Plain) {
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(problem_ ? problemColour_ : border_, 1, look_ == Look::Set ? Qt::SolidLine : Qt::DashLine));
            p.setBrush(look_ == Look::Set ? QBrush(ground_) : QBrush(Qt::NoBrush));
            p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 5, 5);
        }
        p.setPen(text_);
        const QRect at = rect().adjusted(margin, 0, -margin, 0);
        p.drawText(at, Qt::AlignLeft | Qt::AlignVCenter, fontMetrics().elidedText(text(), Qt::ElideMiddle, at.width()));
    }

private:
    QColor ground_, border_, text_, problemColour_;
    bool problem_ = false;
    Look look_ = Look::Plain;
};

// An entry of the list of pages: a square with the initial, the title, the
// summary below it.
class PageDelegate final : public QStyledItemDelegate {
public:
    PageDelegate(const ChromeColours& c, QObject* parent) : QStyledItemDelegate(parent), c_(c) {}
    static constexpr int kSummary = Qt::UserRole + 1;

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {kListWidth - 17, kEntryHeight}; }
    void paint(QPainter* p, const QStyleOptionViewItem& o, const QModelIndex& i) const override {
        const bool selected = o.state & QStyle::State_Selected;
        const QString title = i.data(Qt::DisplayRole).toString();
        const QColor accent = colourOf(c_, colour::kAccent);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        if (selected) {
            QPainterPath shape;
            shape.addRoundedRect(o.rect, 5, 5);
            p->fillPath(shape, chrome::qcolour(c_.window));
            p->setClipPath(shape);
            p->fillRect(QRect(o.rect.topLeft(), QSize(3, o.rect.height())), accent);
            p->setClipping(false);
        }
        if ((o.state & QStyle::State_HasFocus) && (o.state & QStyle::State_KeyboardFocusChange)) {   // moved by keys
            p->setPen(accent);
            p->setBrush(Qt::NoBrush);
            p->drawRoundedRect(QRectF(o.rect).adjusted(0.5, 0.5, -0.5, -0.5), 5, 5);
            p->setPen(Qt::NoPen);
        }
        const QRect square(o.rect.x() + 8, o.rect.center().y() - 10, 22, 22);
        p->setBrush(selected ? accent : chrome::qcolour(c_.pillPressed));
        p->drawRoundedRect(square, 4, 4);
        p->setPen(selected ? colourOf(c_, colour::kAccentText) : chrome::qcolour(c_.text));
        p->setFont(sized(fixedFont(), 12, true));
        p->drawText(square, Qt::AlignCenter, title.left(1));
        const QRect text = o.rect.adjusted(40, 6, -4, -6);
        p->setPen(chrome::qcolour(c_.text));
        p->setFont(sized(o.font, 13, selected));
        p->drawText(text, Qt::AlignLeft | Qt::AlignTop, title);
        p->setPen(colourOf(c_, colour::kHint));
        p->setFont(sized(o.font, 11));
        p->drawText(text, Qt::AlignLeft | Qt::AlignBottom, i.data(kSummary).toString());
        p->restore();
    }

private:
    ChromeColours c_;
};

QPushButton* button(const QString& label, const ChromeColours& c, QWidget* parent) {
    auto* b = new QPushButton(label, parent);
    b->setAutoDefault(false);   // Enter in a field is the field's
    b->setStyleSheet(QStringLiteral("QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 5px;"
                                    " padding: 0 12px; min-height: 24px; max-height: 24px; }"
                                    "QPushButton:hover { background-color: %4; } QPushButton:pressed { background-color: %5; }"
                                    "QPushButton:focus { border-color: %6; }"
                                    "QPushButton:disabled { background-color: %7; color: %8; }")
                         .arg(chrome::qcss(c.pill), chrome::qcss(c.pillText), chrome::qcss(c.outputBorder), chrome::qcss(c.pillHover),
                              chrome::qcss(c.pillPressed), chrome::qcss(c.named(colour::kAccent)), chrome::qcss(c.pillOff),
                              chrome::qcss(c.pillTextOff)));
    return b;
}

QString accentCss(const ChromeColours& c) {
    return QStringLiteral("background-color: %1; color: %2; border: 1px solid %2; border-radius: 5px;")
        .arg(chrome::qcss(c.named(colour::kAccent)), chrome::qcss(c.named(colour::kAccentText)));
}

// Usable or not, with the reason; a file's whole path.
void showState(QWidget& control, const shell::ShownRow& r) {
    control.setEnabled(r.state.enabled);
    control.setToolTip(q(r.state.enabled ? r.tip : r.state.reason));
}

const QString kResetSign = QStringLiteral("↺");

} // namespace

ShellSettingsWindow::ShellSettingsWindow(Shell& shell, QWidget* parent) : QDialog(parent), shell_(shell) {
    setObjectName(shell::names::kSettingsDialog);
    setWindowTitle(QString::fromUtf8(shell::kSettingsTitle));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    setMinimumSize(kSmallest);
    resize(kSize);
}

void ShellSettingsWindow::present() {
    refresh();
    if (!isVisible()) {
        shell_.host().send(shell::commands::kCheckFolders);
        showPage(shown_.page);
        list_->setFocus();
    }
    show();
    raise();
    activateWindow();
}

void ShellSettingsWindow::refresh() {
    shown_ = shell::settingsWindow(shell_.inputs(), shell_.dialogSpec());
    std::string structure;
    for (const auto& p : shown_.pages) {
        structure += p.id + ":" + structureOf(p.sections);
        for (const auto& g : p.groups)
            for (const auto& cell : g.cells)
                structure += cell.row ? structureOf({{g.id, {*cell.row}}}) : g.id + "=" + cell.text + ";";
    }
    if (structure != structure_) {
        structure_ = structure;
        build();
    }
    update();
}

void ShellSettingsWindow::changeEvent(QEvent* e) {
    QDialog::changeEvent(e);
    // The user may have connected the disk in the meantime.
    if (e->type() == QEvent::ActivationChange && isVisible() && isActiveWindow()) shell_.host().send(shell::commands::kCheckFolders);
    if (e->type() != QEvent::PaletteChange || !root_ || chrome::darkAppearance(this) == dark_) return;
    dark_ = !dark_;   // once, though the event comes for each palette
    QTimer::singleShot(0, this, [this] {
        structure_.clear();
        refresh();
    });
}

bool ShellSettingsWindow::eventFilter(QObject* o, QEvent* e) {
    if (e->type() == QEvent::Wheel) {
        if (auto* w = qobject_cast<QWidget*>(o); w && !w->hasFocus()) {
            e->ignore();
            return true;
        }
    }
    return QDialog::eventFilter(o, e);
}

void ShellSettingsWindow::showPage(const std::string& id) {
    for (int i = 0; i < static_cast<int>(shown_.pages.size()); ++i) {
        const auto& p = shown_.pages[static_cast<std::size_t>(i)];
        if (p.id != id) continue;
        page_ = id;
        QSignalBlocker block(list_);
        list_->setCurrentRow(i);
        pages_->setCurrentIndex(i);
        title_->setText(q(p.title));
        hint_->setText(q(p.hint));
    }
}

void ShellSettingsWindow::choosePage(const std::string& id) {
    if (id == page_) return;
    showPage(id);
    shell_.host().send(shell::commands::kRememberWindow,
                       sessions::Value::object({{"values", sessions::Value::object({{settings::kSettingsSectionKey, id}})}}));
}

void ShellSettingsWindow::build() {
    // What the user was at, for the new widgets.
    const QString focused = root_ && focusWidget() ? focusWidget()->objectName() : QString();
    std::vector<int> scrolled;
    for (const QScrollArea* s : scrolls_) scrolled.push_back(s->verticalScrollBar()->value());
    delete root_;
    rows_.clear();
    scrolls_.clear();

    dark_ = chrome::darkAppearance(this);
    colours_ = shell_.chrome() ? shell_.chrome()->colours(dark_) : ChromeColours{};
    const ChromeColours& c = colours_;
    const QColor line = chrome::qcolour(c.outputBorder), hintColour = colourOf(c, colour::kHint);

    root_ = new QWidget(this);
    root_->setFont(sized(font(), 13));
    QPalette pal = root_->palette();
    pal.setColor(QPalette::Window, chrome::qcolour(c.window));
    pal.setColor(QPalette::WindowText, chrome::qcolour(c.text));
    root_->setPalette(pal);
    root_->setAutoFillBackground(true);
    auto* columns = new QHBoxLayout(root_);
    columns->setContentsMargins(0, 0, 0, 0);
    columns->setSpacing(0);

    // The list of pages, the legend below it.
    auto* side = new Ground(chrome::qcolour(c.buttonBar), line, Qt::RightEdge, root_);
    side->setFixedWidth(kListWidth);
    auto* sideColumn = new QVBoxLayout(side);
    sideColumn->setContentsMargins(8, 10, 9, 16);
    list_ = new QListWidget(side);
    list_->setObjectName(shell::names::kSettingsPages);
    list_->setAccessibleName(tr("Sections"));
    list_->setFrameShape(QFrame::NoFrame);
    list_->setAutoFillBackground(false);
    list_->viewport()->setAutoFillBackground(false);
    list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list_->setSpacing(1);
    list_->setItemDelegate(new PageDelegate(c, list_));
    for (const auto& p : shown_.pages) {
        auto* item = new QListWidgetItem(q(p.title), list_);
        item->setData(Qt::UserRole, q(p.id));
        item->setData(PageDelegate::kSummary, q(p.summary));
        item->setData(Qt::AccessibleDescriptionRole, q(p.summary));
    }
    connect(list_, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item) choosePage(item->data(Qt::UserRole).toString().toStdString());
    });
    sideColumn->addWidget(list_, 1);
    auto* legend = new QHBoxLayout;
    legend->setContentsMargins(6, 0, 0, 0);
    legend->setSpacing(8);
    auto* sign = new QLabel(kResetSign, side);
    sign->setFixedSize(kResetSize, kResetSize);
    sign->setAlignment(Qt::AlignCenter);
    sign->setStyleSheet(QStringLiteral("QLabel { %1 }").arg(accentCss(c)));
    auto* legendText = new QLabel(QString::fromUtf8(shell::kResetLegend), side);
    legendText->setFont(sized(root_->font(), 12));
    legendText->setWordWrap(true);
    setTextColour(legendText, hintColour);
    legend->addWidget(sign);
    legend->addWidget(legendText, 1);
    sideColumn->addLayout(legend);
    columns->addWidget(side);

    // The page: its title, its boxes, the foot.
    auto* right = new QVBoxLayout;
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(0);
    auto* titleRow = new QHBoxLayout;
    titleRow->setContentsMargins(18, 14, 18, 10);
    title_ = new QLabel(root_);
    title_->setFont(sized(root_->font(), 19, true, 0.05, true));
    hint_ = new QLabel(root_);
    hint_->setFont(sized(root_->font(), 12));
    setTextColour(hint_, hintColour);
    titleRow->addWidget(title_);
    titleRow->addStretch(1);
    titleRow->addWidget(hint_);
    right->addLayout(titleRow);
    pages_ = new QStackedWidget(root_);
    for (const auto& p : shown_.pages) pages_->addWidget(pageWidget(p));
    right->addWidget(pages_, 1);
    auto* foot = new Ground(chrome::qcolour(c.window), line, Qt::TopEdge, root_);
    foot->setFixedHeight(kFootHeight);
    auto* footRow = new QHBoxLayout(foot);
    footRow->setContentsMargins(18, 1, 18, 0);
    message_ = new QLabel(foot);
    message_->setObjectName(shell::names::kSettingsMessage);
    message_->setFont(sized(root_->font(), 12));
    footRow->addWidget(message_, 0, Qt::AlignVCenter);
    footRow->addStretch(1);
    auto* close = button(tr("Close"), c, foot);
    close->setObjectName(shell::names::kSettingsClose);
    close->setMinimumWidth(84);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    footRow->addWidget(close);
    right->addWidget(foot);
    columns->addLayout(right, 1);
    layout()->addWidget(root_);

    showPage(page_.empty() ? shown_.page : page_);
    root_->show();
    if (scrolled.empty()) return;
    // The new pages have their sizes only once they are laid out.
    layout()->activate();
    for (std::size_t i = 0; i < scrolls_.size() && i < scrolled.size(); ++i) scrolls_[i]->verticalScrollBar()->setValue(scrolled[i]);
    if (auto* w = focused.isEmpty() ? nullptr : root_->findChild<QWidget*>(focused)) w->setFocus();
}

QWidget* ShellSettingsWindow::pageWidget(const shell::ShownPage& page) {
    if (!page.groups.empty()) return modelsWidget(page);
    auto* scroll = new QScrollArea(pages_);
    scrolls_.push_back(scroll);
    scroll->setObjectName(q(shell::names::settingsPage(page.id)));
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFocusPolicy(Qt::NoFocus);
    auto* content = new QWidget;
    auto* column = new QVBoxLayout(content);
    column->setContentsMargins(18, 4, 18, 18);
    column->setSpacing(14);   // and the 8 above a box's border: 22
    for (const auto& s : page.sections) {
        auto* box = new Box(q(s.title), colours_, content);
        box->setObjectName(q(shell::names::settingsBox(s.id)));
        auto* rows = new QVBoxLayout(box);
        rows->setContentsMargins(12, 20, 12, 10);
        rows->setSpacing(0);
        for (const auto& r : s.rows) rows->addWidget(rowWidget(r, box));
        column->addWidget(box);
    }
    column->addStretch(1);
    scroll->setWidget(content);
    return scroll;
}

QWidget* ShellSettingsWindow::modelsWidget(const shell::ShownPage& page) {
    auto* w = new QWidget(pages_);
    w->setObjectName(q(shell::names::settingsPage(page.id)));
    auto* column = new QVBoxLayout(w);
    column->setContentsMargins(18, 0, 18, 18);
    column->setSpacing(10);
    auto* intro = new QLabel(q(page.intro), w);
    intro->setFont(sized(root_->font(), 12));
    intro->setWordWrap(true);
    setTextColour(intro, colourOf(colours_, colour::kHint));
    column->addWidget(intro);
    auto* table = new ModelsTable(colours_, w);
    scrolls_.push_back(table->scroll());
    for (const auto& g : page.groups) {
        QWidget* row = table->addRow();
        row->setObjectName(q(shell::names::settingsGroup(g.id)));
        auto* label = new QLabel(q(g.label), row);
        label->setFont(sized(root_->font(), 13, true));
        label->setIndent(ModelsTable::kIndent);
        ModelsTable::addCell(row, label);
        for (const auto& c : g.cells) ModelsTable::addCell(row, cellWidget(c, row));
    }
    column->addWidget(table, 1);
    column->addStretch(0);
    return w;
}

QWidget* ShellSettingsWindow::cellWidget(const shell::ShownCell& cell, QWidget* parent) {
    if (!cell.row) {   // text in line with the text of a drop-down
        auto* text = new QLabel(q(cell.text), parent);
        text->setIndent(2 * ModelsTable::kIndent);
        return text;
    }
    auto* w = new QWidget(parent);
    auto* line = new QHBoxLayout(w);
    line->setContentsMargins(ModelsTable::kIndent, 0, 6, 0);
    line->setSpacing(4);
    auto* box = settingPicker(shell_, *cell.row, w, this, [this] { update(); });
    box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    box->installEventFilter(this);
    line->addWidget(box, 1);
    const QString alert = QStringLiteral("QComboBox { color: %1; }").arg(chrome::qcss(colours_.named(colour::kAlert)));
    Show show = [box, alert](const shell::ShownRow& s) {
        showPicker(*box, s);
        box->setStyleSheet(s.problem ? alert : QString());
        box->setAccessibleName(q(s.name));
        showState(*box, s);
    };
    line->addWidget(resetButton(cell.row->row, box, w, show));
    rows_[cell.row->row.section + "." + cell.row->row.key] = std::move(show);
    return w;
}

// The reset at a row's right end; back at the default the focus goes to `control`.
QWidget* ShellSettingsWindow::resetButton(const shell::DialogRow& row, QWidget* control, QWidget* parent, Show& show) {
    auto* b = new QPushButton(kResetSign, parent);
    b->setObjectName(q(shell::names::setting(row.section, row.key)) + QStringLiteral("-reset"));
    b->setAutoDefault(false);
    b->setFixedSize(kResetSize, kResetSize);
    b->setStyleSheet(QStringLiteral("QPushButton { %1 padding: 0; } QPushButton:focus { border-width: 2px; }").arg(accentCss(colours_)));
    QSizePolicy keep = b->sizePolicy();   // nothing moves when it comes or goes
    keep.setRetainSizeWhenHidden(true);
    b->setSizePolicy(keep);
    connect(b, &QPushButton::clicked, this, [this, row, control] {
        sendSetting(shell_, row, {});
        control->setFocus();
    });
    show = [b, before = std::move(show)](const shell::ShownRow& r) {
        before(r);
        b->setVisible(r.resettable);
        b->setToolTip(q(r.resetTip));
        b->setAccessibleName(q(r.resetTip + ": " + r.name));
    };
    return b;
}

QWidget* ShellSettingsWindow::rowWidget(const shell::ShownRow& r, QWidget* parent) {
    const shell::DialogRow row = r.row;
    const ChromeColours& c = colours_;
    const QString name = q(shell::names::setting(row.section, row.key));
    const QColor hintColour = colourOf(c, colour::kHint);
    auto hintLabel = [&](const QString& text, QWidget* in, int px = 12) {
        auto* l = new QLabel(text, in);
        l->setFont(sized(root_->font(), px));
        setTextColour(l, hintColour);
        return l;
    };
    if (row.widget == Widget::Note) {
        auto* note = hintLabel(q(row.label), parent);
        note->setObjectName(name);
        note->setWordWrap(true);
        note->setContentsMargins(0, 4, 0, 4);
        return note;
    }

    if (row.widget == Widget::FolderList) {   // two columns, each from top to bottom
        auto* list = new QWidget(parent);
        list->setObjectName(name);
        auto* grid = new QGridLayout(list);
        grid->setContentsMargins(0, 4, 0, 4);
        grid->setHorizontalSpacing(14);
        grid->setVerticalSpacing(3);
        auto* rule = new QFrame(list);
        rule->setFixedHeight(1);
        rule->setStyleSheet(QStringLiteral("background-color: %1;").arg(chrome::qcss(c.outputBorder)));
        grid->addWidget(rule, 0, 0, 1, 4);
        auto* intro = new QLabel(q(row.label), list);
        intro->setContentsMargins(0, 6, 0, 2);
        grid->addWidget(intro, 1, 0, 1, 4);
        const int half = (static_cast<int>(r.choices.size()) + 1) / 2;
        for (int i = 0; i < static_cast<int>(r.choices.size()); ++i) {
            const auto& [folder, holds] = r.choices[static_cast<std::size_t>(i)];
            auto* label = new QLabel(q(folder), list);
            label->setFont(sized(fixedFont(), 12));
            grid->addWidget(label, 2 + i % half, i / half * 2);
            grid->addWidget(hintLabel(q(holds), list), 2 + i % half, i / half * 2 + 1);
        }
        grid->setColumnStretch(1, 1);
        grid->setColumnStretch(3, 1);
        return list;
    }

    auto* w = new QWidget(parent);
    auto* column = new QVBoxLayout(w);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    auto* line = new QHBoxLayout;
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(kRowGap);
    column->addLayout(line);
    const bool startFolder = row.widget == Widget::StartFolder;
    const bool saveFolder = row.widget == Widget::SaveFolder;   // alone in its box, which has its name
    const int height = startFolder ? 40 : kRowHeight;
    if (startFolder) {   // the menu entry below the name
        auto* names = new QVBoxLayout;
        names->setSpacing(1);
        names->addStretch(1);
        names->addWidget(new QLabel(q(row.label), w));
        auto* entry = hintLabel(q(row.hint), w, 11);
        entry->setFixedWidth(kLabelWidth);
        names->addWidget(entry);
        names->addStretch(1);
        line->addLayout(names);
    } else if (!saveFolder) {
        auto* label = new QLabel(q(row.label), w);
        label->setFixedWidth(kLabelWidth);
        label->setMinimumHeight(height);
        line->addWidget(label);
    }

    Show show = [](const shell::ShownRow&) {};
    QWidget* control = nullptr;   // takes the focus and the name
    bool wide = false;            // the row's content takes all the room
    switch (row.widget) {
    case Widget::StartupModel:
    case Widget::Choice:
    case Widget::StartupPreset: {
        auto* box = settingPicker(shell_, r, w, this, [this] { update(); });
        box->setFixedWidth(kControlWidth);
        show = [box](const shell::ShownRow& s) { showPicker(*box, s); };
        control = box;
        line->addWidget(box);
        break;
    }
    case Widget::Integer: {
        auto* spin = settingNumber(shell_, r, w);
        spin->setFixedWidth(96);
        show = [spin](const shell::ShownRow& s) { showNumber(*spin, s); };
        control = spin;
        line->addWidget(spin);
        line->addWidget(hintLabel(q(r.beside), w));
        break;
    }
    case Widget::Slider: {
        auto* slider = settingSlider(shell_, r, w);
        slider->setFixedWidth(kControlWidth);
        auto* number = new QLabel(w);
        number->setObjectName(name + QStringLiteral("-shown"));
        number->setFont(sized(fixedFont(), 12));
        number->setFixedWidth(40);
        number->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        connect(slider, &QSlider::valueChanged, number, [number](int v) { number->setText(QString::number(v)); });
        show = [slider, number](const shell::ShownRow& s) {
            showSlider(*slider, s);
            if (!slider->isSliderDown()) number->setText(q(s.value));
        };
        control = slider;
        line->addWidget(slider);
        line->addWidget(number);
        break;
    }
    case Widget::Checkbox: {
        auto* box = new QCheckBox(q(r.beside), w);
        box->setObjectName(name);
        connect(box, &QCheckBox::clicked, this,
                [this, row](bool on) { sendSetting(shell_, row, on ? "true" : "false"); });
        show = [box](const shell::ShownRow& s) { box->setChecked(s.value == "true"); };
        control = box;
        line->addWidget(box);
        break;
    }
    case Widget::Text: {
        auto* edit = new QLineEdit(w);
        edit->setObjectName(name);
        edit->setFixedWidth(kControlWidth);
        connect(edit, &QLineEdit::editingFinished, this,
                [this, row, edit] { sendSetting(shell_, row, edit->text().toStdString()); });
        show = [edit](const shell::ShownRow& s) {
            if (!edit->hasFocus()) edit->setText(q(s.value));
        };
        control = edit;
        line->addWidget(edit);
        break;
    }
    case Widget::Folder:
    case Widget::SaveFolder:
    case Widget::StartFolder: {
        QLabel* state = nullptr;
        if (startFolder) {   // "Fixed" in a chip, "Last used" as text
            state = new QLabel(w);
            state->setObjectName(name + QStringLiteral("-state"));
            state->setFixedSize(72, 20);
            state->setAlignment(Qt::AlignCenter);
            state->setFont(sized(root_->font(), 11, true));
            line->addWidget(state);
        }
        auto* path = new PathLabel(c, w);
        path->setObjectName(name + QStringLiteral("-shown"));
        path->setFont(sized(fixedFont(), 12));
        auto* change = button(startFolder ? tr("Choose…") : tr("Change…"), c, w);
        change->setObjectName(name + QStringLiteral("-change"));
        connect(change, &QPushButton::clicked, this,
                [this, row, path] { chooseSettingFolder(shell_, row, path->text().toStdString(), this); });
        show = [path, state, chip = QStringLiteral("QLabel { %1 }").arg(accentCss(c))](const shell::ShownRow& s) {
            path->show(q(s.shown), !state || s.resettable ? PathLabel::Look::Set : PathLabel::Look::Followed, s.problem);
            path->setAccessibleName(q(s.name + ": " + s.shown));
            if (!state) return;
            state->setText(s.resettable ? tr("Fixed") : tr("Last used"));
            state->setStyleSheet(s.resettable ? chip : QString());
        };
        control = change;
        wide = true;
        line->addWidget(path, 1);
        line->addWidget(change);
        if (saveFolder) {
            auto* open = button(tr(shell::openFolderLabel(hostOs())), c, w);
            open->setObjectName(name + QStringLiteral("-open"));
            connect(open, &QPushButton::clicked, this, [this, row] { openSettingFolder(shell_, row); });
            line->addWidget(open);
        }
        break;
    }
    case Widget::Status: {
        auto* dot = new QLabel(QStringLiteral("●"), w);
        setTextColour(dot, colourOf(c, colour::kConnected));
        auto* text = new PathLabel(c, w);
        text->setObjectName(name);
        auto* action = button(q(row.action), c, w);
        action->setObjectName(name + QStringLiteral("-action"));
        action->setMinimumWidth(96);
        const QFont plain = sized(root_->font(), 13), closed = sized(root_->font(), 12), fixed = sized(fixedFont(), 12);
        connect(action, &QPushButton::clicked, this, [this, row] {
            if (!row.command.value.empty()) {
                shell_.sendChecked(row.command, {});
                return;
            }
            const auto& states = shell_.inputs().settingStates;
            const auto it = states.find(row.section + "." + row.key);
            if (it != states.end()) shell_.choosers().copyText(q(it->second.copy));
        });
        const bool copies = row.command.value.empty();
        show = [dot, text, action, plain, closed, fixed, copies](const shell::ShownRow& s) {
            text->setFont(!copies ? plain : s.state.copy.empty() ? closed : fixed);
            text->show(q(s.state.text), PathLabel::Look::Plain);
            text->setAccessibleName(q(s.name + ": " + s.state.text));
            dot->setVisible(s.state.connected);
            action->setEnabled(s.state.enabled);
            action->setToolTip(s.state.enabled ? QString() : q(s.state.reason));
        };
        control = action;
        wide = true;
        line->addWidget(dot);
        line->addWidget(text, 1);
        line->addWidget(action);
        break;
    }
    case Widget::Note:
    case Widget::FolderList:
        break;
    }
    if (!wide) line->addStretch(1);
    if (control) {
        control->installEventFilter(this);
        const bool status = row.widget == Widget::Status, folder = row.widget == Widget::Folder || startFolder || saveFolder;
        show = [control, status, folder, action = q(row.action), before = std::move(show)](const shell::ShownRow& s) {
            before(s);
            const QString verb = status ? action : folder ? static_cast<QPushButton*>(control)->text() : QString();
            control->setAccessibleName(verb.isEmpty() ? q(s.name) : verb + QStringLiteral(" ") + q(s.name));
            if (status) return;
            showState(*control, s);
        };
        if (status) line->addSpacing(kResetSize + kRowGap);
        else line->addWidget(resetButton(row, control, w, show));
    }
    if (!startFolder && !r.hint.empty()) {
        auto* hint = hintLabel(QString(), w);
        hint->setObjectName(name + QStringLiteral("-hint"));
        auto* below = new QHBoxLayout;
        below->setContentsMargins(saveFolder ? 0 : kLabelWidth + kRowGap, saveFolder ? 4 : 0, 0, 6);
        below->addWidget(hint);
        column->addLayout(below);
        show = [hint, hintColour, problem = colourOf(c, colour::kAlert), before = std::move(show)](const shell::ShownRow& s) {
            before(s);
            hint->setText(q(s.hint));
            hint->setToolTip(s.problem ? q(s.tip) : QString());
            setTextColour(hint, s.problem ? problem : hintColour);
        };
    }
    w->setMinimumHeight(height);
    rows_[row.section + "." + row.key] = std::move(show);
    return w;
}

void ShellSettingsWindow::update() {
    auto show = [this](const shell::ShownRow& r) {
        if (const auto it = rows_.find(r.row.section + "." + r.row.key); it != rows_.end()) it->second(r);
    };
    for (const auto& p : shown_.pages) {
        for (const auto& s : p.sections)
            for (const auto& r : s.rows) show(r);
        for (const auto& g : p.groups)
            for (const auto& c : g.cells)
                if (c.row) show(*c.row);
    }
    const bool problem = !shown_.problem.empty();
    message_->setText(q(shown_.message));
    message_->setToolTip(q(shown_.problem));
    setTextColour(message_, colourOf(colours_, colour::kHint));
    message_->setStyleSheet(problem ? QStringLiteral("QLabel { background-color: %1; color: %2; border: 1px solid %3;"
                                                     " border-radius: 5px; padding: 4px 10px; }")
                                          .arg(chrome::qcss(colours_.named(colour::kBanner)),
                                               chrome::qcss(colours_.named(colour::kBannerText)),
                                               chrome::qcss(colours_.named(colour::kBannerBorder)))
                                    : QString());
}

} // namespace calcu::qt6
