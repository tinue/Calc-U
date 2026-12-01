#pragma once
#include <QWidget>

class QLabel;
class QPlainTextEdit;

// The INSPECTOR in the panel area, beside the paper, in the frame of
// Calc-U-1600's: the header, the output, the button bar, in the product's
// chrome. It has no view yet: the output stays empty, the bar has no button.
class InspectorPanel : public QWidget {
public:
    explicit InspectorPanel(QWidget* parent = nullptr);

protected:
    void changeEvent(QEvent* event) override;

private:
    // The chrome's colours for the system's appearance, again at each
    // palette change.
    void applyChrome();

    QLabel* m_header = nullptr;
    QPlainTextEdit* m_output = nullptr;
    QWidget* m_buttonBar = nullptr;
};
