#pragma once
#include "sessions/SessionPart.hpp"
#include "settings/HostDirs.hpp"
#include "settings/Paths.hpp"
#include "settings/SettingsFile.hpp"
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The settings in the session: the state topic `settings` and the commands
// `set-setting`, `remember-folder` and `remember-window`, so that the dialog of every frontend
// reads and writes the product's settings file through the session (the
// Web's file lives in the worker).
//
//   settings        {home, notSaved, rows: [{section, key, kind, value, default,
//                   choices, min?, max?, inUse, isDefault,
//                   emptyMeans?, missing?, problem?}]} for every
//                   declared key but [window] and [startup] last-model,
//                   and the keys of `alsoShown`; window: {<key>: text}
//                   every declared [window] key as the file has it;
//                   `default`: what a reset gives; `inUse` of [startup]
//                   model: the model it means now; `emptyMeans`: the
//                   choice an empty value stands for, whose `inUse` it is;
//                   `missing`: a startup preset whose file is not there;
//                   `problem`: why the save folder cannot be used;
//                   `notSaved`: why this
//                   run's changes are not in the file, else empty;
//                   `kind`: text, path, boolean, integer, choice,
//                   model-or-last, model-name, folder ([folders] keys)
//   set-setting     {section, key, value | null}: null is the row's `default`; a
//                   value the key does not accept is refused with the
//                   reason; a file that cannot be written gives a notice
//                   with the settings file's problem and keeps the value
//                   for this run. Never held back while an operation runs.
//                   A [folders] key sets its fixed folder.
//   remember-folder {kind, folder}: the folder a file dialog of that kind
//                   was last used in
//   check-folders   looks again whether the save folder can be used (a disk
//                   that came or went), and makes the product's folders in it
//   remember-window {values: {<key>: value}}: declared [window] keys a page
//                   writes (the paper's own window); a key not declared or
//                   a value it does not accept refuses them all

namespace calcu::shell {

inline const sessions::TopicName kSettingsTopic{"settings"};

// A setting the user changed that did not reach the file: it holds for
// this run, the user is told so, and the app log has why ("[s] key" as
// `what`).
void tellNotSaved(sessions::SessionContext&, std::string_view what, const settings::SettingsFile::WriteResult&);

struct SettingsPartSetup {
    settings::SettingsFile* file = nullptr;     // the product's, on the session's thread (one owner)
    const settings::Paths* paths = nullptr;
    // A product folder in use (Calc-U-1600's host drive folder): section,
    // key → the folder in use; nullopt: the library's rule.
    std::function<std::optional<std::string>(std::string_view, std::string_view)> inUse;
    // After a change: the product applies it.
    std::function<void(std::string_view section, std::string_view key)> changed;
    // Keys the rule above leaves out that this frontend's dialog shows,
    // "section.key" (Calc-U-59's Swift frontend: [window]
    // portrait-debug-page); in the topic and set by set-setting.
    std::vector<std::string> alsoShown = {};
};

class SettingsPart final : public sessions::SessionPart {
public:
    explicit SettingsPart(SettingsPartSetup);
    void attach(sessions::SessionSetup&) override;
    // A change from elsewhere (the product writes `last-model`) shows.
    void beforeFlush(sessions::SessionContext&) override;
    // Whether a startup preset's file is there is looked up again: not at
    // every flush, as a folder on a network can be slow.
    void operationEnded(sessions::SessionContext&) override;

    sessions::Value state() const;   // the topic's Value now

private:
    sessions::CommandOutcome set(const sessions::Value& args, sessions::SessionContext&);
    std::string inUse(const settings::KeyDecl&) const;
    bool shown(const settings::KeyDecl&) const;
    bool presetMissing(const std::string& ref) const;
    // Makes the save folder and the product's folders in it, on the desktop.
    void makeFolders(sessions::SessionContext&);
    // The calculator's volume ([sound] volume) reaches the session at attach
    // and at each change.
    void applyVolume(sessions::SessionContext&) const;
    SettingsPartSetup setup_;
    mutable std::map<std::string, bool> presetsMissing_;   // by ref, as last looked up
    std::string folderProblem_;   // makeFolders'
    sessions::StateTopic* topic_ = nullptr;
};

} // namespace calcu::shell
