#pragma once
#include <QByteArray>
#include "qt6/PanelFrame.hpp"

class QLabel;
class QPlainTextEdit;
class QPushButton;
class MachineController;

// Docked CE-158 panel: what the interface printed on its Centronics port,
// plus the host path of its RS-232C port. A sibling of the library's paper
// panel in MainWindow's debug row -- the library's frame (qt6::PanelFrame):
// the same header, button bar and pill buttons (app/SharpChrome) -- shown
// while a CE-158 is attached.
//
// The printed bytes are kept raw for Save; the view shows them as text
// (LF = new line, CR dropped, other control bytes as <XX>).
class Ce158PrinterWidget : public calcu::qt6::PanelFrame {
    Q_OBJECT
public:
    explicit Ce158PrinterWidget(MachineController* controller, QWidget* parent = nullptr);

    // Called once per ~60 Hz frame tick while the CE-158 is attached:
    // drains the printer output.
    void onFrameTick();

protected:
    void chromeChanged(const calcu::shell::ChromeColours&) override;
    // Showing the panel refreshes the serial-port line; so does every change
    // of the links (serialLinksChanged): the file is made after the panel shows.
    void showEvent(QShowEvent* event) override;

private:
    MachineController* m_controller; // not owned
    QLabel* m_serialLabel;
    QPlainTextEdit* m_output;
    QPushButton* m_saveButton;
    QPushButton* m_clearButton;
    QByteArray m_printed;

    void refreshSerialLabel();
    void updateButtons(); // Save/Clear: enabled while something is printed
    void appendBytes(const QByteArray& bytes);
    void saveToFile();
    void clearOutput();
};
