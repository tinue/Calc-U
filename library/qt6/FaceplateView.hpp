#pragma once
#include "qt6/Shell.hpp"
#include "shell/Chrome.hpp"
#include "shell/FaceplateLayout.hpp"
#include <QPixmap>
#include <QPoint>
#include <QPointF>
#include <QString>
#include <QWidget>
#include <string>
#include <vector>

// A faceplate drawn from a picture (shell::FaceplateLayout): the art
// letterboxed in the widget (aspect kept, centred; heightForWidth), the keys
// live input holds drawn pressed in the chrome's `key-pressed` colour, and
// the product's LCD widget kept on the LCD's rectangle at every size. The
// pointer on it is the shell's (Shell::setFaceplate with the layout's hit map
// and geometry()).

namespace calcu::qt6 {

class FaceplateView : public QWidget {
    Q_OBJECT
public:
    explicit FaceplateView(const shell::Chrome& chrome, QWidget* parent = nullptr);

    // The art (a resource path) and its layout; the held keys and the last
    // press are forgotten. The same art again changes nothing.
    void setFaceplate(const shell::FaceplateLayout& layout, const QString& art);
    // The LCD widget, made a child of this one and kept on the LCD's rectangle.
    void setLcd(QWidget* lcd);
    QWidget* lcd() const { return lcd_; }

    void setHeldKeys(std::vector<std::string> keys);
    // Draws `name` pressed for a moment: a press too short to show in the
    // held keys (a host key tapped down and up at once).
    void flashKey(const std::string& name);
    // The keys drawn pressed now: the held ones and the flashed ones.
    std::vector<std::string> shownKeys() const;

    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override;
    QSize sizeHint() const override;

    // Logical pixels per pixel of the art as shown now (the hit map's scale).
    double scale() const;
    // The art's width as shown.
    double artWidth() const;
    // Where the art's (0, 0) lies in the widget: the art is letterboxed, so
    // the hit map starts there, not at the corner.
    QPointF origin() const;
    // The centre of the key `name` in widget pixels; (-1, -1) if the layout
    // has no such key.
    QPoint keyCentre(const QString& name) const;
    // The shell's productFirst hook: notes where the pointer went down, in
    // art pixels, so a held key that has several rectangles is drawn on the
    // one pressed. Never takes the press.
    bool notePress(double artX, double artY);
    // scale(), origin() and notePress() for Shell::setFaceplate.
    Shell::FaceplateGeometry geometry();

signals:
    void artChanged();   // its size or its art changed

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    const shell::Chrome& chrome_;
    const shell::FaceplateLayout* layout_ = nullptr;
    QString art_;
    QPixmap pixmap_;
    shell::FittedLayout fitted_;   // art, key and LCD rectangles at the current size, widget-local
    QWidget* lcd_ = nullptr;
    std::vector<std::string> held_;
    std::vector<std::string> flashed_;   // flashKey's, each for kFlashMs
    double pressX_ = -1, pressY_ = -1;   // the last pointer press, art pixels

    void relayout();
};

} // namespace calcu::qt6
