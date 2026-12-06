#pragma once
#include "machine/Display.hpp"
#include "shell/Chrome.hpp"
#include "shell/DotMatrixLayout.hpp"
#include <QImage>
#include <QWidget>

class QPainter;

// A dot-matrix LCD and its status indicators: the `display` topic's output
// (machine::DotMatrixFrame and the indicators) drawn by the model's
// shell::DotMatrixLayout in the chrome's colours (light). Blank but for its
// background while the output is off, rather than freezing the last image.
// It takes no pointer: the pointer on the display (full speed while held) is
// the shell's FaceplateInput on the faceplate.

namespace calcu::qt6 {

class DotMatrixLcd : public QWidget {
    Q_OBJECT
public:
    explicit DotMatrixLcd(const shell::Chrome& chrome, QWidget* parent = nullptr);

    // `folder`: where the layout's art is (the faceplate's art's folder).
    void setPanel(const shell::DotMatrixLayout& layout, const QString& folder = {});
    void setOutput(const machine::DisplayOutput& output);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    const shell::Chrome& chrome_;
    const shell::DotMatrixLayout* layout_ = nullptr;
    machine::DisplayOutput output_;
    QImage art_;   // the layout's art, if it has one

    void paintIndicators(QPainter&, double left, double sx, double sy);
    void paintDots(QPainter&, double left, double sx, double sy);
};

} // namespace calcu::qt6
