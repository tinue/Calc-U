#pragma once
#include "qt6/PanelFrame.hpp"

// The INSPECTOR in the panel area, beside the paper, in the library's frame
// (qt6::PanelFrame): the header, the output, the button bar, in the
// product's chrome. It has no view yet: the output stays empty, the bar has
// no button.
class InspectorPanel : public calcu::qt6::PanelFrame {
public:
    explicit InspectorPanel(QWidget* parent = nullptr);
};
