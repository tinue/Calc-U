#pragma once
#include "shell/SettingsModel.hpp"
#include <QString>
#include <functional>
#include <string>
#include <vector>

class QComboBox;
class QSlider;
class QSpinBox;
class QWidget;

// The controls of the settings' rows, for the settings dialog and the
// Settings window with pages. Each is named `setting-<section>-<key>` and
// sends its change as `set-setting` at once; the show… functions put what is
// set into them without sending anything, and leave a control the user is
// working in alone.

namespace calcu::qt6 {

class Shell;

// `value` null: back to the default.
void sendSetting(Shell&, const shell::DialogRow&, sessions::Value value);

// A choice, the startup model, a startup preset. "Choose…" opens the file
// chooser over `window`; the pick is checked before it is set, so `asSet`
// shows the row as it is until the settings answer.
QComboBox* settingPicker(Shell&, const shell::ShownRow&, QWidget* parent, QWidget* window, std::function<void()> asSet);
void showPicker(QComboBox&, const shell::ShownRow&);
QSpinBox* settingNumber(Shell&, const shell::ShownRow&, QWidget* parent);
void showNumber(QSpinBox&, const shell::ShownRow&);
// Sent as it moves, so the change is heard at once.
QSlider* settingSlider(Shell&, const shell::ShownRow&, QWidget* parent);
void showSlider(QSlider&, const shell::ShownRow&);
// Asks for a folder, starting at the row's (`shown`, with ~ for home), and sets it.
void chooseSettingFolder(Shell&, const shell::DialogRow&, const std::string& shown, QWidget* window);
// Shows the row's folder in the platform's file manager.
void openSettingFolder(Shell&, const shell::DialogRow&);

// The rows and their choices, as text: the controls are made anew when it changes.
std::string structureOf(const std::vector<shell::ShownSection>&);

} // namespace calcu::qt6
