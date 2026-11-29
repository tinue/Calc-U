#pragma once
#include <QString>
#include <QUrl>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "MainWindow.hpp"
#include "harness/DisplayText.hpp"
#include "sessions/Messages.hpp"

class QAction;

// The fixture of CalcU1403QtTests: the real window of Calc-U-1403, put
// together from the shell, over the product's session on the real ROMs, on
// the real clock, offscreen. Once per process: a temporary home and
// settings folder (nothing of the user's is read or written) and a ROM
// folder of its own with roms/'s files (with CALCU1403_QT_ROMS_MISSING it
// is empty). The file dialogs and the browser are replaced by recorders.
namespace qtfixture {

bool romsPresent();
bool romsMissingRun();   // CALCU1403_QT_ROMS_MISSING is set

struct Fixture {
    // `startupModel`: [startup] model of the run.
    explicit Fixture(const char* startupModel = "PC-1403H", bool started = true);
    ~Fixture();

    MainWindow& w() { return *window; }
    void run(int ms);   // events for `ms` of wall time
    // Events until `done` or `ms` passed; whether it came.
    bool waitFor(const std::function<bool()>& done, int ms = 10000);
    bool busy();
    // A command through the host, waited for (an operation: until it ends).
    calcu::sessions::ReplyMessage command(const std::string& name, calcu::sessions::Value args = {});
    QAction* action(const std::string& itemId) const;
    template <class W> W* find(const std::string& name) const {
        return window->findChild<W*>(QString::fromStdString(name));
    }
    std::string model();   // the control state's
    // The display as the session's `display` topic has it, read with the
    // ROM's glyphs: its rows and the indicators that are on.
    calcu::harness::DisplayText display();
    bool displayShows(const std::string& text);   // a row holds `text`

    std::unique_ptr<MainWindow> window;
    std::vector<QString> fileAsks;
    QString fileAnswer;
    std::vector<QUrl> opened;
};

} // namespace qtfixture
