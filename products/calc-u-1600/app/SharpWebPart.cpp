#include "app/SharpWebPart.hpp"
#include "app/SharpChrome.hpp"

#include <filesystem>
#include <fstream>

#include "Connector/PrintableBytes.hpp"
#include "Display/DisplayOutputText.hpp"
#include "Utf8.hpp"
#include "app/ModuleYamlDump.hpp"
#include "app/SharpShellProduct.hpp"
#include "app/Text.hpp"
#include "files/Files.hpp"
#include "sessions/Args.hpp"
#include "shell/ValueForms.hpp"

namespace cu1600 {

namespace sessions = calcu::sessions;
using sessions::CommandOutcome;
using sessions::Done;
using sessions::Refused;
using sessions::SessionContext;
using sessions::Value;
using sessions::bytesArg;
using sessions::textArg;

namespace {

Done result(std::string_view kind, Value v) { return Done{sessions::valuePayload(kind, std::move(v))}; }

Value strings(const std::vector<std::string>& items) {
    Value::Array out;
    for (const auto& s : items) out.emplace_back(s);
    return Value(std::move(out));
}

} // namespace

SharpWebPart::SharpWebPart(SharpAppPart& app, std::string uploadsDir)
    : m_app(app), m_uploadsDir(std::move(uploadsDir)) {}

SharpWebPart::~SharpWebPart() = default;

calcu::shell::ModelSetup SharpWebPart::shellSetup() const {
    calcu::shell::ModelSetup setup;
    setup.product = shellProduct({}, {}, false);
    setup.spec = settingsSpec(false, false);
    return setup;
}

void SharpWebPart::attach(sessions::SessionSetup& setup) {
    m_printer = &setup.streamTopic(topics::kWebPrinter, sessions::History::None);

    using H = sessions::SessionSetup::Handler;
    auto cmd = [&setup](const char* name, H h) { setup.command(sessions::CommandName{name}, std::move(h)); };
    auto req = [&setup](const char* name, sessions::SessionSetup::RequestHandler h) {
        setup.request(sessions::RequestName{name}, std::move(h));
    };

    // ── The shell ───────────────────────────────────────────────────────
    // The product's data for the page (its help address, the uploads'
    // accept list) with its chrome (SharpChrome), and the
    // faceplate's hit map and LCD layout, from the tables Qt6 uses.
    req("c1600.shell-product", [](const Value&, SessionContext&) {
        return sessions::replyGiven(
            sessions::valuePayload("c1600.shell-product", Value::object({{"product", calcu::shell::toValue(shellProduct({}, {}, false))},
                                                         {"chrome", calcu::shell::toValue(sharpChrome())}})));
    });
    req("c1600.faceplate-map", [](const Value& a, SessionContext&) {
        const auto model = sharpModel(textArg(a, "model"));
        if (!model) return sessions::replyRefused("No such model: " + textArg(a, "model"));
        return sessions::replyGiven(sessions::valuePayload("c1600.faceplate-map", faceplateMapValue(*model)));
    });

    // ── Opening files ───────────────────────────────────────────────────
    // A drop, Load Preset… and Import Media… go through the library
    // (`open` with the uploads folder for several files,
    // `media.import`); the page sends no `c1600.upload`. It writes one file
    // into the uploads folder and replies its path; the Web tests hand a
    // preset over with it (`session.spec.js`). A test aid: only with
    // CALCU_WEB_TEST_AIDS, so a release Web build (`build.sh --release`)
    // has none.
#ifdef CALCU_WEB_TEST_AIDS
    cmd("c1600.upload", [this](const Value& a, SessionContext&) -> CommandOutcome {
        const std::string path = m_uploadsDir + "/" + calcu::files::fromPath(calcu::files::toPath(textArg(a, "name")).filename());
        std::error_code ec;
        std::filesystem::create_directories(calcu::files::toPath(m_uploadsDir), ec);
        const std::vector<std::uint8_t> b = bytesArg(a, "bytes").value_or(std::vector<std::uint8_t>{});
        std::ofstream out(calcu::files::toPath(path), std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
        if (!out) return Refused{"The file could not be written: " + path};
        return result("c1600.path", Value(path));
    });
#endif
    // Load Program…: the page sends the library's `open` and
    // program commands (opening/ProgramPart).

    // ── The INSPECTOR's Module YAML (its views are the library's
    // `inspector-menu` and `inspector-view`) ─────────────────────────────
    req("c1600.module-yaml", [this](const Value&, SessionContext&) {
        return sessions::replyGiven(sessions::valuePayload("c1600.module-yaml", strings(moduleYamlDump(m_app))));
    });

    // ── Copy Screen ─────────────────────────────────────────────────────
    req("c1600.screen-image", [this](const Value&, SessionContext& c) {
        const calcu::machine::DisplayOutput* d = c.display();
        if (!d) return sessions::replyRefused("No machine is running.");
        if (!m_app.hasScreenImage()) return sessions::replyRefused(kNoScreenSize);
        const GrayImage image = m_app.screenImage(*d);
        LcdText t;
        return sessions::replyGiven(sessions::valuePayload("c1600.screen-image",
                                            Value::object({{"width", image.width},
                                                           {"height", image.height},
                                                           {"dpi", image.dpi},
                                                           {"pixels", Value(Value::Bytes(image.pixels))},
                                                           {"text", m_app.lcdText(*d, &t) ? t.plainText() : std::string()}})));
    });
#ifdef CALCU_WEB_TEST_AIDS
    // The display as text, for the Web tests (the harness's `display-text`):
    // {on, rows, indicators, text}; a test aid, as `c1600.upload`.
    req("c1600.display-text", [this](const Value&, SessionContext& c) {
        const calcu::machine::DisplayOutput* d = c.display();
        LcdText t;
        if (!d || !m_app.lcdText(*d, &t)) return sessions::replyRefused("No display to read.");
        return sessions::replyGiven(sessions::valuePayload("c1600.display-text",
                                            Value::object({{"on", t.poweredOn},
                                                           {"rows", strings(t.rows)},
                                                           {"indicators", strings(t.status)},
                                                           {"text", t.text()}})));
    });
#endif
}

void SharpWebPart::afterCall(SessionContext&, calcu::pacing::WallTime) { printer(); }

void SharpWebPart::printer() {
    if (!m_app.ce158Attached()) return;
    const std::vector<std::uint8_t> b = m_app.drainCE158PrinterOutput();
    if (b.empty()) return;
    m_printer->append(sessions::valuePayload("c1600.printer", Value::object({{"bytes", Value(Value::Bytes(b))},
                                                              {"text", printableBytes(b.data(), b.size())}})));
}

} // namespace cu1600
