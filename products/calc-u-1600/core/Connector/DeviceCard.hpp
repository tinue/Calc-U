#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "CalcuDevice.hpp"
#include "ExpansionCard.hpp"
#include "SystemBusCard.hpp"
#include "machine/ProductData.hpp"
#include "media/HostDriveFolder.hpp"

// A device (device/CalcuDevice.hpp, docs/formats/device.md) on a plug: the
// card that hands each cycle's contacts to the device's functions. The core
// loads no library; it gets the functions with DeviceData from whoever did.

namespace sharp {

// The ProductData of a device's descriptor: its functions and what the host
// gives every instance.
class DeviceData final : public calcu::machine::ProductData {
public:
    using Log = std::function<void(calcu::device::LogLevel, const std::string&)>;

    std::shared_ptr<const void> library;   // keeps the functions loaded
    calcu::device::DeviceTable table{};
    std::string file;                       // where it came from, for messages
    std::function<std::string()> dataFolder;   // asked for when the device asks
    Log log;

    std::string name() const { return table.info.name; }
    std::string version() const { return table.info.version; }
};

// One instance of a device and its lines to the machine.
class DeviceInstance {
public:
    DeviceInstance(const DeviceData&, std::uint32_t clockHz);
    ~DeviceInstance();
    DeviceInstance(const DeviceInstance&) = delete;
    DeviceInstance& operator=(const DeviceInstance&) = delete;

    const std::string& name() const { return m_name; }
    const std::string& version() const { return m_version; }
    bool wants(std::uint32_t what) const { return (m_table.info.wants & what) != 0; }

    bool read(const calcu::device::Cycle&, std::uint8_t& data);
    bool write(const calcu::device::Cycle&, std::uint8_t data);
    // After every cycle on the bus; a cycle the device answered is left out.
    void snoop(const calcu::device::Cycle&, std::uint8_t data);
    void advance(std::uint32_t clocks);
    // On or off; nothing when that is what it has.
    void power(bool on);
    // A cold boot: off, and what no battery keeps is gone.
    void powerLost();
    // INHIBIT, which only a device with power can drive.
    bool inhibits() const { return m_on && m_inhibit; }

    // The host drive's folder, when the device wants one, else null.
    calcu::media::HostDriveFolder* folder() { return wants(calcu::device::Folder) ? &m_folder : nullptr; }

    // Whether its state can be saved now.
    bool canSave() const;
    void saveState(StateWriter&) const;
    void restoreState(StateReader&);

private:
    class FolderKind final : public calcu::media::HostDriveFolder {
    public:
        explicit FolderKind(DeviceInstance& d) : m_device(d) {}
        std::string folder() const override { return m_path; }
        void setFolder(const std::string& path) override;

    private:
        DeviceInstance& m_device;
        std::string m_path;
    };

    bool saved(std::vector<std::uint8_t>& out) const;

    const std::shared_ptr<const void> m_library;
    const calcu::device::DeviceTable m_table;
    const std::string m_name, m_version;
    const std::function<std::string()> m_dataFolder;
    const DeviceData::Log m_log;
    const std::uint32_t m_clockHz;
    std::string m_dataFolderText;   // what the device was given last
    calcu::device::HostTable m_host{};
    void* m_device = nullptr;   // null: it could not be made; it answers nothing
    bool m_on = false;
    bool m_inhibit = false;
    bool m_answered = false;    // the cycle on the bus now
    FolderKind m_folder{*this};
};

calcu::device::Cycle deviceCycle(const PinState&);
calcu::device::Cycle deviceCycle(const SystemBusPins&);

class SlotDeviceCard final : public ExpansionCard {
public:
    SlotDeviceCard(const DeviceData& d, std::uint32_t clockHz) : m_device(std::make_unique<DeviceInstance>(d, clockHz)) {}
    bool respondsToRead(const PinState& p, uint8_t& v) const override { return m_device->read(deviceCycle(p), v); }
    WriteResult respondsToWrite(const PinState& p, uint8_t v) override {
        return m_device->write(deviceCycle(p), v) ? WriteResult::taken() : WriteResult::ignored();
    }
    std::string moduleName() const override { return m_device->name(); }
    DeviceInstance* device() const override { return m_device.get(); }

private:
    const std::unique_ptr<DeviceInstance> m_device;
};

class BusDeviceCard final : public SystemBusCard {
public:
    BusDeviceCard(const DeviceData& d, std::uint32_t clockHz) : m_device(std::make_unique<DeviceInstance>(d, clockHz)) {}
    bool respondsToRead(const SystemBusPins& p, uint8_t& v) const override { return m_device->read(deviceCycle(p), v); }
    WriteResult respondsToWrite(const SystemBusPins& p, uint8_t v) override {
        return m_device->write(deviceCycle(p), v) ? WriteResult::taken() : WriteResult::ignored();
    }
    std::string moduleName() const override { return m_device->name(); }
    DeviceInstance* device() const override { return m_device.get(); }

private:
    const std::unique_ptr<DeviceInstance> m_device;
};

// The devices plugged into one machine, for what every one of them gets
// whatever its plug: time, power, INHIBIT and the snooped cycles. Empty in
// the usual machine, and then one flag test per access.
class DeviceSet {
public:
    bool any() const { return !m_devices.empty(); }
    bool snooping() const { return m_snooping; }
    bool inhibited() const {
        for (const DeviceInstance* d : m_devices)
            if (d->inhibits()) return true;
        return false;
    }
    // The devices on the plugs now.
    void set(std::vector<DeviceInstance*> devices, bool on);
    void elapsed(std::uint32_t clocks, bool on);
    void power(bool on);
    void powerLost();
    const std::vector<DeviceInstance*>& all() const { return m_devices; }

private:
    std::vector<DeviceInstance*> m_devices;
    bool m_snooping = false;
};

} // namespace sharp
