// `about`: the product, its version, the harness protocol's version, the
// preset format it reads, and the ROM files of the machine as built with their MD5s -- what a test report
// names so that a run can be told apart from one on another release or
// other ROMs.
#include "formats/Md5.hpp"
#include "harness/Commands.hpp"
#include "harness/HarnessHost.hpp"
#include "harness/Product.hpp"
#include "harness/Protocol.hpp"
#include "machine/Attach.hpp"
#include "machine/Catalogue.hpp"
#include "machine/Machine.hpp"
#include "parts/LibraryParts.hpp"
#include "presets/Reader.hpp"
#include "roms/RomSet.hpp"
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace calcu::harness {

namespace {

struct RomUse {
    std::string file, user, place;   // place: empty for the model's own
};

// The files of the machine as built: its model's in its variant, then each
// plugged peripheral's in its variant, each file once.
std::vector<RomUse> romsInUse(const machine::Machine& m, const machine::Catalogue& catalogue) {
    std::vector<RomUse> out;
    auto add = [&out](const std::string& file, const std::string& user, const std::string& place) {
        if (std::none_of(out.begin(), out.end(), [&](const RomUse& u) { return u.file == file; }))
            out.push_back({file, user, place});
    };
    for (const machine::RomEntry& e : m.descriptor().romsFor(m.variant())) add(e.fileName, m.model().value, {});
    for (const machine::PlugEntry& p : m.plugged().byPlace)
        if (const machine::PeripheralDescriptor* d = catalogue.peripheral(p.peripheral))
            for (const machine::RomEntry& e : d->romsFor(p.variant))
                add(e.fileName, p.peripheral.value, machine::placeText(p.place));
    return out;
}

Reply aboutCmd(CommandContext& c, parts::LibraryParts* parts) {
    if (!c.line.argText.empty()) return refusedReply("usage: about");
    const HarnessProduct& product = c.host.product();
    Value v = Value::object();
    v.set("product", std::string(product.name()));
    v.set("productWord", std::string(product.shortName()));
    v.set("version", std::string(product.version()));
    v.set("harnessVersion", std::string(kHarnessVersion));
    v.set("presetFormat", presets::kPresetFormat);
    std::vector<std::string> lines{"product: " + std::string(product.name()) + " (" + std::string(product.shortName()) + ")",
                                   "version: " + std::string(product.version()),
                                   "harness version: " + std::string(kHarnessVersion),
                                   "preset format: " + std::to_string(presets::kPresetFormat)};
    const machine::Machine* m = c.host.session().context().machine();
    Value roms = Value::array();
    if (!m) {
        v.set("model", Value());
        v.set("variant", Value());
        lines.push_back("model: none");
    } else {
        const std::optional<machine::VariantId> variant = m->variant();
        v.set("model", m->model().value);
        v.set("variant", variant ? Value(variant->value) : Value());
        lines.push_back("model: " + m->model().value + (variant ? ":" + variant->value : std::string()));
        const roms::RomSet* set = parts ? parts->control().romSet().get() : nullptr;
        for (const RomUse& u : set ? romsInUse(*m, parts->catalogue()) : std::vector<RomUse>{}) {
            const std::vector<std::uint8_t>* bytes = set->bytes(u.file);
            if (!bytes) continue;
            const std::string md5 = formats::md5Hex(*bytes);
            Value r = Value::object();
            r.set("file", u.file);
            r.set("md5", md5);
            r.set("user", u.user);
            r.set("place", u.place.empty() ? Value() : Value(u.place));
            roms.push(std::move(r));
            lines.push_back("rom " + u.file + " " + md5 + " " + u.user + (u.place.empty() ? "" : " @" + u.place));
        }
    }
    v.set("roms", std::move(roms));
    return doneReply(std::move(v), std::move(lines));
}

} // namespace

void addAboutCommand(CommandRegistry& r, parts::LibraryParts* parts) {
    r.add("about", [parts](CommandContext& c) { return aboutCmd(c, parts); },
          "about                    the product, its version, the harness version, the preset format, the machine's ROM files with their MD5s");
}

} // namespace calcu::harness
