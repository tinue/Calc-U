#pragma once
#include <string>

#include "sessions/SessionPart.hpp"
#include "shell/ModelHost.hpp"

// ── WebPart1403: what only Calc-U-1403's Web page asks for ─────────────
//
// The page is put together from the React set's shell: menus, bar,
// settings, notices and "Loading…" are drawn from the library's topics and
// send the library's commands. What is left here is the product's own:
// the requests `c1403.shell-product` (app/ShellProduct1403, app/Chrome1403)
// and `c1403.faceplate-map {model}` (the hit map, the LCD's layout). It
// lives in the app layer so that it builds and is tested natively; the Web
// engine only adds it to the session. With CALCU_WEB_TEST_AIDS (not in a
// release Web build) it also answers `c1403.display-text`, the display as
// text for the Web tests, read with the display font of the part bind()
// gave.

namespace c1403 {

class AppPart1403;

class WebPart1403 final : public calcu::sessions::SessionPart {
public:
    explicit WebPart1403(std::string version = {}) : version_(std::move(version)) {}

    void attach(calcu::sessions::SessionSetup&) override;
    // The app part whose display font `c1403.display-text` reads with; it
    // outlives this part.
    void bind(const AppPart1403& app) { app_ = &app; }

    // The shell of the page's `shell` message: the product and the settings
    // dialog of ShellProduct1403.
    calcu::shell::ModelSetup shellSetup() const;

private:
    std::string version_;
    const AppPart1403* app_ = nullptr;
};

} // namespace c1403
