#include "debugger/ListingSymbolReaders.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "debugger/CuasmListing.hpp"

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

} // namespace

// The `.SYMBOLS:` table (no format), or the listing of `format`.
class ListingSymbolReaders::Reader final : public SymbolReader {
public:
    Reader(const ListingFormats& formats, std::optional<std::size_t> format) : formats_(formats), format_(format) {}

    bool reads(std::string_view, const std::vector<std::uint8_t>& bytes) const override {
        const std::vector<std::string> text = linesOf(bytes);
        if (hasSymbolTable(text)) return !format_;
        if (!format_) return false;
        for (std::size_t i = 0; i < *format_; ++i)
            if (formats_[i].detect(text)) return false;
        return formats_[*format_].detect(text);
    }

    std::optional<SymbolTable> read(const std::vector<std::uint8_t>& bytes, std::string* error) const override {
        // The file's lines as a file of their own; the sources it names are
        // read from disk if they are there (they only place lines, which a
        // table of symbols does not need).
        static const std::string kPath = "/calcu-symbols-input";
        const std::vector<std::string> text = linesOf(bytes);
        const SourceReader disk = diskReader();
        const SourceReader reader = [&text, &disk](const std::string& path, std::vector<std::string>* lines) {
            if (path == kPath) {
                *lines = text;
                return true;
            }
            return disk(path, lines);
        };
        Listing listing;
        std::string why;
        const bool ok = format_ ? loadListing(formats_, kPath, &listing, &why, {}, reader)
                                : loadSymbolFile(kPath, &listing, &why, reader);
        if (!ok) {
            if (error) *error = why.empty() ? std::string("The file has no symbols.") : why;
            return std::nullopt;
        }
        SymbolTable table;
        for (const auto& [name, value] : listing.symbols) table.add(name, value);
        return table;
    }

private:
    const ListingFormats& formats_;
    std::optional<std::size_t> format_;
};

ListingSymbolReaders::ListingSymbolReaders(ListingFormats formats) : formats_(std::move(formats)) {
    readers_.push_back(std::make_unique<Reader>(formats_, std::nullopt));
    for (std::size_t i = 0; i < formats_.size(); ++i) readers_.push_back(std::make_unique<Reader>(formats_, i));
}

ListingSymbolReaders::~ListingSymbolReaders() = default;

std::vector<const SymbolReader*> ListingSymbolReaders::readers() const {
    std::vector<const SymbolReader*> out;
    for (const auto& r : readers_) out.push_back(r.get());
    return out;
}

std::vector<const SymbolReader*> listingSymbolReaders() {
    static const ListingSymbolReaders kReaders(listingFormats());
    return kReaders.readers();
}

} // namespace calcu::debugger
