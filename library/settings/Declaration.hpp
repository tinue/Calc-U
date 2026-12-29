#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Each product's settings keys, declared in one place: section, key, kind,
// default, accepted values. Every frontend of the product reads its settings
// through this declaration, and the help tool writes the help's settings
// chapter from it. There is no kind for hardware: a setting never chooses or
// remembers modules, peripherals or media.

namespace calcu::settings {

enum class ValueKind {
    Text,         // any text
    Path,         // empty, or an absolute path; a leading `~` is the home folder
    Boolean,      // `true` or `false`
    Integer,      // a decimal number within [min, max]; empty too where the default is empty (not set yet)
    Choice,       // one of `choices`
    ModelOrLast,  // `last` or one of the product's models
    ModelName,    // one of the product's models, or empty
};

struct KeyDecl {
    std::string section, key;          // kebab-case; [preset] keys are model names
    ValueKind kind = ValueKind::Text;
    std::string defaultValue;          // as written in the file
    std::vector<std::string> choices;  // Choice
    std::optional<long> min, max;      // Integer; outside -> the default
    bool writtenByApp = false;         // [window], [folders], last-model
    std::string help;                  // one line; above the key in a new file, and for the help's settings chapter
    // Written in place of the default into a new settings file (a
    // frontend's first start), where a fresh install starts with more
    // than the default: a model's startup preset. A run without a file
    // (the harness) and a file that lacks the key take the default.
    std::string firstValue;
    // What an empty value stands for, where it stands for one of the
    // others: a group's most powerful model, a model's default ROM.
    std::string emptyMeans;
    // The settings dialog's row (shell::familySections): its label, and
    // for a Choice the label of each of `choices`, in their order. No
    // label: the key has no row there.
    std::string label;
    std::vector<std::string> choiceLabels;
    bool slider = false;               // Integer: the row is a slider from min to max
};

// The places a product writes to (Paths).
enum class Folder { Save, Modules, RamCards, Floppies, Cassettes, Traces, Screenshots, SerialLinks, Devices };

struct ProductDecl {
    std::string productName;           // as written: "Calc-U-59", "Calc-U-1600"
    std::vector<std::string> models;   // the glossary's model names
    std::string fallbackModel;         // the startup model when no model was used
    std::vector<KeyDecl> keys;         // the family:: keys the product has, then its own
    // The models with the same firmware, as machine::Catalogue::groups()
    // gives them (ascending); empty: no groups.
    // A group has one [preset] key and one [default-model] key, both named by
    // its first model, and [startup] model names a group by any of its models.
    std::vector<std::vector<std::string>> modelGroups = {};
    // Bundled presets under a name an older settings file has, and the
    // present one.
    std::vector<std::pair<std::string, std::string>> renamedPresets = {};
    // A key of [folders] in an older settings file, and the present ones that
    // take its value.
    std::vector<std::pair<std::string, std::vector<std::string>>> splitFolders = {};
    // The folders in the save folder, one for a kind of file each; a kind
    // without one goes into the save folder itself.
    struct FolderDecl {
        Folder which = Folder::Save;
        std::string name;    // "Floppies"
        std::string holds;   // "disk images": a few words for the Settings window
    };
    std::vector<FolderDecl> folders = {};

    const KeyDecl* find(std::string_view section, std::string_view key) const;  // ASCII case ignored
    bool isModel(std::string_view name) const;
    // The group a model is in, or nullptr.
    const std::vector<std::string>* groupOf(std::string_view model) const;
    // The key of a group's settings: its first model; a model in no group is its own.
    std::string groupKey(std::string_view model) const;
    // The model that stands for a group while no setting says otherwise: its
    // [default-model] key's (family::defaultModel), else the last.
    std::string defaultOf(const std::vector<std::string>& group) const;
};

// The top-level key that states the file's format version.
inline constexpr const char* kFormatVersionKey = "format-version";
inline constexpr int kFormatVersion = 1;

// A model's preset files: their suffix, a dot and the model ID in lower
// case without its dash (TI-59 → .ti59, PC-1403H → .pc1403h); those of
// `models`, in their order.
std::string presetSuffix(const std::string& model);
std::vector<std::string> presetSuffixes(const std::vector<std::string>& models);

// A group's label: its first model in full, the others without their
// prefix, "PC-1500 / 1500A".
std::string groupLabel(const std::vector<std::string>& group);

// The keys both products may have, with their defaults; a product lists
// those it has.
namespace family {
KeyDecl startupModel();                              // [startup] model = last
KeyDecl startupLastModel();                          // [startup] last-model (app)
KeyDecl presetFor(const std::string& model, const std::string& firstPreset = {});   // [preset] <model>
KeyDecl presetFor(const std::vector<std::string>& group, const std::string& firstPreset);   // [preset] <the group's first model>
// [default-model] <the group's first model>: a model of the group; empty:
// `byDefault` (machine::ModelGroup), or if that is empty the last. For a group
// of several models.
KeyDecl defaultModel(const std::vector<std::string>& group, const std::string& byDefault = {});
// [rom] <model>: one of the model's variants; empty: `defaultVariant`. For a
// model with several variants.
KeyDecl rom(const std::string& model, const std::vector<std::string>& variants, const std::string& defaultVariant);
KeyDecl saveFolder();                                // [storage] save-folder
KeyDecl traceFolder();                               // [trace] folder
KeyDecl traceMaxFileSizeMb();                        // [trace] max-file-size-mb = 50
KeyDecl traceLocation();                             // [trace] location = app-support
KeyDecl appLogLevel();                               // [app-log] level = default
KeyDecl soundVolume();                               // [sound] volume = 50 (0-100, sessions/SoundVolume)
KeyDecl dapEnabled();                                // [debug] dap-enabled = false
KeyDecl dapPort(int defaultPort);                    // [debug] dap-port (1024-65535)
// [folders] <kind> (app); `label` its dialog row's, else "<Kind> folder".
KeyDecl openFolder(const std::string& kind, std::string label = {});
// The folder of a product with a program loader: Load Program… starts in it.
inline constexpr const char* kProgramsFolder = "programs";
std::vector<KeyDecl> programFolders();               // [folders] programs (app)
} // namespace family

// Whether `value` is accepted for `decl`; a value that is not counts as
// missing, so the setting has its default.
bool accepts(const ProductDecl& product, const KeyDecl& decl, std::string_view value);

// The problems of a declaration: names that are not kebab-case (the
// keys of [preset], [default-model] and [rom] are model names of the product), a key declared twice,
// a default its own key does not accept. Empty when the declaration is sound.
std::vector<std::string> checkDeclaration(const ProductDecl& product);

std::string lowerAscii(std::string_view s);

} // namespace calcu::settings
