#include "harness/DapServeAddOn.hpp"

#include <utility>

#include "dap/DapPart.hpp"
#ifdef CALCU_ATTACH
#include "harness/attach/LocalStream.hpp"
#endif

namespace calcu::harness {

DapServeAddOn::DapServeAddOn(std::function<dap::DapPart*()> part) : partOf_(std::move(part)) {}
DapServeAddOn::~DapServeAddOn() = default;

std::string_view DapServeAddOn::help() const {
    return "accept a debugger (DAP, VS Code) on 127.0.0.1:<port>; emulated time passes, unpaced, while it has "
           "the machine running. A scenario that pauses by a breakpoint repeats exactly, one that pauses by hand "
           "does not.";
}

std::optional<std::string> DapServeAddOn::start(std::string_view value, sessions::AppSession&, ServeLoop loop) {
    part_ = partOf_();
    if (!part_) return std::string("The DAP server is not in this build.");
#ifdef CALCU_ATTACH
    const std::string text(value);
    long port = -1;
    if (!text.empty() && text.size() <= 6 && text.find_first_not_of("0123456789") == std::string::npos) port = std::stol(text);
    if (std::optional<std::string> refused = part_->setRunPort(port)) return *refused;
    loop_ = std::move(loop);
    part_->setTransport(this);
    if (!part_->status().client && part_->status().status.rfind("Listening", 0) != 0) {
        const std::string why = part_->status().status;
        part_->setTransport(nullptr);
        return why;   // "Port <port> not available: <why>"
    }
    return std::nullopt;
#else
    (void)value;
    (void)loop;
    return std::string("The DAP server is not in this build.");   // no attach in this build
#endif
}

bool DapServeAddOn::wantsTime() const { return part_ && part_->wantsTime(); }

void DapServeAddOn::stop() {
#ifdef CALCU_ATTACH
    if (part_) part_->setTransport(nullptr);
#endif
    part_ = nullptr;
}

#ifdef CALCU_ATTACH
std::optional<std::string> DapServeAddOn::listen(std::uint16_t port, std::string busy) {
    close();
    stream_ = std::make_unique<LocalStream>(
        [this](StreamEvent e) {
            if (loop_.post) loop_.post([this, e = std::move(e)]() mutable { arrived(std::move(e)); });
        },
        port, std::move(busy));
    const LocalStream::Opened o = stream_->open();
    if (!o.ok) {
        stream_.reset();
        return o.problem;
    }
    return std::nullopt;
}

void DapServeAddOn::close() {
    stream_.reset();
    client_ = 0;
}

void DapServeAddOn::send(std::string bytes) {
    if (stream_ && client_) stream_->write(client_, std::move(bytes));
}

void DapServeAddOn::dropClient() {
    if (stream_ && client_) stream_->close(client_);
    client_ = 0;
}

void DapServeAddOn::arrived(StreamEvent e) {
    if (!part_) return;
    switch (e.kind) {
    case StreamEvent::Kind::Connected:
        client_ = e.client;
        part_->take(dap::DapInput{dap::DapInput::Kind::Connected, {}});
        break;
    case StreamEvent::Kind::Bytes:
        if (e.client == client_) part_->take(dap::DapInput{dap::DapInput::Kind::Bytes, std::move(e.bytes)});
        break;
    case StreamEvent::Kind::Disconnected:
        if (e.client != client_) break;   // one the part sent away already
        client_ = 0;
        part_->take(dap::DapInput{dap::DapInput::Kind::Disconnected, {}});
        break;
    }
}
#else
// No attach in this build: start() refuses, so the part never listens here.
std::optional<std::string> DapServeAddOn::listen(std::uint16_t, std::string) { return std::string("no attach in this build"); }
void DapServeAddOn::close() {}
void DapServeAddOn::send(std::string) {}
void DapServeAddOn::dropClient() {}
#endif

void DapServeAddOn::quitProgram() {
    if (loop_.quit) loop_.quit();   // the run ends after this request (exit 0)
}

} // namespace calcu::harness
