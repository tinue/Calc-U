// The calculator's volume ([sound] volume): SettingsPart hands it to the
// session at the first call and at each change; the audio sink gets the
// machine's sound scaled by it, a recorder the sound as made. The test
// machine plays a square wave of +-8000.
#include "../../settings/tests/TestProduct.hpp"
#include "TestFrontend.hpp"
#include "TestHarness.hpp"
#include "TestMachines.hpp"
#include "sessions/AppSession.hpp"
#include "sessions/MachineSession.hpp"
#include "sessions/SoundVolume.hpp"
#include "shell/Inputs.hpp"
#include "shell/SettingsModel.hpp"
#include "shell/SettingsPart.hpp"
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>

using namespace calcu;
using namespace calcu::shell;
namespace sett = calcu::settings;
using sessions::Value;

namespace {

const sett::ProductDecl& withVolume() {
    static const sett::ProductDecl decl = [] {
        sett::ProductDecl d = sett::test::testProduct();
        d.keys.push_back(sett::family::soundVolume());
        return d;
    }();
    return decl;
}

// A product with the volume, its settings file holding `ini`, a sound
// machine, a sink and a recorder listening.
struct Rig {
    sett::test::TempDir home{"calcu-volume"};
    sett::SettingsFile file;
    std::unique_ptr<sett::Paths> paths;
    std::unique_ptr<SettingsPart> part;
    std::unique_ptr<sessions::AppSession> session;
    sessions::test::TestFrontend sink, recorder;
    sessions::ListenerId sinkId = 0;

    static sett::SettingsFile open(const sett::test::TempDir& home, const std::string& ini) {
        const std::string path = home.str() + "/settings/Test-Product.ini";
        if (!ini.empty()) {
            std::filesystem::create_directories(home.str() + "/settings");
            sett::test::writeText(path, "format-version = 1\n" + ini);
        }
        return sett::SettingsFile::open(withVolume(), path);
    }
    explicit Rig(const std::string& ini = {}) : file(open(home, ini)) {
        sett::HostDirs dirs;
        dirs.home = home.str();
        dirs.settingsBase = home.str() + "/settings";
        paths = std::make_unique<sett::Paths>(file, dirs);
        SettingsPartSetup s;
        s.file = &file;
        s.paths = paths.get();
        part = std::make_unique<SettingsPart>(std::move(s));
        sessions::AppSessionSetup a;
        a.clock = [this] { return now; };
        a.hostTime = [] { return std::chrono::system_clock::time_point{}; };
        a.parts = {part.get()};
        a.hosting = sessions::Hosting::Paced;
        session = std::make_unique<sessions::AppSession>(std::move(a));
        auto m = machine::test::buildTestMachine(machine::test::kDot, std::nullopt, {}, 8000);
        m->busy = {"a test's computation"};   // it computes, so its time runs
        session->machineSession().setMachine(std::move(m), pacing::PacingProfile{std::chrono::microseconds(16'667), false}, 8000);
        sessions::HostServices offers;
        offers.offered = {sessions::HostService::AudioSink};
        sinkId = session->listen(sink, offers);
        sessions::HostServices records;
        records.recordsSound = true;
        session->listen(recorder, records);
    }
    pacing::WallTime now{0};
    void call() {
        now += std::chrono::milliseconds(20);
        session->call(now);
    }
    void setVolume(int v) {
        session->send(sinkId, {commands::kSetSetting,
                               Value::object({{"section", "sound"}, {"key", "volume"}, {"value", std::int64_t{v}}})});
    }
};

// The loudest sample of the samples a listener got from `from` on.
int loudest(const sessions::test::TestFrontend& fe, std::size_t from = 0) {
    int m = 0;
    for (std::size_t i = from; i < fe.log.size(); ++i)
        if (const auto* s = std::get_if<sessions::SoundSamples>(&fe.log[i]))
            for (std::int16_t x : s->mono) m = std::max(m, std::abs(int(x)));
    return m;
}

} // namespace

TEST(volume_gain_rule) {
    CHECK_EQ(sessions::volumeGain(0), 0.0);
    CHECK_EQ(sessions::volumeGain(50), 0.25);
    CHECK_EQ(sessions::volumeGain(100), 1.0);
    CHECK_EQ(sessions::volumeGain(150), 1.0);   // clamped
}

// The default, 50: the sink gets a quarter of the amplitude, the recorder all.
TEST(volume_default_reaches_the_sink_only) {
    Rig r;
    for (int i = 0; i < 3; ++i) r.call();
    CHECK_EQ(loudest(r.recorder), 8000);
    CHECK_EQ(loudest(r.sink), 2000);
}

// The file's value from the first call on; a change at once.
TEST(volume_from_the_file_and_changed_live) {
    Rig r("[sound]\nvolume = 100\n");
    r.call();
    r.call();
    CHECK_EQ(loudest(r.sink), 8000);
    r.setVolume(10);
    std::size_t mark = r.sink.log.size();
    r.call();
    CHECK_EQ(loudest(r.sink, mark), 80);   // 0.1 squared
    CHECK_EQ(r.file.integer("sound", "volume"), 10L);
    // 0: silence; the sink closes after a second of it.
    r.setVolume(0);
    mark = r.sink.log.size();
    for (int i = 0; i < 60; ++i) r.call();
    CHECK_EQ(loudest(r.sink, mark), 0);
    CHECK(r.sink.count<sessions::SoundStop>() >= 1);
    CHECK_EQ(loudest(r.recorder, 0), 8000);
}

// The dialog: a Sound section after General with the volume's slider, only
// for a product that declares the key.
TEST(volume_row_is_a_slider_in_sound) {
    const DialogSpec with = familySections(withVolume());
    CHECK(with.sections.size() >= 2);
    if (with.sections.size() < 2) return;
    CHECK_EQ(with.sections[0].title, std::string("General"));
    CHECK_EQ(with.sections[1].title, std::string("Sound"));
    CHECK(with.sections[1].rows.size() == 1 && with.sections[1].rows[0].widget == DialogRow::Widget::Slider);
    CHECK_EQ(with.sections[1].rows[0].label, std::string("Volume"));
    for (const auto& s : familySections(sett::test::testProduct()).sections) CHECK(s.title != "Sound");
    CHECK(sett::checkDeclaration(withVolume()).empty());
}
