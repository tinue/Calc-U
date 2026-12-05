#pragma once
#include "qt6/MediaPlaceControl.hpp"

class QLabel;

// The cassette's place on the Qt6 control bar (media/Cassette), every
// product's: the place's label ("Cassette:", shell::mediaPlaceLabel), the
// picker, Name & Save (the blank tape kept under a name) and the counter (the
// topic `tape-counter`, in the lamp's colour while the motor runs:
// MediaLamp). The shell's control for the kind cassette, shown while the
// control state lists the place, disabled with the reason as its tooltip
// while the place takes no cassette (its entry's `insert`).
//
// Object names: media-picker-<place>, media-save-<place> (the library's),
// media-counter-tape.

namespace calcu::qt6 {

class MediaLamp;

class TapeControl : public MediaPlaceControl {
    Q_OBJECT
public:
    TapeControl(Shell&, std::string place, QString label, shell::Availability insert, QWidget* parent = nullptr);
    void refresh() override;

private:
    void refreshCounter();         // text and tooltip, as the counter topic changes
    void refreshCounterColour();   // the lamp's colour, as the lamp changes
    QLabel* counter_ = nullptr;
    MediaLamp* lamp_ = nullptr;
};

} // namespace calcu::qt6
