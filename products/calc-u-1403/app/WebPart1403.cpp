#include "WebPart1403.hpp"

#include "Chrome1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "ShellProduct1403.hpp"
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
}

} // namespace c1403
