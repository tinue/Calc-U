#include "WebPart1403.hpp"

#include <variant>

#include "AppPart1403.hpp"
#include "Chrome1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "ShellProduct1403.hpp"
#include "harness/DisplayText.hpp"
#include "machine/Machine.hpp"
#include "machine/Names.hpp"
#include "sessions/Args.hpp"
#include "shell/ValueForms.hpp"

namespace c1403 {

namespace sessions = calcu::sessions;
using sessions::SessionContext;
using sessions::Value;

calcu::shell::ModelSetup WebPart1403::shellSetup() const {
    calcu::shell::ModelSetup setup;
    setup.product = shellProduct(version_, "");
    setup.spec = settingsSpec(false);
    return setup;
}

void WebPart1403::attach(sessions::SessionSetup& setup) {
    // The product's data for the page with its chrome, and the faceplate's
    // hit map and LCD layout, from the tables Qt6 uses.
    setup.request(sessions::RequestName{"c1403.shell-product"}, [this](const Value&, SessionContext&) {
        return sessions::replyGiven(sessions::valuePayload(
            "c1403.shell-product", Value::object({{"product", calcu::shell::toValue(shellProduct(version_, ""))},
                                                  {"chrome", calcu::shell::toValue(chrome1403())}})));
    });
    setup.request(sessions::RequestName{"c1403.faceplate-map"}, [](const Value& a, SessionContext&) {
        const std::string name = sessions::textArg(a, "model");
        const auto* model = calcu::machine::modelNamed(catalogue(), name);
        if (!model) return sessions::replyRefused("No such model: " + name);
        const Value map = faceplateMapValue(model->model);
        if (map.isNull()) return sessions::replyRefused("The " + model->model.value + " has no faceplate here.");
        return sessions::replyGiven(sessions::valuePayload("c1403.faceplate-map", map));
    });
#ifdef CALCU_WEB_TEST_AIDS
    // The display as text, for the Web tests (the harness's `display-text`):
    // {on, rows, indicators}. A test aid: a release Web build has none.
    setup.request(sessions::RequestName{"c1403.display-text"}, [this](const Value&, SessionContext& c) {
        const calcu::machine::DisplayOutput* d = c.display();
        calcu::machine::Machine* m = c.machine();
        const auto* f = d ? std::get_if<calcu::machine::DotMatrixFrame>(&d->frame) : nullptr;
        if (!app_ || !m || !f) return sessions::replyRefused("No display to read.");
        const calcu::harness::DisplayText t =
            calcu::harness::readDotMatrix(*f, app_->displayFont(), d->indicators, m->descriptor().display.indicators);
        Value::Array rows, indicators;
        for (const std::string& r : t.rows) rows.emplace_back(r);
        for (const auto& i : t.indicators) indicators.emplace_back(i.first);
        return sessions::replyGiven(sessions::valuePayload(
            "c1403.display-text", Value::object({{"on", d->on},
                                                 {"rows", Value(std::move(rows))},
                                                 {"indicators", Value(std::move(indicators))}})));
    });
#endif
}

} // namespace c1403
