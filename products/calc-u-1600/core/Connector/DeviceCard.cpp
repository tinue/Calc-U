#include "DeviceCard.hpp"

namespace sharp {

namespace dev = calcu::device;

namespace {

template <std::size_t N>
std::uint64_t contactsOf(const bool (&pin)[N]) {
    static_assert(N <= 64);
    std::uint64_t bits = 0;
    for (std::size_t i = 1; i < N; ++i) bits |= std::uint64_t{pin[i]} << i;
    return bits;
}

} // namespace

dev::Cycle deviceCycle(const PinState& p) {
    dev::Cycle c;
    c.contacts = contactsOf(p.pin);
    c.address = p.address;
    c.connector = 40;
    c.forWrite = p.forWrite;
    c.io = p.ioWrite;
    c.debug = p.direct;
    return c;
}

dev::Cycle deviceCycle(const SystemBusPins& p) {
    dev::Cycle c;
    c.contacts = contactsOf(p.pin);
    c.address = p.address;
    c.connector = 60;
    c.forWrite = p.forWrite;
    c.io = p.pin[Contact60::kIorq];
    c.debug = p.direct;
    return c;
}

// ── DeviceInstance ──────────────────────────────────────────────────────

DeviceInstance::DeviceInstance(std::shared_ptr<const DeviceData> d, std::uint32_t clockHz)
    : m_data(std::move(d)), m_clockHz(clockHz) {
    m_host.size = sizeof m_host;
    m_host.version = dev::kInterfaceVersion;
    m_host.context = this;
    m_host.setInhibit = [](void* c, std::int32_t on) { static_cast<DeviceInstance*>(c)->m_inhibit = on != 0; };
    m_host.clockHz = [](void* c) { return static_cast<DeviceInstance*>(c)->m_clockHz; };
    m_host.dataFolder = [](void* c) {
        auto& self = *static_cast<DeviceInstance*>(c);
        self.m_dataFolderText = self.m_data->dataFolder ? self.m_data->dataFolder() : std::string();
        return self.m_dataFolderText.c_str();
    };
    m_host.log = [](void* c, std::int32_t level, const char* text) {
        const auto& self = *static_cast<DeviceInstance*>(c);
        if (self.m_data->log && text) self.m_data->log(static_cast<dev::LogLevel>(level), text);
    };
    m_device = table().create(&m_host);
    if (!m_device && m_data->log) m_data->log(dev::LogLevel::Error, "It could not be made; the plug stays without an answer.");
}

DeviceInstance::~DeviceInstance() {
    power(false);
    if (m_device) table().destroy(m_device);
}

bool DeviceInstance::read(const dev::Cycle& c, std::uint8_t& data) {
    if (!m_device) return false;
    std::uint8_t v = 0xFF;
    const bool answered = table().read(m_device, &c, &v) != 0;
    if (answered) data = v;
    if (!c.debug) m_answered = answered;
    return answered;
}

bool DeviceInstance::write(const dev::Cycle& c, std::uint8_t data) {
    if (!m_device) return false;
    const bool answered = table().write(m_device, &c, data) != 0;
    if (!c.debug) m_answered = answered;
    return answered;
}

void DeviceInstance::snoop(const dev::Cycle& c, std::uint8_t data) {
    const bool own = m_answered;
    m_answered = false;
    if (!own && m_device) table().snoop(m_device, &c, data);
}

void DeviceInstance::advance(std::uint32_t clocks) {
    if (m_device && wants(dev::Time)) table().advance(m_device, clocks);
}

void DeviceInstance::power(bool on) {
    if (on == m_on) return;
    m_on = on;
    if (m_device) table().power(m_device, static_cast<std::int32_t>(on ? dev::Power::On : dev::Power::Off));
}

void DeviceInstance::powerLost() {
    power(false);
    if (m_device) table().power(m_device, static_cast<std::int32_t>(dev::Power::Lost));
}

void DeviceInstance::FolderKind::setFolder(const std::string& path) {
    m_path = path;
    if (m_device.m_device) m_device.table().folder(m_device.m_device, path.c_str());
}

bool DeviceInstance::saved(std::vector<std::uint8_t>& out) const {
    if (!m_device) return true;
    return table().save(m_device, &out, [](void* sink, const std::uint8_t* bytes, std::size_t n) {
               auto& v = *static_cast<std::vector<std::uint8_t>*>(sink);
               v.insert(v.end(), bytes, bytes + n);
           }) != 0;
}

bool DeviceInstance::canSave() const {
    std::vector<std::uint8_t> ignored;
    return saved(ignored);
}

void DeviceInstance::saveState(StateWriter& w) const {
    std::vector<std::uint8_t> bytes;
    saved(bytes);   // canSave() was asked before
    w(name())(version())(m_on)(m_inhibit)(bytes);
}

void DeviceInstance::restoreState(StateReader& r) {
    std::string savedName, savedVersion;
    bool on = false, inhibit = false;
    std::vector<std::uint8_t> bytes;
    r(savedName)(savedVersion)(on)(inhibit)(bytes);
    if (!r.ok()) return;
    if (savedName != name() || savedVersion != version()) {
        r.fail("The state was saved with " + savedName + " " + savedVersion + ", and this is " + name() + " " + version() + ".");
        return;
    }
    // The device's own state says what it does with or without power.
    m_on = on;
    m_answered = false;
    if (m_device && !table().restore(m_device, bytes.data(), bytes.size()))
        r.fail("The device " + name() + " did not take its state back.");
    m_inhibit = inhibit;
}

// ── DeviceSet ───────────────────────────────────────────────────────────

void DeviceSet::set(std::vector<DeviceInstance*> devices, bool on) {
    m_devices = std::move(devices);
    m_snooping = false;
    for (DeviceInstance* d : m_devices) m_snooping = m_snooping || d->wants(dev::Snoop);
    power(on);
}

void DeviceSet::elapsed(std::uint32_t clocks, bool on) {
    for (DeviceInstance* d : m_devices) {
        d->power(on);
        d->advance(clocks);
    }
}

void DeviceSet::power(bool on) {
    for (DeviceInstance* d : m_devices) d->power(on);
}

void DeviceSet::powerLost() {
    for (DeviceInstance* d : m_devices) d->powerLost();
}

} // namespace sharp
