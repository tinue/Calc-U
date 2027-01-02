// Magnetic card format 3 read and written by the
// kind's codec, the content of a card and
// the bank an in-file side builds, the module cue cards from
// the module files.

#include "TestHarness.hpp"
#include "TestRoms.hpp"
#include "../app/Bcd.hpp"
#include "../app/ModuleCatalog.hpp"
#include "../app/Settings.hpp"
#include "settings/Paths.hpp"
#include "../app/ModuleCueCards.hpp"
#include "../app/ModuleImage.hpp"
#include "../core/ModuleFile.hpp"
#include "../app/TIMagneticCardKind.hpp"
#include "../app/TextUtil.hpp"
#include "../core/TICatalogue.hpp"
#include "media/Shelf.hpp"
#include <map>
#include <set>

using namespace cu59;
using calcu::media::MediumCodec;
using calcu::media::ReadOutcome;

namespace {

const MediumCodec& codec() { return *magneticCardKind().codec; }

ReadOutcome read(const std::string& text) { return codec().read(text, {}); }

/// A bank as the ROM writes it: header, 30 rows of a pattern, checksum.
std::vector<std::uint8_t> bank(int number, std::uint8_t fill, bool program = true) {
    std::vector<std::uint8_t> d(kCardBankBytes, fill);
    d[0] = 0x16;
    d[1] = program ? 0x11 : 0x10;
    d[2] = pageByteOfBank(number);
    d[3] = 0x00;
    d[244] = d[245] = 0x07;
    return d;
}

std::shared_ptr<TIMagneticCardData> card(std::optional<std::vector<std::uint8_t>> s0, std::optional<std::vector<std::uint8_t>> s1) {
    auto c = std::make_shared<TIMagneticCardData>();
    if (s0) c->sides[0] = *s0;
    if (s1) c->sides[1] = *s1;
    return c;
}

std::string fileOf(const TIMagneticCardData& c, const std::string& name = "Prog", const std::string& description = "",
                   bool isTemplate = false, std::optional<CueCardContent> cue = std::nullopt) {
    return writeMagneticCardFile(c, name, description, isTemplate, cue, "2026-11-16T10:00:00Z");
}

std::vector<std::uint8_t> sideOf(const ReadOutcome& r, int side) {
    const auto c = magneticCardOf(r.info.content);
    if (!c) return {};
    const auto* b = std::get_if<std::vector<std::uint8_t>>(&c->sides[static_cast<std::size_t>(side)]);
    return b ? *b : std::vector<std::uint8_t>{};
}

std::string replaced(std::string s, const std::string& from, const std::string& to) {
    const auto at = s.find(from);
    if (at != std::string::npos) s.replace(at, from.size(), to);
    return s;
}

std::vector<std::uint8_t> hexFixture(const std::string& name) {
    std::vector<std::uint8_t> out;
    const std::string text = testroms::readFile("tests/fixtures/cards/" + name).value_or("");
    for (auto line : splitLines(text))
        for (auto t : splitWhitespace(stripInlineComment(line))) out.push_back(static_cast<std::uint8_t>(std::stoi(std::string(t), nullptr, 16)));
    return out;
}

RegisterNibbles value(const char* text) { return *parseDecimal(text); }

} // namespace

// ── Codec, read ──────────────────────────────────────────────────────────────

// The card file's comment line and `saved:`.
TEST(magnetic_card_comment_and_saved) {
    const std::string text = fileOf(*card(bank(1, 0x12), std::nullopt), "Mine");
    CHECK(text.rfind("# Calc-U-59 magnetic card\nformat: ti59-magnetic-card\n", 0) == 0);
    CHECK(text.find("\nsaved: 2026-11-16T10:00:00Z\n") != std::string::npos);
    CHECK(read(text).status == ReadOutcome::Status::Read);
}

TEST(reads_format_3_both_sides_and_one_side) {
    const auto both = card(bank(1, 0x12), bank(2, 0x34, false));
    CueCardContent cue;
    cue.title = "My Program";
    cue.labels[5] = "run";
    const std::string text = fileOf(*both, "My Program", "Bank 1 and 2", false, cue);
    CHECK(text.rfind("# Calc-U-59 magnetic card\nformat: ti59-magnetic-card\nformat-version: 3\ncard-name: \"My Program\"\n", 0) == 0);
    CHECK(text.find("    encoding: register-hex\n    bytes: |\n      R000: 12 12") != std::string::npos);
    CHECK(text.find("      R030: 34 34") != std::string::npos);   // the row labels of bank 2
    const ReadOutcome r = read(text);
    CHECK(r.status == ReadOutcome::Status::Read);
    CHECK_EQ(r.info.name, std::string("My Program"));
    CHECK_EQ(r.info.description, std::string("Bank 1 and 2"));
    CHECK(sideOf(r, 0) == bank(1, 0x12));
    CHECK(sideOf(r, 1) == bank(2, 0x34, false));
    const auto c = magneticCardOf(r.info.content);
    CHECK(c && cardLabelOf(*c) && cardLabelOf(*c)->cueCard && cardLabelOf(*c)->cueCard->labels[5] == "run");
    // One side only: the other is fresh.
    const ReadOutcome one = read(fileOf(*card(std::nullopt, bank(4, 0x01))));
    CHECK(one.status == ReadOutcome::Status::Read);
    const auto oc = magneticCardOf(one.info.content);
    CHECK(oc && std::holds_alternative<std::monostate>(oc->sides[0]) && sideBank(oc->sides[1]) == 4);
    // A fresh card: `sides: {}`.
    const ReadOutcome fresh = read(fileOf(TIMagneticCardData{}));
    CHECK(fresh.status == ReadOutcome::Status::Read);
}

TEST(refused_whole_missing_side_key_rows_unknown_key_cue_card_key) {
    const std::string good = fileOf(*card(bank(1, 0x12), std::nullopt));
    CHECK(read(good).status == ReadOutcome::Status::Read);
    const auto unreadable = [](const std::string& t) { return read(t).status == ReadOutcome::Status::Unreadable; };
    CHECK(unreadable(replaced(good, "    checksum: 0x07\n", "")));                      // a missing side key
    CHECK(unreadable(replaced(good, "      R029:", "      #R029:")));                   // 29 rows
    CHECK(unreadable(replaced(good, "      R000: 12 12 12 12 12 12 12 12\n", "      R000: 12 12 12 12 12 12 12 12\n      R000: 12 12 12 12 12 12 12 12\n")));   // 31
    CHECK(unreadable(good + "colour: red\n"));                                         // an unknown key at the top
    CHECK(unreadable(replaced(good, "    bank: 1\n", "    bank: 1\n    owner: me\n")));   // and in a side
    CHECK(unreadable(replaced(good, "  title: Prog\n", "  title: Prog\n  Template: MagnetCard\n")));   // the cue card's (cue-card.md §3)
    CHECK(unreadable(replaced(good, "sides:\n  0:", "sides:\n  2:")));
    CHECK(unreadable(replaced(good, "card-name: \"Prog\"\n", "")));
    const ReadOutcome r = read(replaced(good, "    checksum: 0x07\n", ""));
    CHECK(r.problem.find("checksum") != std::string::npos);   // one sentence why
}

TEST(keys_exact_fixed_values_of_sides_any_case) {
    const std::string good = fileOf(*card(bank(1, 0x12), std::nullopt));
    CHECK(read(replaced(good, "data-type: program", "data-type: PROGRAM")).status == ReadOutcome::Status::Read);
    CHECK(read(replaced(good, "encoding: register-hex", "encoding: Register-Hex")).status == ReadOutcome::Status::Read);
    CHECK(read(replaced(good, "protection: false", "protection: False")).status == ReadOutcome::Status::Read);
    CHECK(read(replaced(good, "format: ti59-magnetic-card", "format: TI59-Magnetic-Card")).status == ReadOutcome::Status::Unreadable);   // the header as written
    CHECK(read(replaced(good, "    bank: 1\n", "    Bank: 1\n")).status == ReadOutcome::Status::Unreadable);   // keys exactly
    CHECK(read(replaced(good, "card-name:", "Card-Name:")).status == ReadOutcome::Status::Unreadable);
}

TEST(other_version_unreadable) {
    const std::string good = fileOf(*card(bank(1, 0x12), std::nullopt));
    const ReadOutcome older = read(replaced(good, "format-version: 3", "format-version: 2"));
    CHECK(older.status == ReadOutcome::Status::Unreadable);
    CHECK_EQ(older.problem, std::string("unsupported magnetic card format-version 2 (this build reads 3)."));
    CHECK(read(replaced(good, "format-version: 3", "format-version: 4")).status == ReadOutcome::Status::Unreadable);
    CHECK_EQ(read("card-name: X\nsides: {}\n").problem,
             std::string("not a magnetic card file (expected 'format: ti59-magnetic-card')."));
}

TEST(info_name_description_template_no_switch) {
    const std::string t = fileOf(*card(bank(1, 0x12), std::nullopt), "Tpl", "A template", true);
    const ReadOutcome r = read(t);
    CHECK(r.status == ReadOutcome::Status::Read);
    CHECK(r.info.isTemplate && r.info.name == "Tpl" && r.info.description == "A template");
    CHECK(!r.info.hasWriteProtect && !r.info.writeProtected);
    CHECK(r.info.formatVersion == 3);
    const auto& k = magneticCardKind();
    CHECK(k.implicitTemplates.size() == 1 && k.implicitTemplates[0].name == "Fresh card");   // no file
    CHECK(k.words.insertStep == "card" && k.words.armStep == "arm" && k.words.inFileKey == "card" && k.words.ejectWord.empty());
}

TEST(bom_or_not_utf8_unreadable) {
    const std::string good = fileOf(*card(bank(1, 0x12), std::nullopt));
    const ReadOutcome bom = read("\xEF\xBB\xBF" + good);
    CHECK(bom.status == ReadOutcome::Status::Unreadable && bom.problem.find("UTF-8") != std::string::npos);
    const ReadOutcome latin = read(replaced(good, "card-name: \"Prog\"", "card-name: \"Pr\xE9g\""));
    CHECK(latin.status == ReadOutcome::Status::Unreadable && latin.problem.find("UTF-8") != std::string::npos);
    CHECK(latin.problem.find("size") == std::string::npos);
}

// ── Codec, write ─────────────────────────────────────────────────────────────

namespace {
std::string write(const MediumCodec::Write& w) {
    std::string problem;
    auto files = codec().write(w, problem);
    return files.empty() ? "ERROR " + problem : files.front().bytes;
}
} // namespace

TEST(written_whole_in_key_order_only_written_side) {
    CueCardContent cue;
    cue.title = "Kept title";
    const std::string source = fileOf(*card(bank(1, 0x11), bank(2, 0x22)), "Shared", "kept", false, cue);
    auto written = card(bank(3, 0x33), bank(4, 0x44));   // what the place has: side 1 written now
    written->lastWritten = 1;
    MediumCodec::Write w;
    w.name = "Shared";
    w.content = written;
    w.source = source;
    w.savedAt = "2026-11-17T08:00:00Z";
    const std::string out = write(w);
    const ReadOutcome r = read(out);
    CHECK(r.status == ReadOutcome::Status::Read);
    CHECK(sideOf(r, 0) == bank(1, 0x11));   // the side not written: as the file holds it
    CHECK(sideOf(r, 1) == bank(4, 0x44));
    CHECK_EQ(r.info.description, std::string("kept"));
    CHECK(out.find("title: Kept title") != std::string::npos);
    // The key order of media.md §1.1.
    std::vector<std::size_t> at;
    for (const char* k : {"format:", "format-version:", "card-name:", "description:", "saved:", "cue-card:", "sides:"})
        at.push_back(out.find(std::string("\n") + k) == std::string::npos ? out.find(k) : out.find(std::string("\n") + k));
    CHECK(std::is_sorted(at.begin(), at.end()));
}

TEST(saved_set_comments_dropped) {
    const std::string source = "# a comment\n" + fileOf(*card(bank(1, 0x11), std::nullopt));
    CHECK(read(source).status == ReadOutcome::Status::Read);   // comments are allowed
    auto c = card(bank(1, 0x55), std::nullopt);
    c->lastWritten = 0;
    MediumCodec::Write w;
    w.name = "Prog";
    w.content = c;
    w.source = source;
    w.savedAt = "2026-11-17T09:30:00Z";
    const std::string out = write(w);
    CHECK(out.find("saved: 2026-11-17T09:30:00Z\n") != std::string::npos);
    CHECK(out.find("# a comment") == std::string::npos);
}

TEST(template_never_written) {
    // The kind's template is never handed to the codec: the library writes an
    // instance only; here, the fresh card started by a name.
    calcu::testing::TempFolder folder("calcu59-template");
    const auto fresh = magneticCardKind().implicitTemplates[0].make();
    const auto c = magneticCardOf(fresh);
    CHECK(c && std::holds_alternative<std::monostate>(c->sides[0]) && std::holds_alternative<std::monostate>(c->sides[1]));
    // A first write without a source: both sides as the content has them, a cue card titled with the name.
    auto first = card(bank(1, 0x66), std::nullopt);
    first->lastWritten = 0;
    MediumCodec::Write w;
    w.name = "Started";
    w.content = first;
    const std::string out = write(w);
    CHECK(out.find("cue-card:\n  title: Started\n") != std::string::npos);
    CHECK(sideOf(read(out), 0) == bank(1, 0x66));
}

TEST(opened_card_written_back_where_it_lies) {
    // An opened card's binding path is its own file; the library
    // writes there; the codec keeps its keys (above). Checked
    // through the session in card_flows_tests.cpp (the dropped card cases).
    auto c = card(bank(1, 0x10), std::nullopt);
    c->lastWritten = 0;
    MediumCodec::Write w;
    w.name = "Opened";
    w.content = c;
    w.source = fileOf(*card(bank(2, 0x20), bank(3, 0x30)), "Opened", "elsewhere");
    const ReadOutcome r = read(write(w));
    CHECK(r.info.description == "elsewhere" && sideOf(r, 0) == bank(1, 0x10) && sideOf(r, 1) == bank(3, 0x30));
}

TEST(other_side_kept_as_the_file_holds_it) {
    // Fitted with side 1 fresh; another device wrote side 1 since; side 0 written here.
    auto fitted = card(bank(1, 0x01), std::nullopt);
    fitted->sides[0] = bank(1, 0x02);
    fitted->lastWritten = 0;
    MediumCodec::Write w;
    w.name = "Two";
    w.content = fitted;
    w.source = fileOf(*card(bank(1, 0x01), bank(2, 0x77)), "Two");   // the file now (re-read)
    const ReadOutcome r = read(write(w));
    CHECK(sideOf(r, 0) == bank(1, 0x02));
    CHECK(sideOf(r, 1) == bank(2, 0x77));
    // A source that cannot be read: no write.
    w.source = "Calc-U-59 Card 2.0\nbroken";
    CHECK(write(w).rfind("ERROR ", 0) == 0);
}

// ── Content, bank builder ────────────────────────────────────────────────────

TEST(side_holds_any_bank_either_side) {
    auto c = card(bank(4, 0x01), bank(4, 0x02));   // both sides the same bank
    CHECK(sideBank(c->sides[0]) == 4 && sideBank(c->sides[1]) == 4);
    TICardSideDef def;
    def.bank = 2;
    c->sides[0] = def;
    CHECK(sideBank(c->sides[0]) == 2);
    CHECK(!sideBank(TIMagneticCardData::Side{}));
    const ReadOutcome r = read(fileOf(*card(bank(3, 0x09), bank(1, 0x08))));
    CHECK(sideBank(magneticCardOf(r.info.content)->sides[0]) == 3 && sideBank(magneticCardOf(r.info.content)->sides[1]) == 1);
    // 30 registers, a checksum, the header of the bank.
    CHECK_EQ(kCardBankBytes, std::size_t{246});
}

TEST(built_bank_is_the_roms_bank) {
    // The fixtures were written by the TI-59 ROM (n Write, read back with the
    // headless reader): a data bank and a protected program bank.
    TICardSideDef data;
    data.bank = 4;
    data.registers = {{0, value("1.5")}, {29, value("2.25e-7")}};
    CHECK(buildCardBank(data, 60) == hexFixture("bank4-data.hex"));
    TICardSideDef program;
    program.bank = 1;
    program.isProtected = true;
    program.steps = {{0, 1}, {1, 94}, {2, 96}, {3, 91}};   // 1 +/- Write R/S
    CHECK(buildCardBank(program, 60) == hexFixture("bank1-protected.hex"));
}

TEST(partition_of_the_item_or_the_calculators) {
    TICardSideDef p;
    p.bank = 1;
    p.steps = {{0, 1}};
    const auto withMachine = buildCardBank(p, 60);
    CHECK_EQ(int(withMachine[0]), 0x16);   // 60 program registers
    CHECK_EQ(int(withMachine[1]), 0x11);   // bank 1 entirely in program memory
    p.partitionSteps = 160;                // the item's: 20 registers
    const auto own = buildCardBank(p, 60);
    CHECK_EQ(int(own[0]), 0x12);
    CHECK_EQ(int(own[1]), 0x10);
    CHECK(registerInBank(0, 4) && registerInBank(29, 4) && !registerInBank(30, 4) && registerInBank(90, 1) && !registerInBank(89, 1));
    CHECK(stepInBank(480, 3) && !stepInBank(479, 3) && firstStepOfBank(2) == 240);
}

// ── Module cue cards ─────────────────────────────────────────────────────────

TEST(the_modules_have_their_cue_cards) {
    SKIP_UNLESS(testroms::romSet() != nullptr, "the ROMs are not fetched (roms/fetch_roms.sh)");
    // Programs with a card of their own. SE's seven and AG's sixteen are
    // written from their ROMs and TI's short guide of AG; the last program of RE, SE and AG is empty; the user runs only program 1 of RP, the
    // others are subroutines of the programs it converts.
    const std::map<std::string, int> own = {{"ML", 25}, {"ST", 22}, {"RE", 16}, {"SY", 25}, {"NG", 30}, {"AV", 23},
                                            {"LE", 21}, {"SA", 15}, {"BD", 11}, {"MU", 21}, {"EE", 19}, {"SE", 7},
                                            {"AG", 16},  {"RP", 1}};
    for (const auto& m : allModuleMetadata(*testroms::romSet())) {
        const auto cards = moduleCueCards(*testroms::romSet(), m.id);
        int have = 0;
        for (const auto& [n, c] : cards) {
            CHECK(c.template_ == CueCardTemplate::SolidState);
            if (c.title != m.menuTitle || c.id != m.id) ++have;
        }
        const int want = own.count(m.id) ? own.at(m.id) : -1;
        if (have != want) std::printf("  %s: %d cards\n", m.id.c_str(), have);
        CHECK_EQ(have, want);
    }
    const auto ml = moduleCueCards(*testroms::romSet(), "ML");
    CHECK(ml.count(1) && ml.at(1).id == "ML-01" && ml.at(1).title == "MASTER LIBRARY DIAGNOSTIC");
    CHECK(ml.count(2) && ml.at(2).labels[3].empty() && ml.at(2).labels[1] == "→A^{-1}");
    CHECK(ml.count(20) && ml.at(20).labels[1] == kCueCardInvisibleMarker);   // its A′ is two cells wide
}

// The list has the user's programs; the card of any other says what it is.
TEST(programs_that_are_not_the_users) {
    SKIP_UNLESS(testroms::romSet() != nullptr, "the ROMs are not fetched (roms/fetch_roms.sh)");
    const std::map<std::string, std::size_t> left = {{"RE", 1}, {"SE", 2}, {"AG", 1}, {"RP", 63}};
    for (const auto& m : tiModules()) {
        const auto cards = moduleCueCards(*testroms::romSet(), m.id);
        const auto labels = programLabels(cards, m.id);
        CHECK_EQ(cards.size() - labels.size(), left.count(m.id) ? left.at(m.id) : std::size_t{0});
        for (const auto& [n, c] : cards) CHECK_EQ(labels.count(n) == 0, c.row1 == "INTERNAL MODULE USE");
    }
}

TEST(every_program_of_every_module_has_a_card) {
    SKIP_UNLESS(testroms::romSet() != nullptr, "the ROMs are not fetched (roms/fetch_roms.sh)");
    for (const auto& m : tiModules()) {
        // The number of programs: the module's ROM header (app/ModuleImage.hpp).
        const auto* bytes = testroms::romSet()->bytes(std::string(m.id) + ".rom.yaml");
        CHECK(bytes != nullptr);
        if (!bytes) continue;
        std::string error;
        const TIModuleFile f = readModuleFile({reinterpret_cast<const char*>(bytes->data()), bytes->size()}, error);
        CHECK(error.empty() && f.rom.size() > 1);
        if (f.rom.size() < 2) continue;
        const int programs = (f.rom[0] >> 4) * 10 + (f.rom[0] & 0xF);   // byte 0: the program count (BCD)
        const auto cards = moduleCueCards(*testroms::romSet(), m.id);
        std::set<int> want, have;
        for (int i = 1; i <= programs; ++i) want.insert(i);
        for (const auto& [n, c] : cards) have.insert(n);
        if (want != have) std::printf("  %s: %d programs, %zu cards\n", m.id, programs, cards.size());
        CHECK(want == have);
    }
}

TEST(no_stand_in_made_at_run_time) {
    // A module file without `cue-cards:` gives none: nothing is made up.
    const auto* ml = testroms::romSet() ? testroms::romSet()->bytes("ML.rom.yaml") : nullptr;
    SKIP_UNLESS(ml != nullptr, "the ROMs are not fetched (roms/fetch_roms.sh)");
    std::string text(ml->begin(), ml->end());
    text = text.substr(0, text.find("cue-cards:"));
    CHECK(moduleCueCardsOf(text, "ML.rom.yaml").empty());
    std::string problem;
    CHECK(moduleCueCards(*testroms::romSet(), "XX", [&](const std::string& p) { problem = p; }).empty());
    CHECK(problem.find("XX.rom.yaml") != std::string::npos);
}

// A template's insert notice is read, and a card written from it (Name &
// Save) keeps it.
TEST(magnetic_card_insert_notice_read_and_kept) {
    const std::string text = writeMagneticCardFile(*card(bank(1, 0x22), std::nullopt), "Setup", "", true, std::nullopt,
                                                   "2026-11-16T10:00:00Z", "Read side 2 first.");
    CHECK(text.find("insert-notice: \"Read side 2 first.\"\ntemplate: true\n") != std::string::npos);
    const ReadOutcome r = read(text);
    CHECK(r.status == ReadOutcome::Status::Read && r.info.isTemplate && r.info.insertNotice == "Read side 2 first.");
    MediumCodec::Write w;
    w.name = "Mine";
    w.content = r.info.content;
    w.source = text;
    std::string problem;
    const auto out = codec().write(w, problem);
    CHECK(out.size() == 1 && out[0].bytes.find("insert-notice: \"Read side 2 first.\"\n") != std::string::npos &&
          out[0].bytes.find("template:") == std::string::npos);
}
