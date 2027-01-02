#pragma once
#include <string>

// The stable names of the shell's widgets and elements: Qt `objectName`,
// Web `data-calcu`. The shell's GUI scenarios and Calc-U-1600's shot
// scenarios find widgets by them.

namespace calcu::shell::names {

inline const char* const kMenuBar = "menu-bar";
inline std::string menu(const std::string& id) { return "menu-" + id; }   // menu-file, menu-edit, menu-machine, menu-help
// item-load-preset, item-settings, item-reset, item-cold-boot, item-resume,
// item-help, item-about, item-model-<model>, item-peripheral-<place>-<peripheral>
inline std::string item(const std::string& id) { return "item-" + id; }
// A submenu's items as a pop-up of its own (Qt Shell::popUp, Web
// ShellPopupMenu): popup-item-<id>.
inline const char* const kPopupMenu = "popup-menu";
inline std::string popupItem(const std::string& id) { return "popup-item-" + id; }
inline const char* const kControlBar = "control-bar";
inline const char* const kBarModel = "bar-model";
// The list of a model picker with two levels and its entries: "bar-model-PC-1500".
inline const char* const kBarModelMenu = "bar-model-menu";
inline std::string barItem(const std::string& id) { return "bar-" + id; }
inline std::string barSlot(const std::string& place) { return "bar-slot-" + place; }
inline std::string barPlace(const std::string& place) { return "bar-place-" + place; }
inline std::string barMedia(const std::string& mediaPlace) { return "bar-media-" + mediaPlace; }
// The More button at the end of the bar, its menu, its items and the
// question an item with `confirm` asks.
inline const char* const kBarMore = "bar-more";
inline const char* const kMoreMenu = "more-menu";
inline std::string moreItem(const std::string& id) { return "more-item-" + id; }
inline const char* const kMoreConfirm = "more-confirm";
inline const char* const kMoreConfirmYes = "more-confirm-yes";
inline const char* const kMoreConfirmNo = "more-confirm-no";
inline const char* const kSettingsDialog = "settings-dialog";
inline std::string setting(const std::string& section, const std::string& key) { return "setting-" + section + "-" + key; }
inline const char* const kSettingsClose = "settings-close";
// The Settings window with pages: its list, a page's entry (Web), a box, the line at the foot.
inline const char* const kSettingsPages = "settings-pages";
inline std::string settingsPage(const std::string& id) { return "settings-page-" + id; }
inline std::string settingsBox(const std::string& id) { return "settings-box-" + id; }
inline const char* const kSettingsModels = "settings-models";   // the table of models
inline std::string settingsGroup(const std::string& id) { return "settings-group-" + id; }
inline const char* const kSettingsMessage = "settings-message";
inline const char* const kLoading = "loading";
inline const char* const kNotice = "notice";
inline const char* const kNoticeOk = "notice-ok";
inline const char* const kNoticeYes = "notice-yes";
inline const char* const kNoticeNo = "notice-no";
inline const char* const kAboutDialog = "about-dialog";
inline const char* const kPanelArea = "panel-area";
inline const char* const kRomsMissing = "roms-missing";

} // namespace calcu::shell::names
