// media/Floppy: the Sharp pocket floppy's file (version 3, version 2 read),
// its codec and the disk place.
#include "TestHarness.hpp"
#include "media/Floppy.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace calcu::media;

namespace {

std::vector<std::uint8_t> patternedImage() {
    std::vector<std::uint8_t> image(kFloppyImageSize, 0);
    std::uint32_t x = 12345;
    for (std::size_t i = 0; i < kFloppySideSize; i += 3) {   // side 0: noise; side 1: blank
        x = x * 1103515245u + 12345u;
        image[i] = static_cast<std::uint8_t>(x >> 16);
    }
    return image;
}

std::size_t countLines(const std::string& s) {
    std::size_t n = 0;
    for (char c : s) n += (c == '\n');
    return n;
}

const char* kSaved = "2026-01-01T00:00:00Z";

} // namespace

TEST(floppy_file_round_trips_both_sides) {
    const auto image = patternedImage();
    const std::string text = formatFloppyFile("Calc-U-1600", "My Disk", image, false, "", kSaved);
    CHECK(text.rfind("# Calc-U-1600 floppy disk image\n", 0) == 0);
    CHECK(text.find("format: sharp-floppy\n") != std::string::npos);
    CHECK(text.find("format-version: 3\n") != std::string::npos);
    CHECK(text.find("\n  0:\n") != std::string::npos && text.find("\n  1:\n") != std::string::npos);
    FloppyFile f;
    std::string err;
    CHECK(parseFloppyFile(text, &f, &err));
    CHECK(f.header.name == "My Disk");
    CHECK(f.image == image);
}

// A file of Calc-U-1600 0.9 (`ce1600f-floppy`, version 2): the same body.
TEST(floppy_file_reads_version_2) {
    const auto image = patternedImage();
    std::string text = formatFloppyFile("Calc-U-1600", "Old", image, true, "", kSaved);
    text.replace(text.find("sharp-floppy"), 12, "ce1600f-floppy");
    text.replace(text.find("format-version: 3"), 17, "format-version: 2");
    FloppyFile f;
    std::string err;
    CHECK(parseFloppyFile(text, &f, &err));
    CHECK(f.header.name == "Old" && f.header.isTemplate && f.image == image);
    // Version 3 under the old tag, or 2 under the new one, is no such file.
    std::string mixed = formatFloppyFile("Calc-U-1600", "M", image, false, "", kSaved);
    mixed.replace(mixed.find("format-version: 3"), 17, "format-version: 2");
    CHECK(!parseFloppyFile(mixed, &f, &err));
}

TEST(floppy_file_description_round_trips) {
    const std::vector<std::uint8_t> blank(kFloppyImageSize, 0);
    for (const std::string& d : {std::string("Two formatted sides"), std::string("The \"Progs\" disk")}) {
        FloppyFile f;
        std::string err;
        CHECK(parseFloppyFile(formatFloppyFile("Calc-U-1600", "D", blank, false, d, kSaved), &f, &err));
        CHECK(f.header.description == d);
    }
}

TEST(floppy_file_blank_disk_is_compact) {
    const std::vector<std::uint8_t> blank(kFloppyImageSize, 0);
    const std::string text = formatFloppyFile("Calc-U-1600", "Empty", blank, false, "", kSaved);
    CHECK(text.find("      $0000: 00...\n") != std::string::npos);
    CHECK(countLines(text) < 20);
}

TEST(floppy_file_rejects_unknown_version_and_wrong_side_size) {
    const std::string good = formatFloppyFile("Calc-U-1600", "V", std::vector<std::uint8_t>(kFloppyImageSize, 0), false, "", kSaved);
    FloppyFile f;
    std::string err;
    std::string v4 = good;
    v4.replace(v4.find("format-version: 3"), 17, "format-version: 4");
    CHECK(!parseFloppyFile(v4, &f, &err));
    std::string wrongFormat = good;
    wrongFormat.replace(wrongFormat.find("sharp-floppy"), 12, "something-el");
    CHECK(!parseFloppyFile(wrongFormat, &f, &err));
    std::string shortSide = good;
    const std::size_t b = shortSide.find("  1:");
    const std::size_t run = shortSide.find("$0000: 00...", b);
    shortSide.replace(run, 12, "$0000: 00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00");
    CHECK(!parseFloppyFile(shortSide, &f, &err));
    CHECK(err.find("side '1'") != std::string::npos);
}

// The codec reads a disk and writes it back as version 3 with its product's
// comment, keeping the source's description.
TEST(floppy_codec_round_trip) {
    const FloppyCodec codec("Calc-U-1600");
    const KindDecl k = floppyKind(codec, "");
    CHECK_EQ(k.id, std::string("floppy-disk"));
    CHECK_EQ(k.suffix, std::string(".floppy.yaml"));
    const std::string source = formatFloppyFile("Calc-U-1600", "Src", patternedImage(), false, "kept", kSaved);
    const ReadOutcome r = codec.read(source, {});
    CHECK(r.status == ReadOutcome::Status::Read && r.info.name == "Src");
    MediumCodec::Write w;
    w.name = "Copy";
    w.content = r.info.content;
    w.source = source;
    w.savedAt = kSaved;
    std::string problem;
    const auto out = codec.write(w, problem);
    CHECK(out.size() == 1 && out[0].bytes.rfind("# Calc-U-1600 floppy disk image\n", 0) == 0);
    CHECK(out.size() == 1 && out[0].bytes.find("description: \"kept\"") != std::string::npos);
    w.name = "Bad \"name\"";
    CHECK(codec.write(w, problem).empty());
}

// The disk place over a drive's calls: in, the side, out; active is the
// drive's lamp.
TEST(floppy_disk_place) {
    std::vector<std::uint8_t> disk;
    int side = 0;
    bool lamp = false;
    DiskPlace::Drive d;
    d.attached = [] { return true; };
    d.hasDisk = [&] { return !disk.empty(); };
    d.active = [&] { return lamp; };
    d.load = [&](const std::uint8_t* p, std::size_t n) {
        disk.assign(p, p + n);
        return true;
    };
    d.eject = [&] { disk.clear(); };
    d.image = [&] { return disk; };
    d.revision = [] { return std::uint64_t{0}; };
    d.side = [&] { return side; };
    d.setSide = [&](int s) { side = s; };
    DiskPlace place(calcu::machine::MediaPlaceId{"floppy"}, "CE-140F", d);
    CHECK(!place.side());
    CHECK(!place.insert(std::make_shared<FloppyContent>(std::vector<std::uint8_t>(10, 0)), 0).ok);
    CHECK(place.insert(std::make_shared<FloppyContent>(patternedImage()), 1).ok);
    CHECK(place.side() == std::optional<int>(1));
    CHECK(!place.active());
    lamp = true;
    CHECK(place.active());
    const Content out = place.eject();
    CHECK(out && !place.side());
}
