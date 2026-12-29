#pragma once
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>
#include <vector>

// Your own hardware for Calc-U-1600: a device on a 40-pin module slot or on
// the 60-pin system bus of a PC-1500, PC-1500A or PC-1600, written in C++
// and compiled to a shared library. This header is all a device needs.
//
//     #include "CalcuDevice.hpp"
//     namespace {
//     class Ram : public calcu::device::Device {
//         std::uint8_t ram_[0x4000]{};
//         bool read(const Cycle& c, std::uint8_t& data) override {
//             if (!c.has(Contact40::Y0) || !c.has(Contact40::DME0)) return false;
//             data = ram_[c.address];
//             return true;
//         }
//         bool write(const Cycle& c, std::uint8_t data) override { ... }
//     };
//     }
//     CALCU_DEVICE(Ram, {.name = "My RAM", .version = "1.0",
//                        .connectors = calcu::device::SlotPC1500})
//
//     c++ -std=c++20 -shared -fPIC -fvisibility=hidden -o my-ram.device.dylib my-ram.cpp
//
// (.device.so on Linux; on Windows cl /std:c++20 /LD /EHsc, .device.dll.)
//
// Rules
// - A device sees the contacts of its plug, never the machine it is in.
// - Every call comes on one thread, and host() is called on that thread
//   only. A device may run threads of its own.
// - Several instances can exist at once while devices are swapped, but only
//   one of them has power.
// - A device does nothing with files or the like before it has power.
// - Keep the class in an unnamed namespace, so that two devices with a class
//   of the same name do not get in each other's way.
//
// The binding description is docs/formats/device.md.

namespace calcu::device {

// ── The bus ─────────────────────────────────────────────────────────────

// Contacts of the 40-pin plug that carry a signal. Two names for one number:
// the PC-1500's and the PC-1600's signal there.
struct Contact40 {
    static constexpr int PU = 2;       // PC-1500; low on the PC-1600
    static constexpr int PV = 3;       // PC-1500
    static constexpr int PU_1600 = 3;  // PC-1600: bank bit 1
    static constexpr int Y0 = 4;       // PC-1500: 0000-3FFF
    static constexpr int RAM = 4;      // PC-1600: the slot is selected
    static constexpr int S4 = 5;       // PC-1500: 6000-67FF; not on the PC-1500A
    static constexpr int PVOUT = 5;    // PC-1600: bank bit 0
    static constexpr int DME0 = 6;     // PC-1500: a memory cycle in ME0
    static constexpr int MREQ = 6;     // PC-1600: a memory cycle
    static constexpr int S1 = 16;      // PC-1500: 4800-4FFF; PC-1500A: S3, 5800-5FFF
    static constexpr int S2 = 17;      // PC-1500: 5000-57FF; PC-1500A: S4, 6000-67FF
    static constexpr int S3 = 18;      // PC-1500: 5800-5FFF; PC-1500A: S5, 6800-6FFF
    static constexpr int Y2 = 19;      // PC-1500: 8000-BFFF
    static constexpr int PT = 19;      // PC-1600: bank bit 2
};

// The same for the 60-pin plug.
struct Contact60 {
    static constexpr int PT = 14;    // PC-1600: bank bit 2
    static constexpr int PU = 15;    // PC-1600: bank bit 1 while the Z-80 runs
    static constexpr int PV = 16;    // PC-1600: bank bit 0 while the Z-80 runs
    static constexpr int IORQ = 26;  // PC-1600: an I/O cycle
    static constexpr int MREQ = 49;  // PC-1600: a memory cycle
    static constexpr int DME0 = 56;  // a memory cycle in ME0 of the LH5801/LH5803
    static constexpr int DME1 = 58;  // PC-1500: a cycle in ME1
    static constexpr int ELH = 58;   // PC-1600: the LH5803 has the bus
    static constexpr int ME1 = 59;   // PC-1500: a cycle in ME1
    static constexpr int IOE = 59;   // PC-1600: an I/O cycle of the LH5803
};

// One cycle on the plug. A contact counts as set when its signal is
// asserted, whatever its voltage; address, data and read/write are not in
// `contacts`.
struct Cycle {
    std::uint64_t contacts = 0;   // bit n: contact n
    std::uint16_t address = 0;
    std::uint8_t connector = 40;  // the plug: 40 or 60
    bool forWrite = false;
    bool io = false;     // an I/O cycle of the PC-1600: address is the port
    bool debug = false;  // a debugger or loader: a read must not change
                         // anything, a write stores whatever protects the memory
    std::uint8_t reserved[2]{};

    bool has(int contact) const { return ((contacts >> contact) & 1u) != 0; }
};
static_assert(sizeof(Cycle) == 16);

enum class Power : std::int32_t {
    Off = 0,   // the machine is switched off, the plug has no supply
    On = 1,
    Lost = 2,  // a cold boot: what no battery of the device keeps is gone; Off comes before, On after
};

enum class LogLevel : std::int32_t { Debug = 0, Info = 1, Warning = 2, Error = 3 };

// ── What a device says about itself ─────────────────────────────────────

// Where it can be plugged in.
inline constexpr std::uint32_t SlotPC1500 = 1;    // the 40-pin slot of the PC-1500 and PC-1500A
inline constexpr std::uint32_t Slot1PC1600 = 2;   // Slot 1 of the PC-1600
inline constexpr std::uint32_t Slot2PC1600 = 4;   // Slot 2 of the PC-1600
inline constexpr std::uint32_t BusPC1500 = 8;     // the 60-pin bus of the PC-1500 and PC-1500A
inline constexpr std::uint32_t BusPC1600 = 16;    // the 60-pin bus of the PC-1600

// What it asks for besides read(), write() and power().
inline constexpr std::uint32_t Time = 1;     // advance()
inline constexpr std::uint32_t Snoop = 2;    // snoop(); PC-1500 and PC-1500A only
inline constexpr std::uint32_t Folder = 4;   // folder(): it works as the host drive

struct Info {
    const char* name = "";      // shown to the user, and what a preset names
    const char* version = "";
    std::uint32_t connectors = 0;
    std::uint32_t wants = 0;
};

// ── The boundary: plain C functions, generated by CALCU_DEVICE ──────────
// Nothing else crosses it, so a device and Calc-U may be built by different
// compilers. Later versions add members at the end only.

inline constexpr std::uint32_t kInterfaceVersion = 1;

struct HostTable {
    std::uint32_t size;
    std::uint32_t version;
    void* context;
    void (*setInhibit)(void* context, std::int32_t on);
    std::uint32_t (*clockHz)(void* context);
    const char* (*dataFolder)(void* context);
    void (*log)(void* context, std::int32_t level, const char* text);
};

struct DeviceTable {
    std::uint32_t size;
    std::uint32_t version;
    Info info;
    void* (*create)(const HostTable* host);   // null: it failed
    void (*destroy)(void* device);
    std::int32_t (*read)(void* device, const Cycle* cycle, std::uint8_t* data);
    std::int32_t (*write)(void* device, const Cycle* cycle, std::uint8_t data);
    void (*snoop)(void* device, const Cycle* cycle, std::uint8_t data);
    void (*advance)(void* device, std::uint32_t clocks);
    void (*power)(void* device, std::int32_t power);
    void (*folder)(void* device, const char* path);
    std::int32_t (*save)(void* device, void* sink, void (*put)(void* sink, const std::uint8_t* bytes, std::size_t count));
    std::int32_t (*restore)(void* device, const std::uint8_t* bytes, std::size_t count);
};

// The one function a device library exports.
inline constexpr const char* kEntryName = "calcuDeviceTable";
using Entry = const DeviceTable* (*)();

// ── Calc-U, as a device sees it ─────────────────────────────────────────

class Host {
public:
    explicit Host(const HostTable* t) : t_(t) {}
    // INHIBIT: while set, the system ROM of the PC-1500 (C000-FFFF) does not
    // answer, and its reads come to the device. No effect on the PC-1600.
    void setInhibit(bool on) const { t_->setInhibit(t_->context, on ? 1 : 0); }
    // The clocks per second that advance() counts.
    std::uint32_t clockHz() const { return t_->clockHz(t_->context); }
    // A folder for the device's own files (UTF-8), made if it is not there;
    // "" when there is none.
    std::string dataFolder() const { return t_->dataFolder(t_->context); }
    // A line in Calc-U's log.
    void log(LogLevel level, const std::string& text) const {
        t_->log(t_->context, static_cast<std::int32_t>(level), text.c_str());
    }

private:
    const HostTable* t_;
};

// ── The device ──────────────────────────────────────────────────────────

class Device {
public:
    using Cycle = device::Cycle;
    using Contact40 = device::Contact40;
    using Contact60 = device::Contact60;
    using Power = device::Power;
    using LogLevel = device::LogLevel;

    Device() : host_(nextHost()) {}
    virtual ~Device() = default;
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    // The CPU reads: true with `data` when the device answers.
    virtual bool read(const Cycle&, std::uint8_t& /*data*/) { return false; }
    // The CPU writes: true when the write is the device's.
    virtual bool write(const Cycle&, std::uint8_t /*data*/) { return false; }
    // A cycle this device did not answer, with the byte on the bus.
    virtual void snoop(const Cycle&, std::uint8_t /*data*/) {}
    // Emulated time went by; after each instruction, and in small steps
    // while the machine sleeps or is switched off.
    virtual void advance(std::uint32_t /*clocks*/) {}
    virtual void power(Power) {}
    // The folder the user chose (UTF-8), "" for none.
    virtual void folder(const std::string& /*path*/) {}
    // The device's whole state, for a saved machine state; false: it cannot
    // be saved, and Calc-U says so.
    virtual bool save(std::vector<std::uint8_t>& /*out*/) const { return false; }
    virtual bool restore(const std::vector<std::uint8_t>& /*in*/) { return false; }

    const Host& host() const { return host_; }

    // Used by CALCU_DEVICE: the host of the device made next.
    static const HostTable*& nextHost() {
        static const HostTable* next = nullptr;
        return next;
    }

private:
    Host host_;
};

// The generated functions. An exception ends here: it is logged, and the
// call counts as not answered.
template <class T>
struct Glue {
    static T& of(void* d) { return *static_cast<T*>(d); }

    template <class F>
    static bool guarded(const Host& host, const char* what, F&& f) noexcept {
        try {
            return f();
        } catch (const std::exception& e) {
            report(host, what, e.what());
        } catch (...) {
            report(host, what, "an unknown exception");
        }
        return false;
    }
    static void report(const Host& host, const char* what, const char* why) noexcept {
        try {
            host.log(LogLevel::Error, std::string(what) + " failed: " + why);
        } catch (...) {
        }
    }

    static void* create(const HostTable* h) {
        T* made = nullptr;
        guarded(Host(h), "Making the device", [&] {
            Device::nextHost() = h;
            made = new T();
            return true;
        });
        return made;
    }
    static void destroy(void* d) { delete static_cast<T*>(d); }
    static std::int32_t read(void* d, const Cycle* c, std::uint8_t* data) {
        return guarded(base(d).host(), "read", [&] { return base(d).read(*c, *data); });
    }
    static std::int32_t write(void* d, const Cycle* c, std::uint8_t data) {
        return guarded(base(d).host(), "write", [&] { return base(d).write(*c, data); });
    }
    static void snoop(void* d, const Cycle* c, std::uint8_t data) {
        guarded(base(d).host(), "snoop", [&] { base(d).snoop(*c, data); return true; });
    }
    static void advance(void* d, std::uint32_t clocks) {
        guarded(base(d).host(), "advance", [&] { base(d).advance(clocks); return true; });
    }
    static void power(void* d, std::int32_t p) {
        guarded(base(d).host(), "power", [&] { base(d).power(static_cast<Power>(p)); return true; });
    }
    static void folder(void* d, const char* path) {
        guarded(base(d).host(), "folder", [&] { base(d).folder(path); return true; });
    }
    static std::int32_t save(void* d, void* sink, void (*put)(void*, const std::uint8_t*, std::size_t)) {
        return guarded(base(d).host(), "save", [&] {
            std::vector<std::uint8_t> out;
            if (!base(d).save(out)) return false;
            put(sink, out.data(), out.size());
            return true;
        });
    }
    static std::int32_t restore(void* d, const std::uint8_t* bytes, std::size_t n) {
        return guarded(base(d).host(), "restore",
                       [&] { return base(d).restore(std::vector<std::uint8_t>(bytes, bytes + n)); });
    }
    // The calls go through the base class: a device may keep its functions private.
    static Device& base(void* d) { return of(d); }

    static DeviceTable table(const Info& info) {
        return DeviceTable{sizeof(DeviceTable), kInterfaceVersion, info, &create, &destroy, &read, &write,
                           &snoop, &advance, &power, &folder, &save, &restore};
    }
};

} // namespace calcu::device

#if defined(_WIN32)
#define CALCU_DEVICE_EXPORT extern "C" __declspec(dllexport)
#else
#define CALCU_DEVICE_EXPORT extern "C" __attribute__((visibility("default")))
#endif

// Once, at the end of the file: the class and its Info.
#define CALCU_DEVICE(Class, ...)                                                         \
    CALCU_DEVICE_EXPORT const calcu::device::DeviceTable* calcuDeviceTable() {           \
        static const calcu::device::DeviceTable table =                                  \
            calcu::device::Glue<Class>::table(calcu::device::Info __VA_ARGS__);          \
        return &table;                                                                   \
    }
