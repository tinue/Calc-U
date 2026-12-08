#include "debugger/ListingSymbolReaders.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "debugger/CuasmListing.hpp"
#include "debugger/Listing.hpp"

namespace calcu::debugger {

namespace {

std::vector<std::string> linesOf(const std::vector<std::uint8_t>& bytes) {
    std::vector<std::string> out;
    std::string line;
    for (std::uint8_t b : bytes) {
        if (b == '\n') {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            out.push_back(line);
            line.clear();
        } else {
            line += static_cast<char>(b);
        }
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

bool hasSymbolTable(const std::vector<std::string>& text) {
    for (const std::string& raw : text) {
        const std::string t = normalizeSourceText(raw);
        if (t == ".SYMBOLS:" || t == ".symbols:") return true;
    }
    return false;
}

// The `.SYMBOLS:` table, or (`table` false) cuasm's debug info.
class Reader final : public SymbolReader {
public:
    explicit Reader(bool table) : table_(table) {}

    bool reads(std::string_view, const std::vector<std::uint8_t>& bytes) const override {
        const std::vector<std::string> text = linesOf(bytes);
        if (hasSymbolTable(text)) return table_;
        return !table_ && detectCuasm(text);
    }

    std::optional<SymbolTable> read(const std::vector<std::uint8_t>& bytes, std::string* error) const override {
        // Only the bytes: a listing's symbols need none of the files it
        // names; a table is read as a file of its own.
        static const std::string kPath = "/calcu-symbols-input";
        const std::vector<std::string> text = linesOf(bytes);
        Listing listing;
        std::string why;
        const bool ok = table_ ? loadSymbolFile(kPath, &listing, &why, [&text](const std::string&, std::vector<std::string>* lines) {
                                     *lines = text;
                                     return true;
                                 })
                               : cuasmSymbols(text, &listing.symbols, &why);
        if (!ok || listing.symbols.empty()) {
            if (error) *error = !ok && !why.empty() ? why : std::string("The file has no symbols.");
            return std::nullopt;
        }
        SymbolTable table;
        for (const auto& [name, value] : listing.symbols) table.add(name, value);
        return table;
    }

private:
    bool table_;
};

} // namespace

std::vector<const SymbolReader*> listingSymbolReaders() {
    static const Reader kTable(true), kCuasm(false);
    return {&kTable, &kCuasm};
}

} // namespace calcu::debugger
