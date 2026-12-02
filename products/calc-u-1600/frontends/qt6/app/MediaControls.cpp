#include "MediaControls.hpp"
#include "MachineController.hpp"
#include "app/SharpChrome.hpp"
#include "control/ControlState.hpp"
#include "media/MediaTopics.hpp"
#include "qt6/ChromeStyle.hpp"
#include "qt6/MediaLamp.hpp"
#include "qt6/MediaPicker.hpp"
#include "qt6/SessionHost.hpp"
#include "qt6/Shell.hpp"
#include "qt6/ShellControlBar.hpp"
#include "shell/Inputs.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

namespace sessions = calcu::sessions;

namespace {

// "Disk:", "Cassette:" before the picker, left out where the bar would not
// fit the faceplate.
void addLabel(QHBoxLayout* row, const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    row->insertWidget(0, label);
    calcu::qt6::barLabel(label);
}


} // namespace

TapeControl::TapeControl(MachineController& c, calcu::qt6::Shell& shell, QWidget* parent)
    : MediaPlaceControl(shell, "cassette", parent), m_controller(c) {
    addLabel(row(), tr("Cassette:"), this);
    picker()->setMinimumContentsLength(9);
    picker()->setToolTip(tr("A cassette to play (CLOAD)"));
    // The blank tape records into memory; Name & Save keeps it under a name.
    addSaveButton();
    m_counter = new QLabel(this);
    m_counter->setObjectName(QStringLiteral("media-counter-tape"));
    // As wide as its widest text, whatever it shows: no control moves.
    m_counter->setFixedWidth(m_counter->fontMetrics().horizontalAdvance(QStringLiteral("● 00:00 ")));
    m_counter->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    row()->addWidget(m_counter);
    connect(&c.host(), &calcu::qt6::SessionHost::topicChanged, this, [this](const QString& topic) {
        if (topic == QLatin1String("c1600.tape-counter")) refreshCounter();
    });
    m_lamp = new calcu::qt6::MediaLamp(c.host(), "cassette", this);
    connect(m_lamp, &calcu::qt6::MediaLamp::changed, this, [this] { refreshCounterColour(); });
    refresh();
}

void TapeControl::refresh() {
    MediaPlaceControl::refresh();
    refreshCounter();
    refreshCounterColour();
}

void TapeControl::refreshCounter() {
    const cu1600::TapeCounterPayload counter = m_controller.tapeCounter();
    m_counter->setText(QString::fromStdString(counter.tapeCounter()));
    m_counter->setToolTip(QString::fromStdString(counter.tapeTip()));
    m_counter->setEnabled(!counter.tapeEmpty());   // dimmed without a cassette
}

void TapeControl::refreshCounterColour() {
    // The motor's lamp (media-activity, held a moment): the counter in the lamp's colour.
    const calcu::shell::Chrome& chrome = cu1600::sharpChrome();
    const calcu::shell::ChromeColours& k = chrome.colours(calcu::qt6::chrome::darkAppearance(m_counter));
    m_counter->setStyleSheet(m_lamp && m_lamp->lit()
                                 ? QStringLiteral("color: %1;").arg(calcu::qt6::chrome::qcss(k.named(calcu::shell::colour::kLampOn)))
                                 : QString());
}
