// The device of the tests (device_tests.cpp): it records what comes over its
// plug and shows it in registers at 9000-90FF, for a processor and, without
// any effect, for a debugger.
#include "CalcuDevice.hpp"

#include <array>
#include <stdexcept>

namespace {

namespace dev = calcu::device;

class Probe : public dev::Device {
    // Registers: 00 counts the processor's reads of 01; 01 records the cycle;
    // 02 the last Power; 03 cold boots; 04 emulated time has passed; 05 the last
    // byte seen at 7000-77FF; 08-0F the contacts of the recorded cycle, low
    // byte first; 10 the plug; 11 the length of the data folder's name.
    // Writes: 20 INHIBIT; 21 throws; 22 no save(); 30-3F keep a byte.
    std::array<std::uint8_t, 0x100> reg_{};
    bool inhibit_ = false;

    static bool mine(const Cycle& c) {
        const bool memory = c.connector == 40 ? c.has(Contact40::DME0)   // MREQ on the PC-1600
                                              : c.has(Contact60::DME0) || c.has(Contact60::MREQ);
        return memory && (c.address & 0xFF00) == 0x9000;
    }
    bool read(const Cycle& c, std::uint8_t& data) override {
        if (inhibit_ && c.address >= 0xC000) {
            data = static_cast<std::uint8_t>(c.address);
            return true;
        }
        if (!mine(c)) return false;
        const std::uint8_t r = static_cast<std::uint8_t>(c.address);
        if (r == 0x01 && !c.debug) {
            ++reg_[0x00];
            for (int i = 0; i < 8; ++i) reg_[static_cast<std::size_t>(8 + i)] = static_cast<std::uint8_t>(c.contacts >> (8 * i));
            reg_[0x10] = c.connector;
            reg_[0x11] = static_cast<std::uint8_t>(host().dataFolder().size());
        }
        data = reg_[r];
        return true;
    }
    bool write(const Cycle& c, std::uint8_t data) override {
        if (!mine(c)) return false;
        const std::uint8_t r = static_cast<std::uint8_t>(c.address);
        if (r == 0x20) {
            inhibit_ = data != 0;
            host().setInhibit(inhibit_);
        }
        if (r == 0x21) throw std::runtime_error("asked to");
        if (r >= 0x20 && r < 0x40) reg_[r] = data;
        return true;
    }
    void snoop(const Cycle& c, std::uint8_t data) override {
        if (c.forWrite && c.address >= 0x7000 && c.address < 0x7800) reg_[0x05] = data;
    }
    void advance(std::uint32_t clocks) override {
        if (clocks > 0) reg_[0x04] = 1;
    }
    void power(Power p) override {
        reg_[0x02] = static_cast<std::uint8_t>(p);
        if (p == Power::Lost) ++reg_[0x03];
    }
    bool save(std::vector<std::uint8_t>& out) const override {
        if (reg_[0x22] != 0) return false;
        out.assign(reg_.begin(), reg_.end());
        return true;
    }
    bool restore(const std::vector<std::uint8_t>& in) override {
        if (in.size() != reg_.size()) return false;
        std::copy(in.begin(), in.end(), reg_.begin());
        inhibit_ = reg_[0x20] != 0;
        return true;
    }
};

#if defined(PROBE_FOLDER)   // one that also works with a folder
constexpr const char* kName = "Folder probe";
constexpr std::uint32_t kFolder = dev::Folder;
#else
constexpr const char* kName = "Probe";
constexpr std::uint32_t kFolder = 0;
#endif
constexpr dev::Info kInfo{.name = kName, .version = "1.0",
                          .connectors = dev::SlotPC1500 | dev::Slot1PC1600 | dev::Slot2PC1600 | dev::BusPC1500 | dev::BusPC1600,
                          .wants = dev::Time | dev::Snoop | kFolder};

} // namespace

#if defined(PROBE_VERSION)
// As a device for a later version of the interface would be.
CALCU_DEVICE_EXPORT const dev::DeviceTable* calcuDeviceTable() {
    static const dev::DeviceTable table = [] {
        dev::DeviceTable t = dev::Glue<Probe>::table(kInfo);
        t.version = PROBE_VERSION;
        return t;
    }();
    return &table;
}
#else
CALCU_DEVICE(Probe, (kInfo))
#endif
