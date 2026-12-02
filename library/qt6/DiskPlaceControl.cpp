#include "qt6/DiskPlaceControl.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

#include <algorithm>

#include "media/MediaTopics.hpp"
#include "qt6/ChromeStyle.hpp"
#include "qt6/MediaLamp.hpp"
#include "qt6/MediaPicker.hpp"
#include "qt6/SessionHost.hpp"
#include "qt6/Shell.hpp"
#include "qt6/ShellControlBar.hpp"
#include "shell/Chrome.hpp"

namespace calcu::qt6 {

DiskPlaceControl::DiskPlaceControl(Shell& shell, std::string place, QString label, shell::Availability insert,
                                   QWidget* parent)
    : MediaPlaceControl(shell, std::move(place), parent) {
    // The bar builds the control anew when the entry changes.
    setEnabled(insert.now);
    if (!insert.now) setToolTip(QString::fromStdString(insert.reason));
    if (!label.isEmpty()) {
        auto* name = new QLabel(label, this);
        row()->insertWidget(0, name);
        barLabel(name);   // left out where the bar would not fit the faceplate
    }
    picker()->setMinimumContentsLength(9);
    const QString p = QString::fromStdString(this->place());
    side_ = new QPushButton(QStringLiteral("0"), this);
    side_->setFocusPolicy(Qt::NoFocus);
    side_->setToolTip(tr("Eject and turn the disk over"));
    side_->setObjectName(QStringLiteral("media-side-") + p);
    side_->setFixedWidth(side_->fontMetrics().horizontalAdvance(QStringLiteral("00")) + 16);
    row()->addWidget(side_);
    addSaveButton();
    lamp_ = new QLabel(QStringLiteral("●"), this);
    lamp_->setObjectName(QStringLiteral("media-lamp-") + p);
    lamp_->setFixedWidth(14);
    lamp_->setAlignment(Qt::AlignCenter);
    lamp_->setToolTip(tr("Drive active -- wait for this to go dark before turning the disk over"));
    row()->addWidget(lamp_);
    connect(side_, &QPushButton::clicked, this, [this] {
        shell_.sendChecked(media::kTurnCommand, sessions::Value::object({{"place", this->place()}}));
    });
    lampState_ = new MediaLamp(shell.host(), this->place(), this);
    connect(lampState_, &MediaLamp::changed, this, [this] { refreshLamp(); });
    refresh();
}

void DiskPlaceControl::refresh() {
    MediaPlaceControl::refresh();
    const media::PlaceState* p = placeState();
    side_->setText(QString::number(p && p->holds && p->holds->side ? *p->holds->side : 0));
    refreshLamp();
}

void DiskPlaceControl::refreshLamp() {
    const bool on = lampState_ && lampState_->lit();
    const shell::Chrome* c = shell_.chrome();
    if (!c) return;
    const shell::ChromeColours& k = c->colours(chrome::darkAppearance(lamp_));
    lamp_->setStyleSheet(QStringLiteral("color: %1;").arg(chrome::qcss(k.named(on ? shell::colour::kLampOn
                                                                                    : shell::colour::kLampOff))));
}

} // namespace calcu::qt6
