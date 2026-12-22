#pragma once
#include "shell/BarModel.hpp"
#include "shell/Chrome.hpp"
#include <QComboBox>
#include <QMenu>
#include <QPointer>
#include <functional>

// The model picker of a product with model groups (BarControl::twoLevels):
// on the bar a QComboBox as the pickers beside it, showing the running model
// and as wide as the longest name; its list is a menu with two levels. A
// click or Enter on an entry with a second level starts the group's default
// model; the second level opens after the pointer has rested on the entry
// for half a second, at once by its "›", or by the right arrow key.
//
// Object names: the menu `bar-model-menu`, an entry `bar-<id>`, a second
// level `bar-<id>-menu` (shell/ObjectNames).

namespace calcu::qt6 {

class ModelPicker final : public QComboBox {
    Q_OBJECT
public:
    using Choose = std::function<void(const shell::MenuItem&)>;

    ModelPicker(Choose choose, QWidget* parent);
    ~ModelPicker() override;
    // The control as the bar model has it now. An open list stays as it was
    // opened; the next one shows the change.
    void set(const shell::BarControl&);
    void setChrome(const shell::Chrome* c) { chrome_ = c; }

    void showPopup() override;
    void hidePopup() override;
    QMenu* list() const { return list_; }   // the list last opened, or nullptr

protected:
    void wheelEvent(QWheelEvent*) override;   // starts no model

private:
    void chosen(const shell::MenuItem&);
    void fill(QMenu&, const std::vector<shell::MenuItem>&);

    Choose choose_;
    const shell::Chrome* chrome_ = nullptr;
    QWidget* styled_ = nullptr;   // carries the list's style and colours, never shown
    QPointer<QMenu> list_;
    std::vector<shell::MenuItem> choices_;
    bool justClosed_ = false;   // by the press that is about to reach the picker
};

} // namespace calcu::qt6
