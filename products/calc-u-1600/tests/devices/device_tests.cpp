// The compiled devices: the loader (app/devices/DeviceLibrary), the test
// device (probe/) on each plug, and the PC-1500's host drive
// (devices/hostdrive-1500/) through the harness, all loaded as the app loads
// them.
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "SharpTestSupport.hpp"
#include "app/devices/DeviceLibrary.hpp"
#include "files/Files.hpp"
#include "harness/HarnessRun.hpp"
#include "media/HostDrive.hpp"
#include "media/MediaTopics.hpp"

using namespace harnesstest;
using calcu::testing::TempFolder;
using cu1600::DeviceLibrary;
using cu1600::HostSystem;
namespace dev = calcu::device;

namespace {

const fs::path kProbes = PROBES_DIR;

std::string probeFile() { return (kProbes / ("good/probe" + cu1600::deviceSuffix(cu1600::thisSystem()))).generic_string(); }

std::string bytesOf(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
void writeBytes(const fs::path& p, const std::string& bytes) { std::ofstream(p, std::ios::binary) << bytes; }

// A catalogue with the test device in it.
struct Loaded {
    calcu::machine::Catalogue catalogue = sharptest::catalogueWithModules();
    DeviceLibrary devices{catalogue, [](const std::string& name) { return "/data/" + name; }};
    DeviceLibrary::Loaded probe = devices.add(probeFile());
    calcu::machine::PeripheralRequest request(const char* place) const { return sharptest::moduleRequest("Probe", place); }
};

calcu::harness::RunOptions withProbe(const char* folder = "good") {
    calcu::harness::RunOptions o;
    o.devices = (kProbes / folder).generic_string();
    return o;
}

// The text in the reply of display-text, without the indicators.
std::string display(Run& r) {
    std::string text = r.line("display-text");
    const auto from = text.find('\n');
    const auto to = text.find("\nindicators:");
    if (from == std::string::npos || to == std::string::npos) return text;
    text = text.substr(from + 1, to - from - 1);
    while (!text.empty() && text.back() == ' ') text.pop_back();
    return text.substr(std::min(text.find_first_not_of(' '), text.size()));
}

// CL, the line, ENTER; the display when it is done.
std::string typed(Run& r, const std::string& line, const char* wait = "wait") {
    r.line("key cl");
    CHECK(starts(r.line("type " + line), "done"));
    r.line(wait);
    return display(r);
}

// A PC-1500 with the host drive on `folder`, at the prompt in PRO mode.
bool startHostDrive(Run& r, const fs::path& scratch, const fs::path& folder, const std::string& model,
                    const std::string& more = {}) {
    const fs::path preset = scratch / "t.pc1500";
    writeBytes(preset, "format-version: 2\nmodel: " + model + "\nhost-drive: { folder: \"" + folder.generic_string() + "\" }\n" + more +
                           "keys:\n  - key: cl\n  - type: NEW0\n");
    const std::string reply = r.line("preset " + preset.generic_string());
    if (!starts(reply, "done")) std::fprintf(stderr, "  %s", reply.c_str());
    r.line("wait");
    return starts(reply, "done");
}

} // namespace

// ── The loader ───────────────────────────────────────────────────────────

TEST(device_file_names) {
    CHECK(cu1600::isDeviceFile("a/card.device"));
    CHECK(cu1600::isDeviceFile("card.device.so"));
    CHECK(cu1600::isDeviceFile("card.device.dll"));
    CHECK(!cu1600::isDeviceFile("card.dylib"));
    CHECK(!cu1600::isDeviceFile("card.module.yaml"));
    for (const char* written : {"x/card", "x/card.device", "x/card.device.so", "x/card.device.dylib", "x/card.device.dll"}) {
        CHECK_EQ(cu1600::deviceFileFor(written, HostSystem::Windows), std::string("x/card.device.dll"));
        CHECK_EQ(cu1600::deviceFileFor(written, HostSystem::MacOS), std::string("x/card.device.dylib"));
        CHECK_EQ(cu1600::deviceFileFor(written, HostSystem::Linux), std::string("x/card.device.so"));
    }
}

TEST(device_loads_once) {
    Loaded l;
    CHECK_EQ(l.probe.problem, std::string());
    CHECK(l.probe.id && l.probe.id->value == "Probe");
    const auto* d = l.catalogue.peripheral(calcu::machine::PeripheralId{"Probe"});
    CHECK(d != nullptr);
    const std::size_t count = l.catalogue.peripherals().size();
    const DeviceLibrary::Loaded again = l.devices.add(probeFile());
    CHECK(again.id && again.id->value == "Probe");
    l.devices.addFolder((kProbes / "good").generic_string());
    CHECK_EQ(l.catalogue.peripherals().size(), count);
    CHECK(l.devices.takeLog().empty());
}

TEST(device_folder_passes_over_what_is_no_device) {
    TempFolder folder("calcu-device-test");
    for (const auto& f : fs::directory_iterator(kProbes / "bad"))
        if (cu1600::isDeviceFile(f.path().generic_string())) fs::copy_file(f.path(), folder.path() / f.path().filename());
    writeBytes(folder.path() / ("broken" + cu1600::deviceSuffix(cu1600::thisSystem())), "not a library");
    writeBytes(folder.path() / "other.txt", "x");
    Loaded l;
    const std::size_t count = l.catalogue.peripherals().size();
    l.devices.addFolder(folder.str());
    CHECK_EQ(l.catalogue.peripherals().size(), count);
    const auto log = l.devices.takeLog();
    CHECK_EQ(log.size(), std::size_t{4});
    if (log.size() != 4) return;
    for (const auto& line : log) CHECK(line.first == dev::LogLevel::Warning);
    // By file name: broken, later-version, no-entry, same-name.
    CHECK(has(log[0].second, "cannot be loaded"));
    CHECK(has(log[1].second, "version 99 of the device interface"));
    CHECK(has(log[2].second, "it is no Calc-U device"));
    CHECK(has(log[3].second, "there is already a device named Probe"));
    l.devices.addFolder((folder.path() / "nowhere").generic_string());   // no folder, no devices
    CHECK(l.devices.takeLog().empty());
}

TEST(device_table_is_checked) {
    Loaded l;
    const auto* data = dynamic_cast<const sharp::DeviceData*>(l.catalogue.peripheral(*l.probe.id)->productData.get());
    CHECK(data != nullptr);
    if (!data) return;
    dev::DeviceTable t = data->table;
    t.info.name = "a/b";
    CHECK(has(l.devices.addTable(t, "f").problem, "cannot be used"));
    t.info.name = "Two";
    t.info.connectors = 0;
    CHECK(has(l.devices.addTable(t, "f").problem, "it fits no connector"));
    t.info.connectors = dev::SlotPC1500;
    t.read = nullptr;
    CHECK(has(l.devices.addTable(t, "f").problem, "a function is missing"));
    t.read = data->table.read;
    t.size -= 8;
    CHECK(has(l.devices.addTable(t, "f").problem, "too short"));
    t.size += 8;
    CHECK(l.devices.addTable(t, "f").id.has_value());
}

// ── On the plugs ─────────────────────────────────────────────────────────

TEST(device_in_the_pc1500_slot) {
    SKIP_UNLESS(sharptest::haveModelRoms("PC-1500A"), "the ROMs are not fetched");
    Loaded l;
    auto m = sharptest::bootedSharp(l.catalogue, "PC-1500A", {l.request("slot-1")});
    CHECK(m != nullptr);
    if (!m) return;
    auto& mem = sharp::pc1500Of(*m)->memory();
    // A debugger's look records nothing.
    const std::uint8_t before = mem.peek(0x9000);
    mem.peek(0x9001);
    CHECK_EQ(int(mem.peek(0x9000)), int(before));
    mem.readME0(0x9001);
    CHECK_EQ(int(mem.peek(0x9000)), before + 1);
    std::uint64_t contacts = 0;
    for (int i = 7; i >= 0; --i) contacts = contacts << 8 | mem.peek(static_cast<std::uint16_t>(0x9008 + i));
    const auto on = [&](int contact) { return ((contacts >> contact) & 1) != 0; };
    CHECK(on(dev::Contact40::DME0));
    CHECK(on(dev::Contact40::Y2));
    CHECK(!on(dev::Contact40::Y0));
    CHECK_EQ(int(mem.peek(0x9010)), 40);
    CHECK_EQ(int(mem.peek(0x9011)), int(std::string("/data/Probe").size()));
    // Power, time, the cycles of the internal memory.
    CHECK_EQ(int(mem.peek(0x9002)), int(dev::Power::On));
    CHECK(mem.peek(0x9003) >= 1);
    CHECK_EQ(int(mem.peek(0x9004)), 1);
    mem.writeME0(0x7650, 0x5A);
    CHECK_EQ(int(mem.peek(0x9005)), 0x5A);
    mem.writeME0(0x9030, 0x77);
    CHECK_EQ(int(mem.readME0(0x9030)), 0x77);
    // INHIBIT: the device answers for the system ROM.
    const std::uint8_t rom = mem.readME0(0xC012);
    mem.writeME0(0x9020, 1);
    CHECK_EQ(int(mem.readME0(0xC012)), 0x12);
    mem.writeME0(0x9020, 0);
    CHECK_EQ(int(mem.readME0(0xC012)), int(rom));
    // An exception ends in the log.
    l.devices.takeLog();
    mem.writeME0(0x9021, 1);
    const auto log = l.devices.takeLog();
    CHECK_EQ(log.size(), std::size_t{1});
    if (!log.empty()) CHECK_EQ(log[0].second, std::string("Probe: write failed: asked to"));
}

TEST(device_on_the_pc1500_bus) {
    SKIP_UNLESS(sharptest::haveModelRoms("PC-1500"), "the ROMs are not fetched");
    Loaded l;
    auto m = sharptest::bootedSharp(l.catalogue, "PC-1500", {l.request(sharp::kBusDevicePlace)});
    CHECK(m != nullptr);
    if (!m) return;
    auto& mem = sharp::pc1500Of(*m)->memory();
    const std::uint8_t before = mem.peek(0x9000);
    mem.peek(0x9001);
    CHECK_EQ(int(mem.peek(0x9000)), int(before));
    mem.readME0(0x9001);
    CHECK_EQ(int(mem.peek(0x9000)), before + 1);
    CHECK_EQ(int(mem.peek(0x9010)), 60);
    CHECK_EQ(int(mem.peek(0x900F)) & 1, 1);   // contact 56, DME0
    mem.writeME0(0x9030, 0x42);
    CHECK_EQ(int(mem.readME0(0x9030)), 0x42);
    CHECK_EQ(int(mem.peek(0x9002)), int(dev::Power::On));
    CHECK_EQ(int(mem.peek(0x9004)), 1);
}

TEST(device_on_the_pc1600) {
    SKIP_UNLESS(sharptest::haveModelRoms("PC-1600"), "the ROMs are not fetched");
    for (const char* where : {"slot-1", "slot-2", sharp::kBusDevicePlace}) {
        Loaded l;
        std::string refusal;
        auto m = sharptest::buildSharp(l.catalogue, "PC-1600", std::nullopt, {l.request(where)}, &refusal);
        CHECK_EQ(refusal, std::string());
        CHECK(m != nullptr);
        if (!m) continue;
        sharptest::boot(*m);
        CHECK(!sharptest::switchedOff(*m));
        const auto& all = sharp::pc1600Of(*m)->memory().devices().all();
        CHECK_EQ(all.size(), std::size_t{1});
        if (all.size() != 1) continue;
        // Straight at the plug: which bank reaches it is the machine's matter.
        dev::Cycle c;
        c.connector = where[0] == 's' ? 40 : 60;
        c.contacts = std::uint64_t{1} << (c.connector == 40 ? dev::Contact40::MREQ : dev::Contact60::MREQ);
        c.debug = true;
        const auto reg = [&](int r) {
            c.address = static_cast<std::uint16_t>(0x9000 + r);
            std::uint8_t data = 0xEE;
            CHECK(all[0]->read(c, data));
            return int(data);
        };
        CHECK_EQ(reg(0x02), int(dev::Power::On));
        CHECK(reg(0x03) >= 1);
        CHECK_EQ(reg(0x04), 1);
    }
}

// ── Preset, harness, machine state ───────────────────────────────────────

TEST(device_by_name_and_by_file) {
    SKIP_UNLESS(romsPresent(), "the ROMs are not fetched");
    TempFolder folder("calcu-device-test");
    {
        Run r(withProbe());
        CHECK(starts(r.line("model PC-1500A"), "done"));
        CHECK_EQ(r.line("attach slot-1 Probe"), std::string("done\n"));
        CHECK(has(r.line("capabilities"), "Probe"));
        CHECK_EQ(r.line("detach slot-1"), std::string("done\n"));
        CHECK_EQ(r.line("attach bus-device Probe"), std::string("done\n"));
    }
    Run r;   // without the folder: only by its file
    CHECK(starts(r.line("model PC-1500A"), "done"));
    CHECK(starts(r.line("attach slot-1 Probe"), "refused"));
    CHECK(has(r.line("attach slot-1 file:" + (folder.path() / "none.device").generic_string()), "cannot be opened"));
    CHECK_EQ(r.line("attach slot-1 file:" + (kProbes / "good/probe").generic_string()), std::string("done\n"));
    fs::copy_file(probeFile(), folder.path() / fs::path(probeFile()).filename());
    // Relative to the preset, without the system's suffix.
    Run p;
    writeBytes(folder.path() / "a.pc1500a", "format-version: 2\nmodel: PC-1500A\nslot-1: { file: probe.device }\n");
    CHECK(starts(p.line("preset " + (folder.path() / "a.pc1500a").generic_string()), "done"));
    CHECK(has(p.line("capabilities"), "Probe"));
    writeBytes(folder.path() / "b.pc1500a", "format-version: 2\nmodel: PC-1500A\nbus-device: { name: Probe }\n");
    CHECK(starts(p.line("preset " + (folder.path() / "b.pc1500a").generic_string()), "done"));
    writeBytes(folder.path() / "c.pc1500a", "format-version: 2\nmodel: PC-1500A\nslot-1: { file: none.device }\n");
    CHECK(has(p.line("preset " + (folder.path() / "c.pc1500a").generic_string()), "line 3: The device"));
}

TEST(device_in_a_machine_state) {
    SKIP_UNLESS(romsPresent(), "the ROMs are not fetched");
    TempFolder folder("calcu-device-test");
    const std::string state = (folder.path() / "s.state").generic_string();
    {
        Run r(withProbe());
        CHECK(starts(r.line("model PC-1500A"), "done"));
        CHECK_EQ(r.line("attach slot-1 Probe"), std::string("done\n"));
        sharp::pc1500Of(*r.machine())->memory().writeME0(0x9033, 0x99);
        CHECK_EQ(r.line("state-save " + state), std::string("done\n"));
        sharp::pc1500Of(*r.machine())->memory().writeME0(0x9022, 1);
        const std::string refused = r.line("state-save " + (folder.path() / "t.state").generic_string());
        CHECK(starts(refused, "refused"));
        CHECK(has(refused, "Probe"));
    }
    Run r(withProbe());
    CHECK(starts(r.line("model PC-1500A"), "done"));
    CHECK_EQ(r.line("attach slot-1 Probe"), std::string("done\n"));
    CHECK_EQ(r.line("state-restore " + state), std::string("done\n"));
    CHECK_EQ(int(sharp::pc1500Of(*r.machine())->memory().peek(0x9033)), 0x99);
}

// ── The PC-1500's host drive ─────────────────────────────────────────────

TEST(host_drive_1500_programs) {
    SKIP_UNLESS(romsPresent(), "the ROMs are not fetched");
    for (const char* model : {"PC-1500:A01", "PC-1500:A03", "PC-1500:A04", "PC-1500A"}) {
        TempFolder scratch("calcu-hostdrive-test");
        const fs::path folder = scratch.path() / "files";
        fs::create_directories(folder / "SUB");
        writeBytes(scratch.path() / "OUTSIDE", "x");
        Run r;
        if (!startHostDrive(r, scratch.path(), folder, model)) {
            CHECK(false);
            continue;
        }
        typed(r, "10 PRINT \"HELLO\"");
        typed(r, "20 END");
        CHECK_EQ(typed(r, "CSAVE \"first\""), std::string(">"));
        const std::string file = bytesOf(folder / "first.BAS");
        // The lines as in memory and the end mark, as the Pocket Pi's SDSAVE writes them.
        CHECK(file == std::string("\x00\x0A\x0A\xF0\x97\"HELLO\"\x0D\x00\x14\x03\xF1\x8E\x0D\xFF", 20));
        typed(r, "NEW");
        CHECK_EQ(typed(r, "CLOAD \"FIRST\""), std::string(">"));   // in any case of its letters
        CHECK_EQ(typed(r, "LIST"), std::string("10:PRINT \"HELLO\""));
        r.line("key mode");
        CHECK_EQ(typed(r, "RUN"), std::string("HELLO"));
        r.line("key enter");
        r.line("wait");
        // Folders, and what is not reachable.
        CHECK_EQ(typed(r, "CSAVE \"SUB/A\""), std::string(">"));
        CHECK_EQ(bytesOf(folder / "SUB/A.BAS").size(), file.size());
        CHECK_EQ(typed(r, "CLOAD \"NOPE\""), std::string("ERROR 152"));
        CHECK_EQ(typed(r, "CLOAD \"../OUTSIDE\""), std::string("ERROR 157"));
        CHECK_EQ(typed(r, "CSAVE \"SUB/\""), std::string("ERROR 157"));
        CHECK_EQ(typed(r, "CSAVE \"A \""), std::string("ERROR 157"));
        for (const char* syntax : {"CSAVE", "CLOAD", "CLOAD?", "CLOAD -1", "CSAVE \"\""}) CHECK_EQ(typed(r, syntax), std::string("ERROR 1"));
        CHECK(!fs::exists(folder / "SUB/A.BAS.part"));
    }
}

TEST(host_drive_1500_machine_code) {
    SKIP_UNLESS(romsPresent(), "the ROMs are not fetched");
    TempFolder scratch("calcu-hostdrive-test");
    const fs::path folder = scratch.path() / "files";
    fs::create_directories(folder);
    Run r;
    CHECK(startHostDrive(r, scratch.path(), folder, "PC-1500A"));
    const std::string rom = bytesOf("roms/PC-1500_A04.ROM");
    // One byte, a whole block, and more than one.
    for (const int n : {1, 256, 769}) {
        CHECK_EQ(typed(r, "CSAVE M \"MC\";&C000,&C000+" + std::to_string(n - 1)), std::string(">"));
        CHECK(bytesOf(folder / "MC.BIN").substr(4) == rom.substr(0, static_cast<std::size_t>(n)));
    }
    CHECK_EQ(typed(r, "CLOAD M \"MC\";&100"), std::string(">"));
    auto& mem = sharp::pc1500Of(*r.machine())->memory();
    for (int i = 0; i < 769; ++i)
        if (mem.peek(static_cast<std::uint16_t>(0x100 + i)) != static_cast<std::uint8_t>(rom[static_cast<std::size_t>(i)])) {
            CHECK_EQ(i, -1);
            break;
        }
    CHECK_EQ(typed(r, "CSAVE M \"E\";&C000,&C001,&1234"), std::string(">"));
    CHECK(bytesOf(folder / "E.BIN") == std::string("\xC0\x00\x12\x34", 4) + rom.substr(0, 2));
    CHECK(bytesOf(folder / "MC.BIN").substr(0, 4) == std::string("\xC0\x00\x00\x00", 4));   // no start address
    CHECK_EQ(typed(r, "CSAVE M \"Q\";5,3"), std::string("ERROR 22"));
    CHECK_EQ(typed(r, "CLOAD \"MC.BIN\""), std::string("ERROR 61"));
    // With an entry address the program starts: LDI A,55H; STA (0200H); RTN by the
    // system ROM's next-statement call.
    const std::string code("\xB5\x55\xAE\x02\x00\xE2", 6);
    writeBytes(folder / "GO", std::string("\x01\x80\x01\x80", 4) + code);
    typed(r, "CLOAD M \"GO\"");
    CHECK_EQ(int(mem.peek(0x0200)), 0x55);
    // Without one it is only loaded.
    mem.poke(0x0200, 0);
    writeBytes(folder / "STAY", std::string("\x01\x90\x00\x00", 4) + code);
    CHECK_EQ(typed(r, "CLOAD M \"STAY\""), std::string(">"));
    CHECK_EQ(int(mem.peek(0x0190)), 0xB5);
    CHECK_EQ(int(mem.peek(0x0200)), 0);
    // What is no machine code, as far as it shows: a program, the CE-158's
    // header, several banks, no byte of code, more than fits behind its address.
    const std::string line("\x00\x0A\x03\xF1\x8E\x0D", 6), later("\x00\x14\x03\xF1\x8E\x0D", 6), end("\xFF");
    const std::string ce158 = std::string("\x01" "@COM", 5) + std::string(16, '\0') + std::string("\x00\x00\x00\x05\xFF\xFF", 6) + line;
    for (const std::string& bytes : {line + end, ce158, std::string("\xFF" "B\x01\x80\x01", 5) + code,
                                     std::string("\x01\x80\x00\x00", 4), std::string(), std::string("\xFF\xFE\x00\x00", 4) + code}) {
        writeBytes(folder / "BAD.BIN", bytes);
        CHECK_EQ(typed(r, "CLOAD M \"BAD\""), std::string("ERROR 61"));
    }
    // What is no program: no end mark, bytes behind it, numbers that do not
    // rise, number 0, a line that ends elsewhere, no line, text.
    writeBytes(folder / "GOOD.BAS", line + later + end);
    CHECK_EQ(typed(r, "CLOAD \"GOOD\""), std::string(">"));
    for (const std::string& bytes : {line + later, line + end + "x", later + line + end, line + line + end,
                                     std::string("\x00\x00\x03\xF1\x8E\x0D\xFF", 7), std::string("\x00\x0A\x02\xF1\x8E\x0D\xFF", 7),
                                     line.substr(0, 4), end, std::string(), ce158, std::string(100, 'x')}) {
        writeBytes(folder / "BAD.BAS", bytes);
        CHECK_EQ(typed(r, "CLOAD \"BAD\""), std::string("ERROR 61"));
    }
    // Longer than the room for a program.
    std::string big;
    for (int n = 1; n <= 300; ++n)
        big += std::string{static_cast<char>(n >> 8), static_cast<char>(n), static_cast<char>(100)} + std::string(99, 'A') + '\x0D';
    writeBytes(folder / "BIG", big + end);
    CHECK_EQ(typed(r, "CLOAD \"BIG\""), std::string("ERROR 22"));
    // The same in a program.
    for (const char* l : {"NEW", "10 CSAVE M \"P\";&C000,&C00F", "20 CLOAD M \"P\";&300:PRINT PEEK &301", "30 CLOAD \"P.BIN\""}) typed(r, l);
    r.line("key mode");
    CHECK_EQ(typed(r, "RUN"), std::to_string(static_cast<unsigned char>(rom[1])));
    r.line("key enter");
    r.line("wait");
    CHECK_EQ(display(r), std::string("ERROR 26 IN 30"));
}

TEST(host_drive_1500_folder_and_list) {
    SKIP_UNLESS(romsPresent(), "the ROMs are not fetched");
    TempFolder scratch("calcu-hostdrive-test");
    const fs::path folder = scratch.path() / "files";
    fs::create_directories(folder / "SUB");
    writeBytes(folder / "b.txt", "12345");
    writeBytes(folder / ".hidden", "x");
    writeBytes(folder / "A NAME THAT IS LONGER THAN THE DISPLAY", "1");
    Run r;
    CHECK(startHostDrive(r, scratch.path(), folder, "PC-1500A"));
    r.line("key cl");
    r.line("type HDIR");
    const auto after = [&](const char* key) {
        r.line(std::string("key ") + key);
        r.line("wait 500ms");
        return display(r);
    };
    r.line("wait 500ms");
    CHECK_EQ(display(r), std::string("A NAME THAT IS LONGER TH 1"));
    CHECK_EQ(after("down"), std::string("b.txt                    5"));
    CHECK_EQ(after("enter"), std::string("SUB                      /"));
    CHECK_EQ(after("down"), std::string("SUB                      /"));
    CHECK_EQ(after("up"), std::string("b.txt                    5"));
    CHECK_EQ(after("on"), std::string(">"));
    r.line("type HDIR \"sub\"");
    r.line("wait 500ms");
    CHECK_EQ(display(r), std::string("NO FILES"));
    CHECK_EQ(after("enter"), std::string(">"));
    CHECK_EQ(typed(r, "HDIR \"X\""), std::string("ERROR 152"));
    // The RAM of the module, and unmounting: the module and its RAM stay.
    typed(r, "10 REM KEPT");
    CHECK_EQ(typed(r, "MEM"), std::string("22319"));
    CHECK(starts(r.line("detach slot-1"), "done"));
}

// File ▸ Host Drive…: the module goes into the empty slot; Unmount takes only
// the folder away. Another module stays, and the folder waits for the next one.
TEST(host_drive_1500_mount_and_unmount) {
    SKIP_UNLESS(romsPresent(), "the ROMs are not fetched");
    TempFolder scratch("calcu-hostdrive-test");
    const fs::path a = scratch.path() / "a", b = scratch.path() / "b";
    fs::create_directories(a);
    fs::create_directories(b);
    Run r;
    const auto mount = [&](const std::string& dir) {
        const auto reply = r.server->host().command(calcu::sessions::Command{
            calcu::media::kMountHostDriveCommand, calcu::sessions::Value::object({{"dir", dir}})});
        return reply.done ? std::string("done") : reply.reason;
    };
    const auto inSlot = [&] {
        for (const auto& e : r.machine()->plugged().byPlace)
            if (e.place == sharptest::place("slot-1")) return e.peripheral.value;
        return std::string();
    };
    CHECK(starts(r.line("model PC-1500"), "done"));
    CHECK_EQ(mount(""), std::string("done"));   // nothing to take away
    CHECK_EQ(inSlot(), std::string());
    CHECK_EQ(r.line("attach slot-1 CE-155"), std::string("done\n"));
    CHECK_EQ(mount(a.generic_string()), std::string("done"));
    CHECK_EQ(inSlot(), std::string("CE-155"));
    CHECK(!has(r.line("state control-state"), "Unmount \\\"a\\\""));
    // As the slot's picker plugs it in.
    CHECK(r.server->host().command(calcu::sessions::Command{
        calcu::media::kChooseCommand,
        calcu::sessions::Value::object({{"place", "slot-1"}, {"entry", "module:Host drive"}})}).done);
    CHECK_EQ(inSlot(), std::string("Host drive"));
    CHECK(has(r.line("state control-state"), "Unmount \\\"a\\\""));
    // Taken away, it is chosen no longer: the next module has none.
    CHECK_EQ(mount(""), std::string("done"));
    CHECK(starts(r.line("detach slot-1"), "done"));
    CHECK_EQ(r.line("attach slot-1 Host drive"), std::string("done\n"));
    CHECK(!has(r.line("state control-state"), "Unmount \\\"a\\\""));
    // An empty slot gets the module.
    CHECK(starts(r.line("detach slot-1"), "done"));
    CHECK_EQ(mount(a.generic_string()), std::string("done"));
    CHECK_EQ(inSlot(), std::string("Host drive"));
    CHECK(has(r.line("state control-state"), "Unmount \\\"a\\\""));
    r.line("key cl");
    r.line("type NEW0");
    r.line("wait");
    typed(r, "10 REM KEPT");
    CHECK_EQ(typed(r, "CSAVE \"X\""), std::string(">"));
    CHECK(fs::exists(a / "X.BAS"));
    CHECK_EQ(mount(b.generic_string()), std::string("done"));   // the machine goes on
    CHECK_EQ(typed(r, "CSAVE \"Y\""), std::string(">"));
    CHECK(fs::exists(b / "Y.BAS"));
    CHECK_EQ(mount(""), std::string("done"));
    CHECK_EQ(inSlot(), std::string("Host drive"));
    CHECK_EQ(typed(r, "CSAVE \"Z\""), std::string("ERROR 160"));
    CHECK_EQ(typed(r, "LIST"), std::string("10:REM  KEPT"));
    // Another ROM revision keeps the module and its folder.
    CHECK_EQ(mount(b.generic_string()), std::string("done"));
    CHECK(starts(r.line("variant A01"), "done"));
    CHECK_EQ(inSlot(), std::string("Host drive"));
    CHECK(has(r.line("state control-state"), "Unmount \\\"b\\\""));
    // And that it has none.
    CHECK_EQ(mount(""), std::string("done"));
    CHECK(starts(r.line("variant A04"), "done"));
    CHECK(!has(r.line("state control-state"), "Unmount \\\"b\\\""));
    // The slot holds one module.
    writeBytes(scratch.path() / "two.pc1500", "format-version: 2\nmodel: PC-1500\nslot-1: { name: CE-155 }\nhost-drive: { folder: a }\n");
    CHECK(has(r.line("preset " + (scratch.path() / "two.pc1500").generic_string()), "cannot be used together"));
}

// A PC-1600 with a device that takes a folder: Host Drive… mounts S3: all the
// same, and both have the folder; so has a device plugged in later.
TEST(host_drive_1600_beside_a_device) {
    SKIP_UNLESS(romsPresent(), "the ROMs are not fetched");
    TempFolder scratch("calcu-hostdrive-test");
    const std::string a = (scratch.path() / "a").generic_string();
    fs::create_directories(a);
    Run r(withProbe("folder"));
    const auto folders = [&] {
        std::vector<std::string> out;
        for (const auto& c : r.machine()->capabilities(calcu::media::HostDriveFolder::kKind))
            out.push_back(calcu::machine::capabilityAs<calcu::media::HostDriveFolder>(*r.machine(), c.id)->folder());
        return out;
    };
    CHECK(starts(r.line("model PC-1600"), "done"));
    CHECK(starts(r.line("attach slot-1 Folder probe"), "done"));
    CHECK(folders() == std::vector<std::string>{""});
    CHECK(starts(r.line("host-drive " + a), "done"));
    CHECK(folders() == (std::vector<std::string>{a, a}));
    CHECK(starts(r.line("detach slot-1"), "done"));
    CHECK(starts(r.line("attach slot-2 Folder probe"), "done"));
    CHECK(folders() == (std::vector<std::string>{a, a}));
    CHECK(starts(r.line("host-drive off"), "done"));
    CHECK(folders() == std::vector<std::string>{""});
}

// slot-1: with a module that takes a folder, and host-drive: for it, in any order.
TEST(host_drive_1500_folder_for_the_module_of_slot_1) {
    SKIP_UNLESS(romsPresent(), "the ROMs are not fetched");
    TempFolder scratch("calcu-hostdrive-test");
    fs::create_directories(scratch.path() / "a");
    const std::string slot = "slot-1: { name: Host drive }\n", folder = "host-drive: { folder: a }\n";
    for (const std::string& keys : {slot + folder, folder + slot}) {
        Run r;
        const fs::path preset = scratch.path() / "one.pc1500";
        writeBytes(preset, "format-version: 2\nmodel: PC-1500\n" + keys + "keys:\n  - key: cl\n  - type: NEW0\n");
        CHECK_EQ(r.line("preset " + preset.generic_string()), std::string("done\n"));
        r.line("wait");
        CHECK_EQ(r.machine()->plugged().byPlace.size(), std::size_t{1});
        typed(r, "10 REM");
        CHECK_EQ(typed(r, "CSAVE \"X\""), std::string(">"));
        CHECK(fs::exists(scratch.path() / "a/X.BAS"));
        fs::remove(scratch.path() / "a/X.BAS");
    }
}

// .BAS and .BIN are added to a name without an extension.
TEST(host_drive_1500_extensions) {
    SKIP_UNLESS(romsPresent(), "the ROMs are not fetched");
    TempFolder scratch("calcu-hostdrive-test");
    const fs::path folder = scratch.path() / "files";
    fs::create_directories(folder / "SUB");
    Run r;
    CHECK(startHostDrive(r, scratch.path(), folder, "PC-1500A"));
    const auto list = [&](const char* load) {
        typed(r, "NEW");
        CHECK_EQ(typed(r, load), std::string(">"));
        return typed(r, "LIST");
    };
    typed(r, "10 REM ONE");
    CHECK_EQ(typed(r, "CSAVE \"HANOI\""), std::string(">"));
    CHECK(fs::exists(folder / "HANOI.BAS"));
    CHECK(!fs::exists(folder / "HANOI"));
    CHECK_EQ(list("CLOAD \"HANOI\""), std::string("10:REM  ONE"));
    CHECK_EQ(list("CLOAD \"HANOI.BAS\""), std::string("10:REM  ONE"));
    // The extension typed: the same file.
    typed(r, "10 REM TWO");
    CHECK_EQ(typed(r, "CSAVE \"HANOI.BAS\""), std::string(">"));
    CHECK(fs::exists(folder / "HANOI.BAS"));
    CHECK(!fs::exists(folder / "HANOI.BAS.BAS"));
    CHECK_EQ(list("CLOAD \"HANOI\""), std::string("10:REM  TWO"));
    // In a subfolder, and a program with the name of a folder.
    CHECK_EQ(typed(r, "CSAVE \"SUB/HANOI\""), std::string(">"));
    CHECK(fs::exists(folder / "SUB/HANOI.BAS"));
    CHECK_EQ(typed(r, "CSAVE \"SUB\""), std::string(">"));
    CHECK(fs::exists(folder / "SUB.BAS"));
    CHECK_EQ(list("CLOAD \"SUB\""), std::string("10:REM  TWO"));
    // Another extension stays as it is typed.
    CHECK_EQ(typed(r, "CSAVE \"HANOI.OLD\""), std::string(">"));
    CHECK(fs::exists(folder / "HANOI.OLD"));
    // A file without one is found, but .BAS comes first.
    fs::rename(folder / "HANOI.OLD", folder / "PLAIN");
    CHECK_EQ(list("CLOAD \"PLAIN\""), std::string("10:REM  TWO"));
    typed(r, "10 REM THREE");
    CHECK_EQ(typed(r, "CSAVE \"PLAIN\""), std::string(">"));
    CHECK_EQ(list("CLOAD \"PLAIN\""), std::string("10:REM  THREE"));
    // Machine code beside the program of the same name.
    CHECK_EQ(typed(r, "CSAVE M \"HANOI\";&C000,&C00F"), std::string(">"));
    CHECK(fs::exists(folder / "HANOI.BIN"));
    CHECK_EQ(typed(r, "CLOAD M \"HANOI\";&100"), std::string(">"));
    CHECK_EQ(list("CLOAD \"HANOI\""), std::string("10:REM  TWO"));
    CHECK_EQ(typed(r, "CLOAD M \"SUB\""), std::string("ERROR 152"));
}

// Folder, tape and serial port side by side: OPN and SETDEV choose.
TEST(host_drive_1500_beside_ce150_and_ce158) {
    SKIP_UNLESS(romsPresent(), "the ROMs are not fetched");
    TempFolder scratch("calcu-hostdrive-test");
    const fs::path folder = scratch.path() / "files";
    fs::create_directories(folder);
    Run r;
    CHECK(startHostDrive(r, scratch.path(), folder, "PC-1500A", "printer: CE-150\ninterface: CE-158\n"));
    typed(r, "10 REM X");
    CHECK_EQ(typed(r, "CSAVE \"ONE\""), std::string(">"));
    CHECK(fs::exists(folder / "ONE.BAS"));
    CHECK_EQ(typed(r, "OPN"), std::string(">"));
    typed(r, "CSAVE \"TWO\"", "wait 60s");   // the CE-150's tape
    CHECK(!fs::exists(folder / "TWO.BAS"));
    CHECK_EQ(typed(r, "OPN \"HOST\""), std::string(">"));
    CHECK_EQ(typed(r, "CSAVE \"THREE\""), std::string(">"));
    CHECK(fs::exists(folder / "THREE.BAS"));
    CHECK_EQ(typed(r, "SETDEV CO"), std::string(">"));
    typed(r, "CSAVE \"FOUR\"", "wait 10s");   // the CE-158's serial port
    CHECK(!fs::exists(folder / "FOUR.BAS"));
    // A command the module does not have is still the CE-150's.
    CHECK_EQ(typed(r, "OPN \"HOST\""), std::string(">"));
    CHECK_EQ(typed(r, "LPRINT \"HI\""), std::string(">"));
}
