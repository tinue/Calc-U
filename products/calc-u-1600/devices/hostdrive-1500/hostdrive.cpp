// The host drive module of the PC-1500 and PC-1500A: CSAVE, CLOAD and HDIR on
// a folder of the computer, and 16 KB RAM. A device (CalcuDevice.hpp) like any
// other, and the example of one.
//
//   0000-3FFF           16 KB RAM, whatever PV is; a cold boot clears it
//   8000-87FF, PV low   the window in which the ROM asks for files
//   8800-9FFF, PV low   the ROM, hostdrive.asm, which explains the window
//
// The files are those of the Pocket Pi 1500, so that both work in one folder:
// a program is its lines as they are in memory and the end mark FF; machine
// code has its load address and its start address (0: none) in front, high
// byte first. Neither says what it is, so a program is known by its lines.

#include "CalcuDevice.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <system_error>

namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;

constexpr std::uint8_t kRom[] = {
#include "hostdrive_rom.inc"
};
static_assert(sizeof kRom == 0x1800);

// The window, by its offsets (hostdrive.asm: W_…).
enum : std::size_t { Cmd = 0, Stat = 1, Mode = 2, More = 3, Count = 4, NameLength = 5, Start = 6, Length = 8, Entry = 10,
                     Name = 0x10, Text = 0x80, Data = 0x100 };
enum : std::uint8_t { Open = 1, Create = 2, Next = 3, Close = 4, Dir = 5, Down = 6, Up = 7 };
constexpr std::uint8_t kBusy = 0xFF;
constexpr std::uint8_t kWrongKind = 61, kNotFound = 152, kBadName = 157, kNoFolder = 160, kCannot = 162;

constexpr std::size_t kCodeHeader = 4;
constexpr std::uint8_t kEndMark = 0xFF;
constexpr std::size_t kNameMax = 80;
constexpr std::size_t kColumns = 26;

fs::path pathOf(const std::string& utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
std::string nameOf(const fs::path& p) {
    const std::u8string s = p.filename().u8string();
    return {s.begin(), s.end()};
}
std::string upper(std::string s) {
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return s;
}

class HostDrive1500 : public calcu::device::Device {
    bool read(const Cycle& c, std::uint8_t& data) override {
        if (isRam(c)) data = ram_[c.address & 0x3FFF];
        else if (isUpper(c)) data = c.address < 0x8800 ? window_[c.address & 0x7FF] : kRom[c.address - 0x8800];
        else return false;
        return true;
    }

    bool write(const Cycle& c, std::uint8_t data) override {
        if (isRam(c)) {
            ram_[c.address & 0x3FFF] = data;
            return true;
        }
        if (!isUpper(c) || c.address >= 0x8800) return false;
        window_[c.address & 0x7FF] = data;
        // The file work comes with the next advance(), after this instruction.
        if ((c.address & 0x7FF) == Cmd && !c.debug) window_[Stat] = kBusy;
        return true;
    }

    void advance(std::uint32_t) override {
        if (window_[Stat] != kBusy) return;
        std::uint8_t error = kCannot;
        try {
            error = request();
        } catch (const std::exception& e) {
            host().log(LogLevel::Warning, e.what());
        }
        window_[Stat] = error;
    }

    void power(Power p) override {
        if (p == Power::On) return;
        window_.fill(0);
        file_.clear();
        at_ = 0;
        if (p == Power::Lost) ram_.fill(0);
    }

    void folder(const std::string& path) override { folder_ = path; }

    bool save(Bytes& out) const override {
        out.insert(out.end(), ram_.begin(), ram_.end());
        out.insert(out.end(), window_.begin(), window_.end());
        put32(out, at_);
        put32(out, file_.size());
        out.insert(out.end(), file_.begin(), file_.end());
        put32(out, lines_.size());
        for (const std::string& l : lines_) {
            put32(out, l.size());
            out.insert(out.end(), l.begin(), l.end());
        }
        return true;
    }

    bool restore(const Bytes& in) override {
        std::size_t at = 0;
        const auto left = [&] { return in.size() - at; };
        const auto take = [&](auto to, std::size_t n) {
            if (left() < n) return false;
            std::copy_n(in.begin() + static_cast<std::ptrdiff_t>(at), n, to);
            at += n;
            return true;
        };
        const auto number = [&](std::size_t& n) {
            std::array<std::uint8_t, 4> b{};
            if (!take(b.begin(), 4)) return false;
            n = b[0] | std::size_t{b[1]} << 8 | std::size_t{b[2]} << 16 | std::size_t{b[3]} << 24;
            return true;
        };
        std::array<std::uint8_t, 0x4000> ram{};
        std::array<std::uint8_t, 0x800> window{};
        std::size_t position = 0, size = 0, count = 0;
        Bytes file;
        std::vector<std::string> lines;
        if (!take(ram.begin(), ram.size()) || !take(window.begin(), window.size()) || !number(position) || !number(size) ||
            !take(std::back_inserter(file), size) || !number(count))
            return false;
        for (std::size_t i = 0; i < count; ++i) {
            std::string l;
            if (!number(size) || !take(std::back_inserter(l), size)) return false;
            lines.push_back(std::move(l));
        }
        if (left() != 0) return false;
        ram_ = ram;
        window_ = window;
        at_ = position;
        file_ = std::move(file);
        lines_ = std::move(lines);
        return true;
    }

    // ── The bus ──
    static bool isRam(const Cycle& c) { return c.has(Contact40::DME0) && c.has(Contact40::Y0); }
    static bool isUpper(const Cycle& c) {
        return c.has(Contact40::DME0) && c.has(Contact40::Y2) && !c.has(Contact40::PV) && c.address < 0xA000;
    }

    // ── The requests ──
    std::uint8_t request() {
        switch (window_[Cmd]) {
        case Open: return open();
        case Create: return create();
        case Next: return next();
        case Close: return close();
        case Dir: return dir();
        case Down: window_[More] = at_ + 1 < lines_.size(); if (window_[More]) ++at_; return showLine();
        case Up: if (at_ > 0) --at_; return showLine();
        default: return kCannot;
        }
    }

    std::uint8_t open() {
        fs::path path;
        std::uint8_t e = find(fileName(), false, path);
        if (e == kNotFound) e = find(typedName(), false, path);   // a file without an extension
        if (e) return e;
        std::error_code ec;
        if (!fs::is_regular_file(path, ec)) return kNotFound;
        std::ifstream in(path, std::ios::binary);
        if (!in) return kCannot;
        // The PC-1500's memory is 64 KB: a longer file is none of its own.
        Bytes all(kCodeHeader + 0x10000 + 1);
        in.read(reinterpret_cast<char*>(all.data()), static_cast<std::streamsize>(all.size()));
        all.resize(static_cast<std::size_t>(in.gcount()));
        if (in.bad()) return kCannot;
        std::size_t start = 0, entry = 0xFFFF;
        if (!machineCode()) {
            if (!isProgram(all)) return kWrongKind;
            all.pop_back();   // the ROM writes the end mark itself
        } else {
            if (all.size() <= kCodeHeader || isProgram(all) || isOtherCode(all)) return kWrongKind;
            start = word(all, 0);
            if (word(all, 2) != 0) entry = word(all, 2);
            all.erase(all.begin(), all.begin() + kCodeHeader);
            if (start + all.size() > 0x10000) return kWrongKind;
        }
        setWord(Start, start);
        setWord(Length, all.size() - 1);
        setWord(Entry, entry);
        file_ = std::move(all);
        at_ = 0;
        fill();
        return 0;
    }

    std::uint8_t create() {
        fs::path path;
        if (const std::uint8_t e = find(fileName(), true, path)) return e;
        file_.clear();
        at_ = 0;
        blocks();
        return 0;
    }

    // One block went over: into the file (after Create) or out of it.
    std::uint8_t next() {
        const std::size_t n = std::size_t{window_[Count]} + 1;
        if ((window_[Mode] & 0x20) != 0) {
            file_.insert(file_.end(), window_.begin() + Data, window_.begin() + static_cast<std::ptrdiff_t>(Data + n));
            at_ += n;
            blocks();
        } else {
            at_ += n;
            fill();
        }
        return 0;
    }

    std::uint8_t close() {
        fs::path path;
        if (const std::uint8_t e = find(fileName(), true, path)) return e;
        Bytes out;
        if (machineCode()) {
            const std::size_t entry = word(window_, Entry);
            put16(out, word(window_, Start));
            put16(out, entry == 0xFFFF ? 0 : entry);
        }
        out.insert(out.end(), file_.begin(), file_.end());
        if (!machineCode()) out.push_back(kEndMark);
        // Beside it first, so that a failure leaves the file that was there.
        fs::path part = path;
        part += ".part";
        std::error_code ec;
        {
            std::ofstream f(part, std::ios::binary | std::ios::trunc);
            f.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
            f.close();
            if (!f) {
                fs::remove(part, ec);
                return kCannot;
            }
        }
        fs::rename(part, path, ec);
        if (!ec) return 0;
        fs::remove(part, ec);
        return kCannot;
    }

    std::uint8_t dir() {
        fs::path path;
        if (window_[NameLength] == 0) {
            if (folder_.empty()) return kNoFolder;
            path = pathOf(folder_);
        } else if (const std::uint8_t e = find(typedName(), false, path)) {
            return e;
        }
        std::error_code ec;
        if (!fs::is_directory(path, ec)) return kNotFound;
        struct Item { std::string name, right; };
        std::vector<Item> items;
        fs::directory_iterator it(path, ec);
        for (; !ec && it != fs::directory_iterator(); it.increment(ec)) {
            const std::string name = nameOf(it->path());
            if (name.empty() || name.front() == '.') continue;
            std::error_code one;
            if (it->is_directory(one)) items.push_back({name, "/"});
            else if (const auto size = it->file_size(one); !one) items.push_back({name, std::to_string(size)});
        }
        if (ec) return kCannot;
        std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
            const std::string x = upper(a.name), y = upper(b.name);
            return x != y ? x < y : a.name < b.name;
        });
        lines_.clear();
        for (const Item& i : items) {
            std::string shown;
            for (const char c : i.name) {
                if ((static_cast<unsigned char>(c) & 0xC0) == 0x80) continue;   // the rest of a UTF-8 character
                shown += c >= 0x20 && c < 0x7F ? c : '?';
            }
            const std::size_t room = kColumns - i.right.size() - 1;
            if (shown.size() > room) shown.resize(room);
            shown.resize(kColumns - i.right.size(), ' ');
            lines_.push_back(shown + i.right);
        }
        if (lines_.empty()) lines_.push_back("NO FILES");
        at_ = 0;
        return showLine();
    }

    std::uint8_t showLine() {
        if (at_ >= lines_.size()) return kCannot;
        const std::string& l = lines_[at_];
        const auto end = std::copy(l.begin(), l.end(), window_.begin() + Text);
        std::fill(end, window_.begin() + Text + kColumns + 1, std::uint8_t{0});
        return 0;
    }

    // ── The blocks ──
    // How much is left of `total`, for the next block.
    void announce(std::size_t total) {
        const std::size_t left = total > at_ ? total - at_ : 0;
        window_[More] = left > 0;
        window_[Count] = static_cast<std::uint8_t>(std::min<std::size_t>(left, 256) - (left > 0));
    }
    void blocks() { announce(std::size_t{word(window_, Length)} + 1); }
    void fill() {
        announce(file_.size());
        if (window_[More])
            std::copy_n(file_.begin() + static_cast<std::ptrdiff_t>(at_), std::size_t{window_[Count]} + 1, window_.begin() + Data);
    }

    // ── The files ──
    // Whether all of it is a program of at least one line: number (above 0 and
    // rising), length, the line with 0D as its last byte; then the end mark.
    static bool isProgram(const Bytes& b) {
        std::size_t at = 0, before = 0;
        while (at + 3 < b.size() && b[at] != kEndMark) {
            const std::size_t number = word(b, at), next = at + 3 + b[at + 2];
            if (number <= before || next == at + 3 || next >= b.size() || b[next - 1] != 0x0D) return false;
            before = number;
            at = next;
        }
        return at > 0 && at + 1 == b.size() && b[at] == kEndMark;
    }

    // Files that would be started at an address that is none: with the CE-158's
    // header (01, the kind, "COM"), and the Pocket Pi's of several banks (FF, "B").
    static bool isOtherCode(const Bytes& b) {
        return (b[0] == 1 && b[2] == 'C' && b[3] == 'O' && b[4] == 'M') || (b[0] == 0xFF && b[1] == 'B');
    }

    // ── The folder ──
    bool machineCode() const { return (window_[Mode] & 0x02) != 0; }

    const char* extension() const { return machineCode() ? ".BIN" : ".BAS"; }

    std::string typedName() const {
        const std::size_t length = std::min<std::size_t>(window_[NameLength], kNameMax);
        return {window_.begin() + Name, window_.begin() + static_cast<std::ptrdiff_t>(Name + length)};
    }

    // The typed name, with the extension if it has none. A space at the end
    // stays there, for find() to refuse.
    std::string fileName() const {
        const std::string name = typedName();
        const bool complete = name.find('.', name.rfind('/') + 1) != std::string::npos || name.ends_with(' ');
        return complete ? name : name + extension();
    }

    // The file or folder of a name: parts between "/", in any
    // case, never outside the folder. `make`: the last part need not be there.
    std::uint8_t find(const std::string& name, bool make, fs::path& out) const {
        if (folder_.empty()) return kNoFolder;
        std::error_code ec;
        const fs::path root = fs::canonical(pathOf(folder_), ec);
        if (ec) return kNoFolder;
        fs::path at = root;
        for (std::size_t from = 0; from <= name.size();) {
            const std::size_t to = std::min(name.find('/', from), name.size());
            const std::string part = name.substr(from, to - from);
            const bool last = to == name.size();
            from = to + 1;
            if (part.empty() || part.front() == '.' || part.back() == ' ' || part.back() == '.' ||
                std::any_of(part.begin(), part.end(), [](char c) {
                    return c < 0x20 || c == 0x7F || std::string_view("\\:*?\"<>|").find(c) != std::string_view::npos;
                }))
                return kBadName;
            const std::optional<fs::path> there = entry(at, part);
            if (!there) {
                if (!last || !make) return kNotFound;
                out = at / part;
                return 0;
            }
            // A link may lead out of the folder.
            at = fs::canonical(*there, ec);
            if (ec) return kNotFound;
            if (std::mismatch(root.begin(), root.end(), at.begin(), at.end()).first != root.end()) return kBadName;
        }
        if (make && !fs::is_regular_file(at, ec)) return kBadName;
        out = at;
        return 0;
    }

    static std::optional<fs::path> entry(const fs::path& in, const std::string& name) {
        std::optional<fs::path> other;
        std::error_code ec;
        for (fs::directory_iterator it(in, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string n = nameOf(it->path());
            if (n == name) return it->path();
            if (upper(n) == upper(name) && (!other || it->path() < *other)) other = it->path();
        }
        return other;
    }

    template <class B>
    static std::uint16_t word(const B& b, std::size_t at) {
        return static_cast<std::uint16_t>(b[at] << 8 | b[at + 1]);
    }
    void setWord(std::size_t at, std::size_t n) {
        window_[at] = static_cast<std::uint8_t>(n >> 8);
        window_[at + 1] = static_cast<std::uint8_t>(n);
    }
    static void put16(Bytes& out, std::size_t n) {
        out.push_back(static_cast<std::uint8_t>(n >> 8));
        out.push_back(static_cast<std::uint8_t>(n));
    }
    static void put32(Bytes& out, std::size_t n) {
        for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(n >> (8 * i)));
    }

    std::array<std::uint8_t, 0x4000> ram_{};
    std::array<std::uint8_t, 0x800> window_{};
    std::string folder_;
    Bytes file_;                       // the file on its way
    std::size_t at_ = 0;               // where in it, or in lines_
    std::vector<std::string> lines_;   // HDIR
};

} // namespace

CALCU_DEVICE(HostDrive1500, {.name = "Host drive", .version = "1.0",
                             .connectors = calcu::device::SlotPC1500,
                             .wants = calcu::device::Time | calcu::device::Folder})
