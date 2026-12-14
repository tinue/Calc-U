// The INSPECTOR of the Qt6 component set on the offscreen platform: an app
// session with the DebuggerPart and test-seg offering the INSPECTOR's test
// views (TestMachine::offerInspector), hosted as a frontend hosts it.
#include "TestHarness.hpp"
#include "debugger/DebuggerPart.hpp"
#include "TestMachines.hpp"
#include "qt6/FixedFont.hpp"
#include "qt6/InspectorPanel.hpp"
#include "qt6/SessionHost.hpp"
#include "sessions/AppSession.hpp"
#include "sessions/MachineSession.hpp"
#include "shell/TextFit.hpp"
#include <QAction>
#include <QApplication>
#include <QFontMetricsF>
#include <QHBoxLayout>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>

namespace {

using namespace calcu;

struct InspectorRig {
    debugger::DebuggerPart part{debugger::DebuggerSetup{}};
    std::unique_ptr<sessions::AppSession> session;
    std::unique_ptr<qt6::SessionHost> host;
    shell::Chrome chrome;
    explicit InspectorRig(bool views) {
        sessions::AppSessionSetup s;
        s.clock = [] { return pacing::WallTime{0}; };
        s.parts = {&part};
        s.hosting = sessions::Hosting::VirtualTime;
        session = std::make_unique<sessions::AppSession>(std::move(s));
        auto m = machine::test::buildTestMachine(machine::test::kSeg);
        m->offerInspector(views);
        session->machineSession().setMachine(std::move(m), {}, 0);
        session->advanceUnpaced(100);   // tells the parts of the machine
        host = std::make_unique<qt6::SessionHost>(*session, sessions::HostServices{});
    }
};

// Puts text into the INSPECTOR as the program part does.
struct TextPart final : sessions::SessionPart {
    sessions::StreamTopic* topic = nullptr;
    void attach(sessions::SessionSetup& setup) override {
        topic = &setup.streamTopic(debugger::kInspectorTextTopic, sessions::History::None);
    }
    void send(std::vector<std::string> lines, bool clear = false) {
        auto t = std::make_shared<debugger::InspectorText>();
        t->lines = std::move(lines);
        t->clear = clear;
        topic->append(std::move(t));
    }
    std::vector<std::string> log;   // the log's lines at the next flush
    void beforeFlush(sessions::SessionContext& c) override {
        for (std::string& l : log) c.log(std::move(l));
        log.clear();
    }
};

std::vector<std::string> labels(QMenu* m) {
    std::vector<std::string> out;
    for (QAction* a : m->actions()) out.push_back(a->text().toStdString() + (a->isEnabled() ? "" : " (off)"));
    return out;
}

} // namespace

TEST(qt6_inspector_pills_from_the_menu_and_views_as_text) {
    InspectorRig r(true);
    qt6::InspectorPanel panel(r.chrome, *r.host, QStringLiteral("insp"));
    QPushButton* own = panel.addPill(QStringLiteral("Own"), QStringLiteral("insp.own"));
    panel.resize(600, 300);
    panel.show();
    auto* presses = panel.findChild<QPushButton*>("insp.presses");
    auto* memory = panel.findChild<QPushButton*>("insp.memory");
    auto* dump = panel.findChild<QPushButton*>("insp.dump");
    auto* clear = panel.findChild<QPushButton*>("insp.clear");
    CHECK(presses && memory && dump && clear);
    if (!presses || !memory || !dump || !clear) return;
    CHECK(presses->isVisible() && presses->text() == QStringLiteral("Presses"));
    CHECK(memory->isVisible() && dump->isVisible());
    // Left to right: the view pills, the pill menus, the product's, Clear.
    QHBoxLayout* row = static_cast<QHBoxLayout*>(presses->parentWidget()->layout());
    CHECK(row->indexOf(presses) < row->indexOf(memory) && row->indexOf(memory) < row->indexOf(dump) &&
          row->indexOf(dump) < row->indexOf(own) && row->indexOf(own) + 1 == row->indexOf(clear));
    emit memory->menu()->aboutToShow();
    CHECK(labels(memory->menu()) == std::vector<std::string>{"Keys Down"});
    emit dump->menu()->aboutToShow();
    CHECK(labels(dump->menu()) == std::vector<std::string>{"Program (off)"});
    auto* out = panel.findChild<QPlainTextEdit*>("insp-output");
    CHECK(out && out->toPlainText().isEmpty() && !clear->isEnabled());
    presses->click();
    CHECK(out && out->toPlainText() == QStringLiteral("── Presses ──\npresses: 0"));
    panel.append({"product text"});
    CHECK(out && out->toPlainText().endsWith(QStringLiteral("\nproduct text")));
    clear->click();
    CHECK(out && out->toPlainText().isEmpty() && !clear->isEnabled());
}

// The session's own text is added as a view's; a `clear` empties the
// output first (a preset built a new machine).
TEST(qt6_inspector_text_of_the_session_and_its_clear) {
    debugger::DebuggerPart part{debugger::DebuggerSetup{}};
    TextPart text;
    sessions::AppSessionSetup s;
    s.clock = [] { return pacing::WallTime{0}; };
    s.parts = {&part, &text};
    s.hosting = sessions::Hosting::VirtualTime;
    sessions::AppSession session(std::move(s));
    session.machineSession().setMachine(machine::test::buildTestMachine(machine::test::kSeg), {}, 0);
    session.advanceUnpaced(100);
    qt6::SessionHost host(session, sessions::HostServices{});
    shell::Chrome chrome;
    qt6::InspectorPanel panel(chrome, host, QStringLiteral("insp"));
    auto* out = panel.findChild<QPlainTextEdit*>("insp-output");
    CHECK(out != nullptr);
    if (!out) return;
    const auto deliver = [&] {
        session.advanceUnpaced(1);
        QCoreApplication::processEvents();
    };
    text.send({"old.bin: Loaded 4 bytes."});
    deliver();
    CHECK(out->toPlainText() == QStringLiteral("old.bin: Loaded 4 bytes."));
    text.send({}, true);
    text.send({"go.asm: Loaded 1 byte.", "Start it:", "  CALL &C100"});
    deliver();
    CHECK(out->toPlainText() == QStringLiteral("go.asm: Loaded 1 byte.\nStart it:\n  CALL &C100"));
    // The log's lines follow, also behind a clear that came with them.
    text.log = {"one", "two"};
    deliver();
    CHECK(out->toPlainText().endsWith(QStringLiteral("CALL &C100\none\ntwo")));
    text.log = {"Preset p.yaml: model-a"};
    text.send({}, true);
    deliver();
    CHECK(out->toPlainText() == QStringLiteral("Preset p.yaml: model-a"));
}

TEST(qt6_inspector_without_views_has_clear_only) {
    InspectorRig r(false);
    qt6::InspectorPanel panel(r.chrome, *r.host, QStringLiteral("insp"));
    panel.show();
    CHECK(!panel.findChild<QPushButton*>("insp.memory")->isVisible());
    CHECK(!panel.findChild<QPushButton*>("insp.dump")->isVisible());
    CHECK(panel.findChild<QPushButton*>("insp.clear")->isVisible());
    int pills = 0;
    for (QPushButton* b : panel.findChildren<QPushButton*>())
        if (b->isVisible()) ++pills;
    CHECK_EQ(pills, 1);
}

// The output's text shrinks to the panel's width from the fixed font's size
// down to 7 px, and grows back when the panel is wide again.
TEST(qt6_inspector_text_fits_the_width) {
    InspectorRig r(true);
    qt6::InspectorPanel panel(r.chrome, *r.host, QStringLiteral("insp"));
    panel.resize(2000, 300);
    panel.show();
    auto* out = panel.findChild<QPlainTextEdit*>("insp-output");
    CHECK(out);
    if (!out) return;
    const int upper = qt6::fixedFont().pixelSize();
    const QString line(80, QLatin1Char('x'));
    panel.append({line.toStdString()});
    QApplication::processEvents();
    CHECK_EQ(out->font().pixelSize(), upper);
    // Room for the line at about 0.85 of the size.
    const double full = QFontMetricsF(qt6::fixedFont()).horizontalAdvance(line);
    panel.resize(static_cast<int>(full * 0.85) + 60, 300);
    QApplication::processEvents();
    const int fitted = out->font().pixelSize();
    CHECK(fitted < upper && fitted >= shell::textFitLeast(upper));
    QFont f = qt6::fixedFont();
    f.setPixelSize(fitted);
    CHECK(QFontMetricsF(f).horizontalAdvance(line) <= out->viewport()->width());
    panel.resize(200, 300);   // too narrow even at the least size: it scrolls
    QApplication::processEvents();
    CHECK_EQ(out->font().pixelSize(), shell::textFitLeast(upper));
    panel.resize(2000, 300);
    QApplication::processEvents();
    CHECK_EQ(out->font().pixelSize(), upper);
}
