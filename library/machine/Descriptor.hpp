#pragma once
#include "machine/EmulatedTime.hpp"
#include "machine/Ids.hpp"
#include "machine/ProductData.hpp"
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// Machine and peripheral descriptors: plain values a product builds
// without a machine and without ROM files. What is plugged in and present
// now is asked from the running machine, never written into a descriptor.

namespace calcu::machine {

// A ROM entry. The form is the ROM lookup's (library/roms/); defined here
// because descriptors carry it.
enum class RomEncoding { Binary, Text };
enum class ContentUnit { Bytes, Words, Rows };
struct RomEntry {
    std::string fileName;
    RomEncoding encoding;
    std::uint64_t decodedAmount;   // size of the decoded content, in `unit`
    ContentUnit unit;
    std::string md5;               // of the known dump
};
struct VariantDescriptor { VariantId id; std::vector<RomEntry> roms; };

// Display kinds.
struct SegmentDef    { std::string name; bool ownBrightness; };   // "A".."G", "DP"
struct SegmentLayout { std::vector<SegmentDef> segments; };        // any number; names and order
struct IndicatorDef  { std::string name; bool hasBrightness; };
struct SegmentGeometry   { int positions; SegmentLayout layout; bool positionBrightness; };
struct CellGrouping      { int cellWidth, cellHeight, columns, rows; };
struct DotMatrixGeometry { int width, height; std::optional<CellGrouping> cells; };
// How an LCD's glass follows its drive, for a core whose brightness is the
// duty since the last reading (sessions/Glass): a dot darkens towards a
// higher duty with the time constant tauOn and clears towards a lower one
// with tauOff, both in seconds of emulated time; the level it holds is
// drawn as level^darknessExponent (1: as it is).
struct GlassResponse {
    double tauOn = 0, tauOff = 0;
    double darknessExponent = 1;
};
struct DisplayDescriptor {
    std::variant<SegmentGeometry, DotMatrixGeometry> geometry;     // the display kind
    std::vector<IndicatorDef> indicators;
    std::optional<GlassResponse> glass;   // none: the brightness is drawn as the core gives it
};

// Other spellings are resolved by presets and the harness, not by the
// machine.
struct KeyDescriptor { KeyId id; std::vector<std::string> otherSpellings; };

// Connectors, pin-outs and places.
enum class PinOutLevel { ContactLevel, Functional };
enum class Takes { One, Chain };
enum class AfterChange { PowerCycle, Nothing };   // the semantics: Attach.hpp
struct PinOutDescriptor    { PinOutId id; PinOutLevel level; Takes takes; AfterChange after; };
struct ConnectorDescriptor { ConnectorId id; std::string form; std::vector<PinOutDescriptor> pinOuts; };
struct PlaceDescriptor     { PlaceName name; ConnectorId connector; PinOutId pinOut; int takesAtOnce; };

// Components and their modelling depth.
enum class Depth { Separate, Folded, Functional };
struct ComponentDescriptor {
    ComponentId id;
    std::string standsFor;                  // the chip or block
    Depth depth;
    std::optional<ComponentId> foldedInto;  // set for Depth::Folded
};

// Media places; the medium kinds are the media area's ("magnetic-card", ...).
enum class MediaPassage { PassThrough, Holding };
struct MediaPlaceDescriptor {
    MediaPlaceId id;
    std::string mediumKind;
    MediaPassage passage;
    std::vector<int> sides;
    // A peripheral's media place may exist only at some of the pin-outs it
    // fits; empty: at all of them.
    std::vector<PinOutId> onlyAt = {};
    bool existsAt(const PinOutId&) const;
};

// A peripheral's keys and switches, or the machine's own outside its keys
// (a POWER slide switch); never machine keys. The label is what a
// GUI writes on the control, the short label what it writes in a narrow row;
// empty: the ID, and the label for the short one. A slide is a switch with
// more than two places, the machine's own only (a slide switch for the power
// and the mode): `positions` names them from one end to the other.
enum class ControlForm { Key, Switch, Slide };
struct ControlDescriptor {
    ControlId id;
    ControlForm form;
    std::string label = {};
    std::string shortLabel = {};
    std::vector<std::string> positions = {};
};

struct MachineDescriptor {
    ModelId model;
    ModelFamilyId family;
    ModelGroupId group;                         // the models with the same firmware; empty: in no group
    // The model of its group this one is a regional version of (a Japanese
    // model's export model); empty: of none. Programs for that model are for
    // this one too, and this one is not its group's default.
    ModelId regionalOf;
    std::vector<VariantDescriptor> variants;    // empty: no variant
    std::optional<VariantId> defaultVariant;    // the only one when there is one
    std::vector<RomEntry> roms;                 // used when `variants` is empty
    TickRate tickRate = 0;
    DisplayDescriptor display;
    bool hasSound = false;
    std::vector<KeyDescriptor> keys;
    std::vector<ConnectorDescriptor> connectors;
    std::vector<PlaceDescriptor> places;
    std::vector<ComponentDescriptor> components;
    std::vector<MediaPlaceDescriptor> mediaPlaces;
    std::vector<DebugTargetId> debugTargets;
    // Its own switches and keys that are not machine keys; a core that
    // declares any offers them as a controls capability of a component.
    std::vector<ControlDescriptor> controls;

    // The ROM entries of a variant; std::nullopt is the default variant (or
    // no variant). An unknown variant gives an empty list.
    const std::vector<RomEntry>& romsFor(const std::optional<VariantId>&) const;
    const PlaceDescriptor* place(const PlaceName&) const;
    const ConnectorDescriptor* connector(const ConnectorId&) const;
    bool hasKey(const KeyId&) const;
};

struct PeripheralDescriptor {
    PeripheralId id;
    std::string name;
    std::vector<VariantDescriptor> variants;
    std::optional<VariantId> defaultVariant;
    std::vector<RomEntry> roms;                 // used when `variants` is empty
    std::vector<PinOutId> fits;                 // the pin-outs it fits
    std::vector<ConnectorDescriptor> connectors;   // its own
    std::vector<PlaceDescriptor> places;
    std::vector<MediaPlaceDescriptor> mediaPlaces;
    std::vector<ControlDescriptor> controls;    // its keys and switches; never machine keys
    std::vector<ComponentDescriptor> components;
    std::shared_ptr<const ProductData> productData;   // e.g. the parsed module definition
    // It works with a folder on the computer (media/HostDriveFolder) and gets
    // the chosen one when it is plugged in; where the model has no place
    // host-drive, File ▸ Host Drive… plugs it into an empty one.
    bool takesHostFolder = false;

    const std::vector<RomEntry>& romsFor(const std::optional<VariantId>&) const;
    bool fitsPinOut(const PinOutId&) const;
};

} // namespace calcu::machine
