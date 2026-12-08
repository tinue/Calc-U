#pragma once
#include "opening/ProgramLoader.hpp"
#include "sessions/Value.hpp"
#include <QByteArray>
#include <QObject>
#include <QString>
#include <optional>

// The program flows of a Qt6 window whose product has a program loader
// (ShellProduct::programSuffixes; opening/ProgramPart in the session): File ▸
// Load Program… (a file dialog that starts in, and remembers, Settings'
// programs folder) hands the file to the session's `open` as a drop does
// (`program`: a preset is refused); a program file the session opened by
// any way with a window (SessionHost::programOpened) runs the flow of its
// kind. Which program of a container is asked when it holds several;
// headerless machine code asks its address (CodeAddressDialog); loaded code
// shows how to keep and start it where the loader says, and its starting
// command, if any, is typed, ready to run. A refusal is the session's
// notice, or a warning with its sentence. The Shell makes it and carries
// out the item.

namespace calcu::qt6 {

class Shell;

class ProgramLoading : public QObject {
    Q_OBJECT
public:
    explicit ProgramLoading(Shell&);

    // Load Program…: the file dialog, then `open`.
    void choose();
    // A program file the session opened: the flow of its kind (or of the
    // container's program chosen), one at a time; one that comes meanwhile
    // is not opened (an app log line).
    void opened(const QString& name, const QByteArray& bytes, const QString& kind);

private:
    // `file`: the program of a container already chosen (from 1); none:
    // asked when it holds several.
    void loadBasic(const QString& name, const QByteArray& bytes, std::optional<int> file = std::nullopt);
    void loadCode(const QString& name, const QByteArray& bytes, std::optional<int> file = std::nullopt);
    std::optional<sessions::Value::Object> programArgs(const QString& name, const QByteArray& bytes, const QString& title,
                                                       std::optional<int> file);
    // The program of a container that holds several (from 1), asked;
    // 0 when there is nothing to choose, none when the user cancels.
    std::optional<int> pickProgram(const QString& title, const QString& name, const opening::ProgramKindReply* kind);
    void showCodeLoaded(const opening::CodeLoadedReply& loaded);

    Shell& shell_;
    bool flow_ = false;   // an opened file's flow runs
};

} // namespace calcu::qt6
