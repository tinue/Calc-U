#pragma once
#include <string>

#include "machine/Ids.hpp"
#include "sessions/Value.hpp"
#include "shell/FaceplateLayout.hpp"
#include "shell/HitMap.hpp"
#include "shell/SettingsModel.hpp"
#include "shell/ShellProduct.hpp"

// What Calc-U-1403 gives the family shell: one source for the Qt6 and the
// Web frontend. shellProduct() is the data of ShellProduct (the CE-140F's
// disks X: and Y: on the bar, the library's disk control; File ▸ Host
// Drive… and Unmount, media/HostDrive, there where the session's host hands
// over a folder, whose chooser the Qt6 frontend adds; the program loader's suffixes, so File has
// Load BASIC Program… and Load Machine Code…; no help address, so Help is
// shown disabled); the page
// gets it through the request `c1403.shell-product`. The faceplate's hit map
// and the LCD's layout come from the generator's table (app/Faceplate1403Layout,
// app/LcdLayout1403; `c1403.faceplate-map`).

namespace c1403 {

// The distance a pointer in a gap still finds its key, in logical pixels.
inline constexpr double kFaceplateHitDistance = 24;

calcu::shell::ShellProduct shellProduct(std::string version, std::string build);

// The faceplate of the model, or null: a model without one no GUI draws (the
// app part's hostDraws).
const calcu::shell::FaceplateLayout* faceplateLayout(const calcu::machine::ModelId&);

// The file name of the model's faceplate art (faceplate/build.sh; Qt's
// :/faceplates/, the Web's img/), or null: the model has none.
const char* faceplateArt(const calcu::machine::ModelId&);

// The hit map of the model's faceplate in the art's own units (the scale is
// the art's shown width over its width), the display area the LCD; empty
// for a model without a faceplate.
calcu::shell::HitMap faceplateHitMap(const calcu::machine::ModelId&);

// The settings dialog: the family sections; the Web page shows General,
// Startup presets and the app log's level.
calcu::shell::DialogSpec settingsSpec(bool qt6);

// The page's form of the faceplate (the reply of `c1403.faceplate-map`):
// the library's shell::faceplateValue of the model's layout and LCD; Null
// for a model without a faceplate.
calcu::sessions::Value faceplateMapValue(const calcu::machine::ModelId&);

} // namespace c1403
