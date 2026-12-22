#pragma once
#include "shell/Chrome.hpp"
#include "shell/SettingsModel.hpp"
#include <QDialog>
#include <QString>
#include <functional>
#include <map>
#include <string>
#include <vector>

class QLabel;
class QListWidget;
class QScrollArea;
class QStackedWidget;

// The Settings window of a product with pages (shell::settingsWindow), not
// modal: the list of pages at the left, the page at the right with its title,
// its boxes, which alone scroll, and at the foot the message and Close. A
// change is sent as `set-setting` at once; the window follows the `settings`
// topic. A setting that differs from its default has a reset button at its
// right, whose place is always free. In the product's chrome; the controls
// are the platform's.
//
// Object names (shell/ObjectNames): `settings-dialog`, the list
// `settings-pages`, a page `settings-page-<id>`, a box `settings-box-<id>`,
// `settings-message`, `settings-close`; a row's control
// `setting-<section>-<key>` (also in the table of models, `settings-models`
// with a row `settings-group-<model>`), its reset `…-reset`, what it shows `…-shown`, a
// folder's button `…-change`, a file dialog's state `…-state`, a status's
// button `…-action`.

namespace calcu::qt6 {

class Shell;

class ShellSettingsWindow final : public QDialog {
    Q_OBJECT
public:
    ShellSettingsWindow(Shell&, QWidget* parent);
    void present();   // shown on the page shown last, or brought to the front
    void refresh();   // from the shell's inputs
    void showPage(const std::string& id);
    const std::string& page() const { return page_; }
    const shell::ShownSettings& shown() const { return shown_; }

protected:
    void changeEvent(QEvent*) override;           // light and dark; the focus
    bool eventFilter(QObject*, QEvent*) override;   // a wheel over a control scrolls the page

private:
    using Show = std::function<void(const shell::ShownRow&)>;

    void build();
    void update();
    QWidget* pageWidget(const shell::ShownPage&);
    QWidget* modelsWidget(const shell::ShownPage&);
    QWidget* cellWidget(const shell::ShownCell&, QWidget* parent);
    QWidget* rowWidget(const shell::ShownRow&, QWidget* parent);
    QWidget* resetButton(const shell::DialogRow&, QWidget* control, QWidget* parent, Show& show);
    void choosePage(const std::string& id);   // the user's choice, remembered

    Shell& shell_;
    shell::ShownSettings shown_;
    std::string structure_;
    std::string page_;
    shell::ChromeColours colours_;
    bool dark_ = false;
    std::map<std::string, Show> rows_;   // by "section.key"
    std::vector<QScrollArea*> scrolls_;   // of the pages, in their order
    QWidget* root_ = nullptr;
    QListWidget* list_ = nullptr;
    QLabel* title_ = nullptr;
    QLabel* hint_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    QLabel* message_ = nullptr;
};

} // namespace calcu::qt6
