#include "qt6/ModelPicker.hpp"
#include "qt6/ChromeStyle.hpp"
#include "qt6/ShellMenus.hpp"
#include "shell/ObjectNames.hpp"
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QProxyStyle>
#include <QScreen>
#include <QStyleOptionMenuItem>
#include <QTimer>
#include <QWheelEvent>
#include <utility>

namespace calcu::qt6 {

namespace {

using shell::MenuItem;

constexpr int kRestMs = 500;      // the pointer's rest on an entry before its second level opens
constexpr int kArrowWidth = 26;   // the "›" at an entry's right end

// A QMenu reads its submenus' delay from its style as it is made.
class ListStyle final : public QProxyStyle {
public:
    int styleHint(StyleHint h, const QStyleOption* o, const QWidget* w, QStyleHintReturn* r) const override {
        return h == SH_Menu_SubMenuPopupDelay ? kRestMs : QProxyStyle::styleHint(h, o, w, r);
    }
};

// By Qt's rules a click or Enter on an entry with a submenu only opens it.
// Here it starts the entry's default, but on the "›" or where the default
// cannot start.
class ListMenu final : public QMenu {
public:
    using QMenu::QMenu;
    std::function<void(QAction*)> start;
    QPointer<QMenu> above;   // the menu this one is a submenu of

    static constexpr const char* kCannotStart = "cannotStart";

    // The release of a press the list took, wherever the pointer is.
    bool takeRelease(const QMouseEvent* e) {
        if (!pressed_) return false;
        const QPointF p = mapFromGlobal(e->globalPosition());
        QMouseEvent mine(e->type(), p, p, e->globalPosition(), e->button(), e->buttons(), e->modifiers(), e->pointingDevice());
        mouseReleaseEvent(&mine);
        return true;
    }

protected:
    // Qt never opens the submenu of a disabled action, so the action stays
    // enabled and is only drawn as disabled.
    void initStyleOption(QStyleOptionMenuItem* o, const QAction* a) const override {
        QMenu::initStyleOption(o, a);
        if (!a || !a->property(kCannotStart).toBool()) return;
        o->state &= ~QStyle::State_Enabled;
        o->palette.setCurrentColorGroup(QPalette::Disabled);
    }
    // While the pointer rests, QMenu::event opens the second level at any
    // press, before mousePressEvent is asked: a press that starts a default
    // is taken here, and the rest's timer waits while the button is down.
    bool event(QEvent* e) override {
        if (e->type() == QEvent::Timer && pressed_) return true;
        if (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonDblClick) {
            auto* m = static_cast<QMouseEvent*>(e);
            pressed_ = m->button() == Qt::LeftButton ? startable(m->position().toPoint()) : nullptr;
            dragged_ = false;
            if (pressed_) {
                e->accept();
                return true;
            }
        }
        return QMenu::event(e);
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
        QAction* pressed = std::exchange(pressed_, nullptr);
        const bool dragged = std::exchange(dragged_, false);
        QAction* a = actionAt(e->position().toPoint());
        const bool starts = a && a == startable(e->position().toPoint());
        if (pressed || (dragged && starts)) {
            e->accept();
            if (starts && (dragged || a == pressed)) startNow(a);
        } else if (dragged && a && a->isEnabled() && !a->menu()) {
            e->accept();
            closeAll();
            a->trigger();
        } else {
            QMenu::mouseReleaseEvent(e);
        }
    }
    void mouseMoveEvent(QMouseEvent* e) override {
        // The button that opened the list is still down: its release chooses.
        if ((e->buttons() & Qt::LeftButton) && !pressed_ && rect().contains(e->position().toPoint())) dragged_ = true;
        QMenu::mouseMoveEvent(e);
        // At once by the "›"; not while another second level is open: the
        // pointer may be on its way there.
        QAction* a = actionAt(e->position().toPoint());
        if (!a || !a->menu() || !onArrow(a, e->position().toPoint())) return;
        for (QAction* other : actions())
            if (other->menu() && other->menu()->isVisible()) return;
        setActiveAction(a);
    }
    void keyPressEvent(QKeyEvent* e) override {
        QAction* a = activeAction();
        if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) && a && a->menu() && !a->property(kCannotStart).toBool()) {
            e->accept();
            startNow(a);
            return;
        }
        QMenu::keyPressEvent(e);
    }

private:
    bool onArrow(QAction* a, QPoint p) const { return p.x() > actionGeometry(a).right() - kArrowWidth; }
    QAction* startable(QPoint p) const {
        QAction* a = actionAt(p);
        return a && a->menu() && !a->property(kCannotStart).toBool() && !onArrow(a, p) ? a : nullptr;
    }
    void closeAll() {
        close();
        if (above) above->close();
    }
    void startNow(QAction* a) {
        closeAll();
        if (start) start(a);
    }

    QAction* pressed_ = nullptr;
    bool dragged_ = false;
};

// While a second level is open Qt gives it the mouse first, and it passes a
// release on to the list only after a press that QMenu itself has handled.
class SecondMenu final : public QMenu {
public:
    SecondMenu(const QString& title, ListMenu* list) : QMenu(title, list), list_(list) {}

protected:
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (list_->takeRelease(e)) e->accept();
        else QMenu::mouseReleaseEvent(e);
    }

private:
    ListMenu* list_;
};

QString listSheet(const shell::ChromeColours& c) {
    using namespace shell::colour;
    shell::Colour dim = c.named(kMenuText);
    dim.a = static_cast<decltype(dim.a)>(dim.a * 2 / 5);
    return QStringLiteral("QMenu { background-color: %1; color: %2; border: 1px solid %3; padding: 4px 0; }"
                          "QMenu::item { background-color: transparent; padding: 4px 30px 4px 26px; }"
                          "QMenu::item:selected { background-color: %4; color: %5; }"
                          "QMenu::item:disabled { background-color: transparent; color: %6; }")
        .arg(chrome::qcss(c.named(kMenu)), chrome::qcss(c.named(kMenuText)), chrome::qcss(c.named(kMenuBorder)),
             chrome::qcss(c.named(kMenuHover)), chrome::qcss(c.named(kMenuHoverText)), chrome::qcss(dim));
}

} // namespace

ModelList::ModelList(Choose choose, Name name, QWidget* parent) : QWidget(parent), choose_(std::move(choose)), name_(name) {
    hide();
    // The style goes after the menu that uses it: the destructor deletes the
    // menu, the children go later.
    auto* style = new ListStyle;
    style->setParent(this);
    setStyle(style);
}

ModelList::~ModelList() { delete menu_; }

void ModelList::restyle() {
    const QString sheet = chrome_ ? listSheet(chrome_->colours(chrome::darkAppearance(parentWidget())))
                                  : QStringLiteral("QMenu::item { padding: 4px 30px 4px 26px; }");
    if (sheet != styleSheet()) setStyleSheet(sheet);   // Qt styles every menu anew even for the same sheet
}

QMenu* ModelList::make(const std::vector<MenuItem>& items, QMenu* above) {
    delete menu_;
    restyle();
    auto* menu = new ListMenu(this);
    menu_ = menu;
    menu->above = above;
    fill(*menu, items);
    // One action per item, in the items' order (fill).
    menu->start = [this, menu, items](QAction* a) { chosen(items[static_cast<std::size_t>(menu->actions().indexOf(a))]); };
    return menu;
}

ModelPicker::ModelPicker(Choose choose, QWidget* parent) : QComboBox(parent) {
    setFocusPolicy(Qt::NoFocus);   // the window owns typing (shellPicker)
    setSizeAdjustPolicy(QComboBox::AdjustToContents);
    setObjectName(shell::names::kBarModel);
    list_ = new ModelList(std::move(choose), shell::names::barItem, this);
}

void ModelPicker::set(const shell::BarControl& c) {
    choices_ = c.choices;
    // Every model's name, for the width; the list itself is the menu.
    QStringList names;
    for (const auto& i : choices_) {
        if (i.children.empty()) names << QString::fromStdString(i.label);
        for (const auto& m : i.children) names << QString::fromStdString(m.label);
    }
    const QString shown = QString::fromStdString(c.shown);
    QStringList now;
    for (int i = 0; i < count(); ++i) now << itemText(i);
    if (now != names) {
        clear();
        addItems(names);
    }
    setCurrentIndex(static_cast<int>(names.indexOf(shown)));
}

void ModelList::fill(QMenu& menu, const std::vector<MenuItem>& items) {
    menu.setToolTipsVisible(true);   // why a model cannot start
    for (const auto& item : items) {
        const QString name = QString::fromStdString(name_(item.id));
        QAction* a = nullptr;
        if (item.kind == MenuItem::Kind::Submenu) {
            auto* sub = new SecondMenu(QString::fromStdString(item.label), static_cast<ListMenu*>(menu_.data()));
            sub->setObjectName(name + QStringLiteral("-menu"));
            fill(*sub, item.children);
            a = menu.addMenu(sub);
        } else {
            a = menu.addAction(QString::fromStdString(item.label));
            connect(a, &QAction::triggered, this, [this, item] { chosen(item); });
        }
        a->setObjectName(name);
        showItemState(*a, item);
        if (a->menu()) {   // opens all the same (ListMenu::initStyleOption)
            a->setProperty(ListMenu::kCannotStart, !item.enabled);
            a->setEnabled(true);
        }
    }
}

void ModelPicker::showPopup() {
    if (justClosed_ || choices_.empty()) return;
    QMenu* menu = list_->make(choices_);
    menu->setObjectName(shell::names::kBarModelMenu);
    menu->setMinimumWidth(width());
    // The press that closes the list by the picker does not open it again.
    connect(menu, &QMenu::aboutToHide, this, [this] {
        if (QGuiApplication::mouseButtons() == Qt::NoButton || !rect().contains(mapFromGlobal(QCursor::pos()))) return;
        justClosed_ = true;
        QTimer::singleShot(0, this, [this] { justClosed_ = false; });
    });
    // Below the picker, or above it where the screen ends.
    const QPoint below = mapToGlobal(QPoint(0, height()));
    const int high = menu->sizeHint().height();
    const QScreen* s = screen();
    const bool room = !s || below.y() + high <= s->availableGeometry().bottom();
    menu->popup(room ? below : mapToGlobal(QPoint(0, -high)));
}

void ModelPicker::hidePopup() {
    if (QMenu* m = list()) m->close();
    QComboBox::hidePopup();
}

void ModelPicker::wheelEvent(QWheelEvent* e) { e->ignore(); }

// Once the list's own event is over: the change it makes builds the bar anew.
void ModelList::chosen(const MenuItem& i) {
    if (i.command.value.empty() || !i.enabled) return;   // the running model
    QTimer::singleShot(0, this, [this, i] { choose_(i); });
}

} // namespace calcu::qt6
