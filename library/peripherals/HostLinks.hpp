#pragma once
#include "machine/Capability.hpp"
#include "machine/Machine.hpp"
#include "peripherals/HostLink.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// The host links an app session holds. Used on the session's thread only, between two
// advances. A product's rules say which serial port gets which serial port
// file and when.
//
// - A link lives as long as its port: it is made when a machine with the
//   port comes (a build, an attach) and closed, its file removed, when the
//   port goes (a model switch, a detach, no machine). A program that has the
//   file open loses it then, as with a cable unplugged. A new machine with
//   the same port (Reset, Cold boot, a preset) keeps the link, so a program
//   stays connected.
// - pump() moves every byte the machine sent to the link, and what the link
//   received into the machine as far as the port takes it; the line
//   settings are never read.
// - Where there are no pseudo-terminals the factory gives no link: pump()
//   then drains what the machine sends and drops it, and the machine runs
//   anyway.

namespace calcu::peripherals {

// The serial port file of a serial port ("calcu1600-rs232c.serial"); none:
// the port gets no link.
using HostLinkRules = std::function<std::optional<std::string>(const machine::CapabilityEntry&)>;
// openHostLink's signature: `problem` takes why no link was made.
using HostLinkFactory = std::function<std::unique_ptr<HostLink>(const std::optional<std::string>& folder,
                                                                 const std::string& fileName, std::string* problem)>;

struct HostLinkStatus {
    std::string fileName;
    std::string path;        // the serial port file; empty without a link
    bool open = false;       // a pseudo-terminal is behind it
};

class HostLinks {
public:
    // folder: Paths::serialLinkFolder(). The factory: openHostLink, or a
    // test's own.
    HostLinks(HostLinkRules, std::optional<std::string> folder, HostLinkFactory = openHostLink);

    void machineChanged(machine::Machine&);   // after a build, attach, detach, replace: links by rule
    void machineGone();                       // no machine: every link closed
    void pump(machine::Machine&);             // between two advances; rebinds first
    void moveTo(std::optional<std::string> folder);
    std::vector<HostLinkStatus> status() const;
    // The problems found since the last call, one sentence each: a link
    // that could not be opened, a link whose problem() changed. For the
    // owner's app log.
    std::vector<std::string> takeProblems();

private:
    struct Link {
        std::string fileName;
        std::unique_ptr<HostLink> link;   // null: none on this platform
        machine::CapabilityId port;
        std::vector<std::uint8_t> pending;   // received, not yet taken by the port
        std::string reported;                // the link's problem() last reported
    };
    Link* find(const std::string& fileName);

    HostLinkRules rules_;
    std::optional<std::string> folder_;
    HostLinkFactory factory_;
    std::vector<Link> links_;
    std::vector<std::string> problems_;
    void noteProblems();
};

} // namespace calcu::peripherals
