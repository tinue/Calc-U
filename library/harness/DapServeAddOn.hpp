#pragma once
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "dap/DapTransport.hpp"
#include "harness/ServeAddOn.hpp"

namespace calcu::dap {
class DapPart;
}
namespace calcu::harness {
class LocalStream;
struct StreamEvent;
} // namespace calcu::harness

// ---- `serve --dap <port>` ----
//
// The DAP server of the harness's session (the library parts' DapPart) on
// attach's one-client listener (LocalStream; built where attach is).
// What the stream's I/O thread gets is posted into the serve loop and handed
// to the part there. The add-on exists before a run; it reaches the part of
// the run it is started in. Never on the Web.

namespace calcu::harness {

class DapServeAddOn final : public ServeAddOn, public dap::DapTransport {
public:
    explicit DapServeAddOn(std::function<dap::DapPart*()> part);
    ~DapServeAddOn();
    std::string_view option() const override { return "--dap"; }
    std::string_view help() const override;
    std::optional<std::string> start(std::string_view value, sessions::AppSession&, ServeLoop loop) override;
    bool wantsTime() const override;
    void stop() override;

    // ---- dap::DapTransport, on the loop's thread ----
    std::optional<std::string> listen(std::uint16_t port, std::string busy) override;
    void close() override;
    void send(std::string bytes) override;
    void dropClient() override;
    void quitProgram() override;

private:
#ifdef CALCU_ATTACH
    void arrived(StreamEvent e);
    std::unique_ptr<LocalStream> stream_;
    std::uint64_t client_ = 0;
#endif
    ServeLoop loop_;
    std::function<dap::DapPart*()> partOf_;
    dap::DapPart* part_ = nullptr;
};

} // namespace calcu::harness
