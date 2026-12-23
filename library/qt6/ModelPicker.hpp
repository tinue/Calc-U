#pragma once
#include "shell/BarModel.hpp"
#include "shell/Chrome.hpp"
#include <QComboBox>
#include <QMenu>
#include <QPointer>
#include <functional>
#include <string>
#include <vector>

// The model picker of a product with model groups (BarControl::twoLevels):
// on the bar a QComboBox as the pickers beside it, showing the running model
// and as wide as the longest name; its list is a menu with two levels. A
// click or Enter on an entry with a second level starts the group's default
// model; the second level opens after the pointer has rested on the entry
// for half a second, at once by its "›", or by the right arrow key.
//
// Object names: the menu `bar-model-menu`, an entry `bar-<id>`, a second
// level `bar-<id>-menu`; in More `more-item-…` (shell/ObjectNames).

namespace calcu::qt6 {

// The list itself, for the picker and for More ▸ Model: a menu with the
// look and the clicks above. A widget never shown: it carries the list's
// style and colours, which only a parent of its own hands on.
class ModelList final : public QWidget {
    Q_OBJECT
public:
    using Choose = std::function<void(const shell::MenuItem&)>;
    using Name = std::string (*)(const std::string& id);   // an entry's object name

    ModelList(Choose choose, Name name, QWidget* parent);
    ~ModelList() override;
    void setChrome(const shell::Chrome* c) { chrome_ = c; }
    // A new list in place of the last one; `above`: the menu it is a
    // submenu of, which a choice closes too.
    QMenu* make(const std::vector<shell::MenuItem>&, QMenu* above = nullptr);
    void restyle();   // the chrome's colours, light or dark as the window is now
    QMenu* menu() const { return menu_; }   // the list last made, or nullptr

private:
    void chosen(const shell::MenuItem&);
    void fill(QMenu&, const std::vector<shell::MenuItem>&);

    Choose choose_;
    Name name_;
    const shell::Chrome* chrome_ = nullptr;
    QPointer<QMenu> menu_;
};

class ModelPicker final : public QComboBox {
    Q_OBJECT
public:
    using Choose = std::function<void(const shell::MenuItem&)>;

    ModelPicker(Choose choose, QWidget* parent);
    // The control as the bar model has it now. An open list stays as it was
    // opened; the next one shows the change.
    void set(const shell::BarControl&);
    void setChrome(const shell::Chrome* c) { list_->setChrome(c); }

    void showPopup() override;
    void hidePopup() override;
    QMenu* list() const { return list_->menu(); }   // the list last opened, or nullptr

protected:
    void wheelEvent(QWheelEvent*) override;   // starts no model

private:
    ModelList* list_ = nullptr;
    std::vector<shell::MenuItem> choices_;
    bool justClosed_ = false;   // by the press that is about to reach the picker
};

} // namespace calcu::qt6
