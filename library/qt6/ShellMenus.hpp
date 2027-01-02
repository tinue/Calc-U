#pragma once
#include "shell/MenuModel.hpp"
#include <QKeySequence>
#include <QObject>
#include <QString>
#include <map>
#include <string>
#include <vector>

class QAction;
class QMenu;
class QMenuBar;

// The menu bar of the Qt6 shell: QMenuBar from the menu model; a menu whose
// model changed is filled anew in place, the others are left as they are.
// The model's roles (Preferences, About, Quit) as Qt's menu roles, every
// other item without one; the model's shortcuts as window shortcuts; the
// reason of a disabled item as its tooltip. Object names from
// shell/ObjectNames.hpp.

namespace calcu::qt6 {

class Shell;

// A label as Qt's menus take it: its "&" shown, not the mark of a mnemonic.
QString menuText(const std::string& label);
// An item's check mark, whether it can be chosen, and why not as its tooltip.
void showItemState(QAction&, const shell::MenuItem&);

class ShellMenus : public QObject {
    Q_OBJECT
public:
    ShellMenus(QMenuBar&, Shell&);
    void set(const std::vector<shell::Menu>&);
    QMenu* menu(const std::string& id) const;     // "file", …
    QAction* action(const std::string& itemId) const;
    // The items as a pop-up of their own at a point of the screen, closed by a
    // choice, a click elsewhere or Escape; its names begin with "popup-".
    void popUp(const std::vector<shell::MenuItem>&, const QPoint& at, QWidget* parent);
    int rebuilds() const { return rebuilds_; }    // menus filled anew (in place, the window stays)

private:
    void fill(QMenu&, const std::vector<shell::MenuItem>&, const QString& prefix = {});
    QMenuBar& bar_;
    Shell& shell_;
    std::vector<std::string> order_;
    std::map<std::string, QMenu*> menus_;
    std::map<std::string, std::vector<shell::MenuItem>> shown_;   // a menu's items as filled
    int rebuilds_ = 0;
};

} // namespace calcu::qt6
