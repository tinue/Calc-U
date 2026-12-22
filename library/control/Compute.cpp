#include "control/Compute.hpp"
#include "machine/Attach.hpp"
#include "peripherals/Controls.hpp"
#include "sessions/LibraryTopics.hpp"
#include "settings/Startup.hpp"
#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Every list in the order of the descriptors; every availability by the
// order of Compute.hpp.

namespace calcu::control {

using machine::PeripheralId;
using machine::PlacePath;
using machine::VariantId;

namespace {

class Computation {
public:
    Computation(const machine::Machine& m, const ControlSetup& s, bool runs, const std::optional<PaperOwner>& last)
        : m_(m), setup_(s), cat_(*s.catalogue), runs_(runs), lastOwner_(last), plugged_(m.plugged()) {}

    ControlState run() {
        ControlState out;
        models(out);
        variants(out);
        for (const auto& p : m_.descriptor().places) placeWalk(PlacePath{{p.name}}, nullptr, out);
        mediaPlaces(out);
        panels(out);
        controls(out);
        actions(out);
        if (setup_.rules) {
            std::vector<ProductEntry> entries;
            setup_.rules->productEntries(m_, out, entries);
            out.productEntries = std::move(entries);
        }
        return out;
    }

private:
    // Rules 1 and 2 (Compute.hpp); `inherited` is the reason of a refused
    // place. std::nullopt: neither applies.
    std::optional<Availability> before(const EntryKey& key, bool endsOperation,
                                       const std::optional<std::string>& inherited = std::nullopt) const {
        if (runs_ && !endsOperation) return Availability{false, sessions::kAnotherOperationRuns};
        if (inherited) return Availability{false, *inherited};
        if (auto why = productSays(key)) return Availability{false, std::move(*why)};
        return std::nullopt;
    }
    Availability ruled(const EntryKey& key, bool endsOperation = false,
                       const std::optional<std::string>& inherited = std::nullopt) const {
        return before(key, endsOperation, inherited).value_or(Availability{});
    }
    std::optional<std::string> productSays(const EntryKey& key) const {
        return setup_.rules ? setup_.rules->unavailable(key, m_) : std::nullopt;
    }

    // What can run (ControlSetup::runs); what is in force runs.
    bool modelRuns(const machine::ModelId& id) const {
        return id == m_.model() || !setup_.runs.model || setup_.runs.model(id);
    }
    bool variantRuns(const VariantId& v, const std::optional<VariantId>& inForce) const {
        return v == inForce || !setup_.runs.variant || setup_.runs.variant(m_.model(), v);
    }
    bool peripheralRuns(const PeripheralId& id, const std::optional<VariantId>& v) const {
        return !setup_.runs.peripheral || setup_.runs.peripheral(id, v);
    }

    void models(ControlState& out) const {
        // A product whose settings declare no groups has a plain list.
        const bool grouped = !setup_.settings || !setup_.settings->product().modelGroups.empty();
        for (const auto& g : grouped ? cat_.groups() : std::vector<machine::ModelGroup>{}) {
            // The setting names a model of the group, or the group's last stands for it.
            const machine::ModelId set{setup_.settings ? settings::defaultModel(*setup_.settings, g.models.front().value)
                                                       : std::string()};
            const bool known = std::find(g.models.begin(), g.models.end(), set) != g.models.end();
            const machine::ModelId& byDefault = known ? set : g.models.back();
            for (const auto& id : g.models) {
                std::optional<std::string> missing;
                if (!modelRuns(id)) {
                    if (setup_.runs.modelMissing) missing = setup_.runs.modelMissing(id);
                    if (!missing) continue;
                }
                out.models.push_back(ModelEntry{id, missing ? Availability{false, *missing} : ruled(ModelKey{id}, true),
                                                cat_.model(id)->group, id == byDefault});
            }
        }
        for (const auto& d : cat_.models())
            if ((!grouped || d.group.value.empty()) && modelRuns(d.model))
                out.models.push_back(ModelEntry{d.model, ruled(ModelKey{d.model}, true)});
        out.model = m_.model();
    }

    void variants(ControlState& out) const {
        const machine::MachineDescriptor& d = m_.descriptor();
        if (d.variants.empty()) return;
        out.variant = m_.variant() ? m_.variant() : d.defaultVariant;
        for (const auto& v : d.variants)
            if (variantRuns(v.id, out.variant)) out.variants.push_back(VariantChoice{v.id, ruled(VariantKey{v.id})});
    }

    std::vector<const machine::PlugEntry*> at(const PlacePath& path) const {
        std::vector<const machine::PlugEntry*> out;
        for (const auto& e : plugged_.byPlace)
            if (e.place == path) out.push_back(&e);
        return out;
    }

    bool pluggedAt(const PlacePath& path, const PeripheralId& id) const {
        for (const machine::PlugEntry* e : at(path))
            if (e->peripheral == id) return true;
        return false;
    }

    // The request the control state asks with: the place, the peripheral,
    // the variant, and ROM images that carry the file names of the
    // variant's entries and no bytes (only what can run with the ROM set is
    // asked, so no entry is refused for a ROM).
    machine::PeripheralRequest request(const PlacePath& path, const machine::PeripheralDescriptor& d,
                                       const std::optional<VariantId>& variant) const {
        machine::PeripheralRequest r;
        r.place = path;
        r.peripheral = d.id;
        r.variant = variant;
        for (const auto& e : d.romsFor(variant)) r.roms.push_back(machine::RomImage{e.fileName, {}});
        return r;
    }

    // Rule 3: what the machine says of plugging `d` in `variant` at `path`.
    Availability machineSays(const PlacePath& path, const machine::PlaceDescriptor& place,
                             const machine::PeripheralDescriptor& d, const std::optional<VariantId>& variant,
                             bool isPlugged) const {
        const machine::PeripheralRequest r = request(path, d, variant);
        const auto held = at(path);
        std::optional<machine::Refusal> no;
        if (isPlugged) no = m_.canReplace(d.id, r, cat_);   // another variant of what is plugged in
        else if (!held.empty() && static_cast<int>(held.size()) >= place.takesAtOnce)
            no = m_.canReplace(held.front()->peripheral, r, cat_);   // a full place: a replace
        else no = m_.canAttach(r, cat_);
        return no ? Availability{false, no->reason} : Availability{};
    }

    PeripheralChoice choiceFor(const PlacePath& path, const machine::PlaceDescriptor& place,
                               const machine::PeripheralDescriptor& d,
                               const std::optional<std::string>& placeReason) const {
        PeripheralChoice c;
        c.id = d.id;
        c.name = d.name.empty() ? d.id.value : d.name;
        const machine::PlugEntry* in = nullptr;
        for (const machine::PlugEntry* e : at(path))
            if (e->peripheral == d.id) in = e;
        c.plugged = in != nullptr;
        const std::optional<VariantId> running =
            d.variants.empty() ? std::nullopt : (in && in->variant ? in->variant : d.defaultVariant);
        c.variant = running;
        for (const auto& v : d.variants) {
            if (!(c.plugged && running == v.id) && !peripheralRuns(d.id, v.id)) continue;   // left out
            VariantChoice vc{v.id, {}};
            if (auto a = before(ChoiceKey{path, d.id, v.id}, false, placeReason)) vc.available = *a;
            else if (!(c.plugged && running == v.id)) vc.available = machineSays(path, place, d, v.id, c.plugged);
            c.variants.push_back(std::move(vc));   // the choice in force follows rules 1 and 2 only
        }
        if (auto a = before(ChoiceKey{path, d.id, std::nullopt}, false, placeReason)) c.available = *a;
        else if (!c.plugged) c.available = machineSays(path, place, d, running, false);   // a detach: never refused
        return c;
    }

    void placeWalk(const PlacePath& path, const machine::PeripheralId* host, ControlState& out) {
        const machine::PlaceName& name = path.steps.back();
        const auto info = host ? cat_.place(*host, name) : cat_.place(m_.model(), name);
        if (!info || !info->place) return;   // a place nobody has
        PlaceEntry e;
        e.path = path;
        e.connector = info->place->connector;
        e.pinOut = info->place->pinOut;
        std::optional<std::string> placeReason = productSays(PlaceKey{path});
        if (placeReason) e.available = Availability{false, *placeReason};
        e.empty = ruled(ChoiceKey{path, std::nullopt, std::nullopt}, false, placeReason);
        for (const PeripheralId& id : info->fitting)
            if (const machine::PeripheralDescriptor* d = cat_.peripheral(id); d && (pluggedAt(path, id) || peripheralRuns(id, d->defaultVariant)))
                e.fitting.push_back(choiceFor(path, *info->place, *d, placeReason));   // what cannot run is left out
        out.places.push_back(std::move(e));
        // The places of what is plugged in here follow at once, depth first.
        for (const machine::PlugEntry* p : at(path)) {
            walked_.push_back(p);
            if (const machine::PeripheralDescriptor* d = cat_.peripheral(p->peripheral))
                for (const auto& sub : d->places) {
                    PlacePath next = path;
                    next.steps.push_back(sub.name);
                    placeWalk(next, &p->peripheral, out);
                }
        }
    }

    void mediaPlaces(ControlState& out) const {
        auto add = [&](const machine::MediaPlaceDescriptor& d, const PlacePath& ownerPlace,
                       std::optional<PeripheralId> owner) {
            MediaPlaceEntry e{d.id, ownerPlace, std::move(owner), d.mediumKind, d.passage, d.sides, {}};
            e.insert = ruled(InsertKey{d.id, ownerPlace});
            out.mediaPlaces.push_back(std::move(e));
        };
        for (const auto& d : m_.descriptor().mediaPlaces) add(d, {}, std::nullopt);
        for (const machine::PlugEntry* p : walked_) {   // in the order of the place walk
            const machine::PeripheralDescriptor* d = cat_.peripheral(p->peripheral);
            const auto at = std::find_if(out.places.begin(), out.places.end(),
                                         [&](const PlaceEntry& e) { return e.path == p->place; });
            if (!d || at == out.places.end()) continue;
            for (const auto& mp : d->mediaPlaces)
                if (mp.existsAt(at->pinOut)) add(mp, p->place, p->peripheral);
        }
    }

    // One paper panel when a printer of the product's list fits a place
    // the machine lists; owned by the first plugged-in printer of the walk,
    // else by the last owner while it fits a listed place.
    void panels(ControlState& out) const {
        auto isPrinter = [&](const PeripheralId& id) {
            return std::find(setup_.printers.begin(), setup_.printers.end(), id) != setup_.printers.end();
        };
        bool fits = false;
        for (const auto& p : out.places)
            for (const auto& c : p.fitting) fits = fits || isPrinter(c.id);
        if (!fits) return;
        PanelEntry panel{kPaperPanel, std::nullopt, std::nullopt};
        for (const machine::PlugEntry* p : walked_)
            if (isPrinter(p->peripheral)) {
                panel.ownerPlace = p->place;
                panel.owner = p->peripheral;
                panel.connected = true;
                break;
            }
        if (!panel.owner && lastOwner_) {
            bool lastFits = false;
            for (const auto& p : out.places)
                for (const auto& c : p.fitting) lastFits = lastFits || c.id == lastOwner_->peripheral;
            if (lastFits) {
                panel.ownerPlace = lastOwner_->place;
                panel.owner = lastOwner_->peripheral;
            }
        }
        out.panels.push_back(std::move(panel));
    }

    // The controls of each plugged-in peripheral, in the order of the place
    // walk, each owner's in its descriptor's order; then the machine's own.
    void controls(ControlState& out) const {
        for (const machine::PlugEntry* p : walked_)
            for (const auto& c : peripherals::controlsOf(m_, machine::PeripheralOwner{p->peripheral, p->place}))
                out.controls.push_back(ControlEntry{p->place, p->peripheral, c});
        out.machineControls = peripherals::machineControlsOf(m_);
    }

    void actions(ControlState& out) const {
        for (const auto* c : {&kResetAction, &kColdBootAction, &kLoadPresetAction, &kOpenAction}) {
            const bool ends = *c == kResetAction || *c == kColdBootAction;   // they end the operation
            out.actions.push_back(ActionEntry{*c, ruled(ActionKey{*c}, ends)});
        }
    }

    const machine::Machine& m_;
    const ControlSetup& setup_;
    const machine::Catalogue& cat_;
    bool runs_;
    const std::optional<PaperOwner>& lastOwner_;
    machine::Plugged plugged_;
    std::vector<const machine::PlugEntry*> walked_;   // what is plugged in, in the order of the place walk
};

} // namespace

ControlState computeControlState(const machine::Machine& m, const ControlSetup& setup, bool operationRuns,
                                 const std::optional<PaperOwner>& lastOwner) {
    return Computation(m, setup, operationRuns, lastOwner).run();
}

} // namespace calcu::control
