// The products' agreement tests of the ROM sources' two readers
// (debugger/RomSource) on Calc-U-SDK's `machines/<machine>/disasm/`: for
// each `X.asm` with an `X.dbg.json`, the listing from the debug info and
// the one from the comments give every code line of the comments at the
// same address, with the same bytes, on the same source line. Each
// difference is printed, never hidden; so are the lines only the debug
// info has (its data lines) and the comments' labels it has elsewhere (the
// comments carry a label over a data line whose comment shows no bytes to
// the next line that does: the debug info's place is the right one).
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "debugger/RomSource.hpp"
#include "files/Files.hpp"
#include "formats/Md5.hpp"

namespace calcu::debugger::test {

struct RomSourceAgreement {
    int sources = 0;       // `.asm` files with a `.dbg.json` compared
    int noImage = 0;       // no ROM image of the product has their MD5
    int unusable = 0;      // a `.dbg.json` the reader turned down
    int codeLines = 0;     // the comments' code lines compared
    int differences = 0;   // of them, those the debug info places otherwise
    int extraLines = 0;    // lines only the debug info has (data lines)
    int labelDifferences = 0;   // the comments' labels the debug info has not at their address
};

// The ROM images in `romDir`, by MD5: each file whole and in each of its
// aligned parts of 8 and 16 KB (a dump with two ROMs in it, CE-158's).
inline std::map<std::string, std::vector<std::uint8_t>> romImagesByMd5(const std::string& romDir) {
    std::map<std::string, std::vector<std::uint8_t>> out;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(romDir, ec)) {
        if (!entry.is_regular_file()) continue;
        std::string problem;
        const auto bytes = calcu::files::readBytes(entry.path(), &problem);
        if (!bytes) continue;
        out.emplace(calcu::formats::md5Hex(*bytes), *bytes);
        for (std::size_t part : {std::size_t(0x2000), std::size_t(0x4000)})
            for (std::size_t at = 0; bytes->size() > part && at + part <= bytes->size(); at += part) {
                std::vector<std::uint8_t> slice(bytes->begin() + std::ptrdiff_t(at),
                                                bytes->begin() + std::ptrdiff_t(at + part));
                out.emplace(calcu::formats::md5Hex(slice), std::move(slice));
            }
    }
    return out;
}

inline RomSourceAgreement compareRomSources(const std::string& disasmDir, const std::string& romDir) {
    RomSourceAgreement r;
    const auto images = romImagesByMd5(romDir);
    std::vector<std::string> problems;
    for (const std::string& asmPath : findRomSources({disasmDir}, &problems)) {
        if (!std::filesystem::exists(romSourceDebugInfoPath(asmPath))) continue;
        const std::string name = std::filesystem::path(asmPath).lexically_relative(disasmDir).generic_string();
        r.sources++;
        const auto image = images.find(romSourceMd5Of(asmPath));
        if (image == images.end()) {
            std::printf("  %s: no ROM image with its MD5 in %s\n", name.c_str(), romDir.c_str());
            r.noImage++;
            continue;
        }
        Listing comments, debugInfo;
        std::string error, why;
        if (!readRomSource(asmPath, &comments, &error)) {
            std::printf("  %s: %s\n", name.c_str(), error.c_str());
            r.unusable++;
            continue;
        }
        if (!readRomSourceDebugInfo(asmPath, {image->second.data(), image->second.size()}, &debugInfo, &why)) {
            std::printf("  %s: the .dbg.json is not used: %s\n", name.c_str(), why.c_str());
            r.unusable++;
            continue;
        }
        std::map<std::uint16_t, const ListingLine*> byAddr;
        for (const ListingLine& l : debugInfo.lines) byAddr.emplace(l.addr, &l);
        int differences = 0;
        for (const ListingLine& l : comments.lines) {
            r.codeLines++;
            const auto it = byAddr.find(l.addr);
            const ListingLine* d = it == byAddr.end() ? nullptr : it->second;
            if (d && d->line == l.line && d->bytes == l.bytes && debugInfo.files[std::size_t(d->file)] == asmPath) {
                byAddr.erase(it);
                continue;
            }
            if (differences++ < 10)
                std::printf("  %s %04X: comments line %d (%zu bytes), debug info %s\n", name.c_str(), l.addr, l.line,
                            l.bytes.size(),
                            d ? ("line " + std::to_string(d->line) + " (" + std::to_string(d->bytes.size()) + " bytes)").c_str()
                              : "no line");
        }
        // The labels, for the record: those of the comments the debug info
        // has not, or elsewhere.
        int labels = 0;
        for (const auto& [label, addr] : comments.symbols) {
            const auto it = debugInfo.symbols.find(label);
            if (it != debugInfo.symbols.end() && it->second == addr) continue;
            if (labels++ < 10) std::printf("  %s: label %s (%04X) not so in the debug info\n", name.c_str(), label.c_str(), addr);
        }
        r.differences += differences;
        r.labelDifferences += labels;
        r.extraLines += int(byAddr.size());
        std::printf("  %s: %zu code lines, %d differ; %zu lines only in the debug info; %d of %zu labels differ\n",
                    name.c_str(), comments.lines.size(), differences, byAddr.size(), labels, comments.symbols.size());
    }
    return r;
}

} // namespace calcu::debugger::test
