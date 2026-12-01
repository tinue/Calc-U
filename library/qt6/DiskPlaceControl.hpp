#pragma once
#include "qt6/MediaPlaceControl.hpp"

class QLabel;
class QPushButton;

// A floppy drive's place on the Qt6 control bar (media/Floppy), every
// product's: the place's label ("Disk:", shell::mediaPlaceLabel), the picker, the side (a click
// turns the disk over: `media.turn`), Name & Save and the drive's lamp
// (MediaLamp: lit while the place is in `media-activity`, a moment longer). The shell's control for the
// kind floppy-disk: shown while the control state lists the place.
//
// Object names: media-picker-<place>, media-save-<place> (the library's),
// media-side-<place>, media-lamp-<place>.

namespace calcu::qt6 {

class MediaLamp;

class DiskPlaceControl : public MediaPlaceControl {
    Q_OBJECT
public:
    DiskPlaceControl(Shell&, std::string place, QString label, QWidget* parent = nullptr);
    void refresh() override;

private:
    void refreshLamp();
    QPushButton* side_ = nullptr;
    QLabel* lamp_ = nullptr;
    MediaLamp* lampState_ = nullptr;
};

} // namespace calcu::qt6
