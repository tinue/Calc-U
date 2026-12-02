#pragma once
#include "qt6/MediaPlaceControl.hpp"

class MachineController;
namespace calcu::qt6 { class MediaLamp; }
class QLabel;
class QPushButton;

// Calc-U-1600's own media control on the shell's bar, the library's media
// place control (the picker, Name & Save) with what the place has besides
// (the CE-1600F's disk control is the shell's, qt6/DiskPlaceControl):
//
// - TapeControl: "Cassette:", the cassette's picker, Name & Save (the blank
//   tape kept under a name) and the counter (`c1600.tape-counter`, in the
//   lamp's colour while the motor runs: the library's MediaLamp); the shell's
//   media factory of the kind cassette, shown while a peripheral with a
//   cassette is plugged in.
//
// Object names: media-picker-<place>, media-save-<place> (the library's),
// media-counter-tape.

class TapeControl : public calcu::qt6::MediaPlaceControl {
    Q_OBJECT
public:
    TapeControl(MachineController&, calcu::qt6::Shell&, QWidget* parent);
    void refresh() override;

private:
    void refreshCounter();         // text and tooltip, as the counter topic changes
    void refreshCounterColour();   // the lamp's colour, as the lamp changes
    MachineController& m_controller;
    QLabel* m_counter = nullptr;
    calcu::qt6::MediaLamp* m_lamp = nullptr;
};
