#pragma once
#include <string>

#include "machine/Ids.hpp"
#include "sessions/Value.hpp"
#include "shell/HitMap.hpp"
#include "shell/SettingsModel.hpp"
#include "shell/ShellProduct.hpp"

// What Calc-U-1600 gives the family shell: one
// source for the Qt6 and the Web frontend. shellProduct() is the data of
// ShellProduct; the Qt6 frontend adds the acts of its items (and Copy
// Screen), the page gets the same data through the request
// `c1600.shell-product` and adds its own JS acts. The program items of File
// are the library's, by the product's program suffixes. The faceplate's hit map
// and the LCD's layout come from the tables Qt6 draws with (app/Families;
// `c1600.faceplate-map`).

namespace cu1600 {

// Why Copy Screen is disabled on the SC61860 models: its picture has the
// real display's size.
inline constexpr const char* kNoScreenSize = "The size of this model's display is not known.";

// The ids of the product's items (object names `item-<id>`).
// Machine ▸ Trace (the trace file, CALCU1600_TRACE.bin) and Run Log ▸
// Off, Info, Debug (the session's `log-level`).
inline constexpr const char* kItemTrace = "trace";
inline constexpr const char* kItemLogLevel = "log-level";
inline constexpr const char* kItemLogOff = "log-off";
inline constexpr const char* kItemLogInfo = "log-info";
inline constexpr const char* kItemLogDebug = "log-debug";


inline constexpr const char* kHelpUrl = "https://calc-u.org/1600/";
// The distance a pointer in a gap still finds its key, in
// logical pixels.
inline constexpr double kFaceplateHitDistance = 24;

// The FileMedia items Host Drive… and Unmount are there where the
// session's host hands over a folder (not on the Web). `withTrace`: the
// Qt6 frontend's Machine items Trace and Run Log ▸, which follow the
// topics `trace` and `log-level` and send their commands; a page cannot
// reach the trace file and shows no log.
calcu::shell::ShellProduct shellProduct(std::string version, std::string build, bool withTrace);

// The hit map of the model's faceplate in the art's own pixels (the scale
// is the art's shown width over its width), the display area the LCD.
calcu::shell::HitMap faceplateHitMap(const calcu::machine::ModelId&);

// The Settings window of Calc-U-1600, in pages: General and Models; in Qt6
// also Folders and Developer (its Serial ports not on Windows). The Web page
// has the app log and the sentence on where saved media are kept in General.
calcu::shell::DialogSpec settingsSpec(bool qt6, bool serialPorts);
inline constexpr const char* kSavedMediaNote =
    "Saved media (modules, disks and cassettes) are kept in this browser's storage for this page.";
// The Status rows of Serial ports, "serial.<key>" (ShellInputs::settingStates).
inline constexpr const char* kSerialRs232c = "rs232c";
inline constexpr const char* kSerialCe158 = "ce158";

// The page's form of the faceplate (the reply of `c1600.faceplate-map`): the
// library's shell::faceplateValue of the model's faceplate and LCD layout:
// {model, width, height, the hit map's form (distance, display, keys), lcd:
// the dot-matrix layout's form}. The reply of
// `c1600.shell-product` is the library's forms of shellProduct() and
// settingsSpec().
calcu::sessions::Value faceplateMapValue(const calcu::machine::ModelId&);

} // namespace cu1600
