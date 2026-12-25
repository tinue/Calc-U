#include "qt6/FaceplateColumn.hpp"

#include "qt6/DotMatrixLcd.hpp"
#include "qt6/FaceplateView.hpp"
#include "qt6/PanelArea.hpp"
#include "qt6/SessionHost.hpp"
#include "qt6/Shell.hpp"
#include "control/ControlState.hpp"
#include "peripherals/PeripheralsPart.hpp"
#include "typing/TypingTopics.hpp"

#include <QVBoxLayout>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace calcu::qt6 {

void layOutFaceplateColumn(QWidget& central, FaceplateView& faceplate, Shell& shell) {
    auto* layout = new QVBoxLayout(&central);
    layout->setContentsMargins(6, 6, 6, 4);
    layout->setSpacing(4);
    layout->addWidget(&faceplate, 0);
    layout->addWidget(shell.romsMissingView(), 0);
    layout->addLayout(shell.centredBarRow(), 0);
    QObject::connect(&faceplate, &FaceplateView::artChanged, &central,
                     [&shell, &faceplate, &central] { fitBarToFaceplate(shell, faceplate, central); });
    // A switch on the faceplate is one of the machine's own controls.
    QObject::connect(&faceplate, &FaceplateView::switchPressed, &central, [&shell](const QString& name) {
        shell.host().send(peripherals::kSetControlCommand,
                          sessions::Value::object({{"control", name.toStdString()}, {"position", std::string(peripherals::kStep)}}));
    });
    PanelArea* panels = shell.panelArea();
    panels->setParent(&central);
    layout->addWidget(panels, 1);
    layout->addStretch(0);
}

shell::ViewInputs faceplateColumnInputs(const QWidget& central, const FaceplateView& faceplate, Shell& shell,
                                        const shell::ChromeSizes& sizes) {
    const QMargins margins = central.layout()->contentsMargins();
    const int spacing = central.layout()->spacing();
    shell::ViewInputs in;
    in.width = central.width();
    in.height = central.height();
    const int probe = 1000;
    in.faceplateAspect = static_cast<double>(probe) / std::max(1, faceplate.heightForWidth(probe));
    in.fixedWidth = margins.left() + margins.right();
    const int bar = std::max(static_cast<int>(sizes.barHeight), shell.controlBar()->sizeHint().height());
    in.fixedHeight = margins.top() + margins.bottom() + bar + 2 * spacing;
    in.panelsMinWidth = sizes.panelsMinWidth;
    in.panelsMinHeight = sizes.panelsMinHeight;
    return in;
}

void fitBarToFaceplate(Shell& shell, const FaceplateView& faceplate, const QWidget& central) {
    const QMargins margins = central.layout()->contentsMargins();
    const double face = faceplate.artWidth();
    if (face > 0) shell.fitBar(face, central.width() - margins.left() - margins.right());
}

bool showFaceplateTopic(const QString& topic, const SessionHost& host, FaceplateView& faceplate, DotMatrixLcd& lcd) {
    if (topic == QLatin1String("display")) {
        if (const auto* d = host.display()) lcd.setOutput(*d);
        return true;
    }
    if (topic == QLatin1String("held-keys")) {
        const auto* h = host.state<typing::HeldKeys>(typing::kHeldKeysTopic);
        std::vector<std::string> keys;
        if (h)
            for (const auto& k : h->live) keys.push_back(k.value);
        faceplate.setHeldKeys(std::move(keys));
        return true;
    }
    if (topic == QLatin1String("control-state")) {   // the window reads it too
        if (const auto* cs = host.state<control::ControlState>(control::kControlStateTopic))
            for (const auto& c : cs->machineControls)
                if (c.form != machine::ControlForm::Key) faceplate.setSwitch(c.id.value, peripherals::positionOf(c));
    }
    return false;
}

} // namespace calcu::qt6
