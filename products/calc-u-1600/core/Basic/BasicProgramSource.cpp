#include "BasicProgramSource.hpp"

#include <cerrno>
#include <cstring>
#include <fstream>
#include <iterator>

#include "../ProgramFile.hpp"
#include "files/Files.hpp"

namespace basic {

namespace {

BasicProgramSource fail(const std::string& msg) {
    BasicProgramSource s;
    s.error = msg;
    return s;
}

SdeDevice deviceOf(TransferModel model) {
    return model == TransferModel::PC1600 ? SDE_DEVICE_PC1600 : SDE_DEVICE_PC1500;
}

// The lines as they end up in RAM: a direct-poke loader, not a serial
// transfer.
BasicProgramSource tokenize(const std::vector<uint8_t>& bytes, TransferModel model) {
    sharpdx::Tokenized t = sharpdx::tokenize(deviceOf(model), bytes);
    if (!t.ok) {
        BasicProgramSource s = fail("Tokenizing failed: " + t.error);
        s.listing = true;
        return s;
    }
    BasicProgramSource s;
    s.ok = true;
    s.source = model;
    s.listing = true;
    s.payload = std::move(t.bytes);
    return s;
}

}  // namespace

BasicProgramSource readBasicProgram(const std::vector<uint8_t>& bytes, TransferModel listingModel) {
    using programfile::Kind;
    const programfile::ProgramFile pf = programfile::classify(bytes);
    // One sentence per case: the classifier's.
    if (const std::string why = programfile::refusal(pf, programfile::Wanted::Basic); !why.empty()) return fail(why);
    if (pf.kind == Kind::BasicListing) return tokenize(bytes, listingModel);
    BasicProgramSource s;
    s.ok = true;
    s.source = pf.kind == Kind::BasicPC1600 ? TransferModel::PC1600 : TransferModel::PC1500;
    s.payload = pf.payload;
    return s;
}

BasicProgramSource readBasicProgramFile(const std::string& path, TransferModel listingModel) {
    errno = 0;
    std::ifstream in(calcu::files::toPath(path), std::ios::binary);
    if (!in) return fail("failed to open program file: " + path + " (" + std::strerror(errno) + ")");
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    BasicProgramSource s = readBasicProgram(bytes, listingModel);
    if (!s.ok) s.error = path + ": " + s.error;
    return s;
}

BasicListing detokenize(const std::vector<uint8_t>& records, TransferModel model) {
    return sharpdx::detokenize(deviceOf(model), records);
}

}  // namespace basic
