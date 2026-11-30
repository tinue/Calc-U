#pragma once
#include "shell/Chrome.hpp"
#include "shell/View.hpp"
#include <QString>

class QWidget;

// The column of a window whose panels go below its faceplate (Calc-U-1600,
// Calc-U-1403): the faceplate with its LCD, below it the shell's bar,
// below that the panel area. The window keeps the view rule's outcome (what
// it shows of the panels) and its resize filter on the column.

namespace calcu::qt6 {

class DotMatrixLcd;
class FaceplateView;
class SessionHost;
class Shell;

// Lays `central` out: the faceplate at its height for its width (stretch 0,
// top-aligned), the ROM view, the bar centred below the faceplate, the panel
// area taking the room below (stretch 1), else empty room below the bar. The
// bar is fitted again whenever the art changes; a press on a switch of the
// faceplate is sent as `set-control`.
void layOutFaceplateColumn(QWidget& central, FaceplateView& faceplate, Shell& shell);

// The view rule's inputs of the column (shell::view): its size, the
// faceplate's aspect, the margins, the bar and the spacing around it, the
// chrome's panel minimums. The product adds what is its own.
shell::ViewInputs faceplateColumnInputs(const QWidget& central, const FaceplateView& faceplate, Shell& shell,
                                        const shell::ChromeSizes& sizes);

// The bar below the faceplate, fitted to the art's width (shell::barFit,
// Shell::fitBar).
void fitBarToFaceplate(Shell& shell, const FaceplateView& faceplate, const QWidget& central);

// The faceplate's topics: `display` goes to the LCD, `held-keys` to the keys
// drawn pressed; true for both. `control-state` gives the switches their
// positions (the machine's own controls) and is false, as is any other
// topic: the window reads it too.
bool showFaceplateTopic(const QString& topic, const SessionHost& host, FaceplateView& faceplate, DotMatrixLcd& lcd);

} // namespace calcu::qt6
