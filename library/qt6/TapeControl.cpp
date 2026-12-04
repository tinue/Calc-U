#include "qt6/TapeControl.hpp"

#include "media/Cassette.hpp"
#include "qt6/ChromeStyle.hpp"
#include "qt6/MediaLamp.hpp"
#include "qt6/MediaPicker.hpp"
#include "qt6/SessionHost.hpp"
#include "qt6/Shell.hpp"
#include "qt6/ShellControlBar.hpp"
#include "shell/Inputs.hpp"

#include <QHBoxLayout>
#include <QLabel>

namespace calcu::qt6 {

TapeControl::TapeControl(Shell& shell, std::string place, QString label, QWidget* parent)
    : MediaPlaceControl(shell, std::move(place), parent) {
    if (!label.isEmpty()) {
        auto* name = new QLabel(label, this);
        row()->insertWidget(0, name);
        barLabel(name);   // left out where the bar would not fit the faceplate
    }
    picker()->setMinimumContentsLength(9);
    picker()->setToolTip(tr("A cassette to play (CLOAD)"));
    // The blank tape records into memory; Name & Save keeps it under a name.
    addSaveButton();
    counter_ = new QLabel(this);
    counter_->setObjectName(QStringLiteral("media-counter-tape"));
    // As wide as its widest text, whatever it shows: no control moves.
    counter_->setFixedWidth(counter_->fontMetrics().horizontalAdvance(QStringLiteral("● 00:00 ")));
    counter_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    row()->addWidget(counter_);
    connect(&shell.host(), &SessionHost::topicChanged, this, [this](const QString& topic) {
        if (topic.toStdString() == media::kTapeCounterTopic.value) refreshCounter();
    });
    lamp_ = new MediaLamp(shell.host(), this->place(), this);
    connect(lamp_, &MediaLamp::changed, this, [this] { refreshCounterColour(); });
    refresh();
}

void TapeControl::refresh() {
    MediaPlaceControl::refresh();
    refreshCounter();
    refreshCounterColour();
}

void TapeControl::refreshCounter() {
    const sessions::Value v = shell_.host().value(media::kTapeCounterTopic);
    const std::string text = shell::read::text(v, "tapeCounter");
    counter_->setText(QString::fromStdString(text.empty() ? std::string("0:00") : text));
    counter_->setToolTip(QString::fromStdString(shell::read::text(v, "tapeTip")));
    counter_->setEnabled(!shell::read::flag(v, "tapeEmpty", true));   // dimmed without a cassette
}

void TapeControl::refreshCounterColour() {
    // The motor's lamp (media-activity, held a moment): the counter in the lamp's colour.
    const shell::Chrome* c = shell_.chrome();
    if (!c) return;
    const shell::ChromeColours& k = c->colours(chrome::darkAppearance(counter_));
    counter_->setStyleSheet(lamp_ && lamp_->lit() ? QStringLiteral("color: %1;").arg(chrome::qcss(k.named(shell::colour::kLampOn)))
                                                  : QString());
}

} // namespace calcu::qt6
