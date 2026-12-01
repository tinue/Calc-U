#pragma once
#include <QString>
#include <QWidget>
#include <vector>

#include "shell/Chrome.hpp"

class QHBoxLayout;
class QLabel;
class QPlainTextEdit;
class QVBoxLayout;

// A panel of a product's panel row in the library's frame (the Web's
// ShellPanel): the header with its title, the body, the button bar of
// pills, at the chrome's heights, so panels side by side line up; light or
// dark with the window. A product's panel derives from it, fills the body
// (addOutput, addToBody) and the bar (buttons()), and calls applyChrome()
// once at the end of its constructor; chromeChanged styles what it added
// of its own.

namespace calcu::qt6 {

class PanelFrame : public QWidget {
    Q_OBJECT
public:
    PanelFrame(const shell::Chrome& chrome, const QString& title, QWidget* parent = nullptr);

    // The chrome's light or dark colours as the window's appearance is.
    void applyChrome();

protected:
    // A read-only text output in the body: the fixed font, no wrapping,
    // never the keyboard's (the window types into the calculator).
    QPlainTextEdit* addOutput(int stretch = 1);
    void addToBody(QWidget*, int stretch = 0);
    QHBoxLayout* buttons() const { return buttons_; }   // the button bar's row
    const shell::Chrome& chrome() const { return chrome_; }
    // The colours changed: what the panel added of its own follows.
    virtual void chromeChanged(const shell::ChromeColours&) {}
    void changeEvent(QEvent*) override;

private:
    const shell::Chrome& chrome_;
    QVBoxLayout* outer_;
    QLabel* header_;
    QWidget* buttonBar_;
    QHBoxLayout* buttons_;
    std::vector<QPlainTextEdit*> outputs_;
};

} // namespace calcu::qt6
