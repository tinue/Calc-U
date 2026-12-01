#include "InspectorPanel.hpp"

#include <QFont>
#include <QPlainTextEdit>

#include "Chrome1403.hpp"

InspectorPanel::InspectorPanel(QWidget* parent) : PanelFrame(c1403::chrome1403(), tr("INSPECTOR"), parent) {
    QPlainTextEdit* output = addOutput();
    output->setObjectName(QStringLiteral("inspector-output"));
    QFont mono = output->font();
    mono.setPointSize(11);
    output->setFont(mono);
    applyChrome();
}
