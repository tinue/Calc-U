#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Ce140f/Ce140fVolume.hpp"
#include "Ce140f/Ce140fWire.hpp"

// The CE-140F as the PC-1403 ROM drives it (bank 0A; PC-1403-Ref
// Shared/11-Pin-Port.md, CE-140F frames): the frames after select 41, the
// six open files #2-#7, the directory listing of FILES, LOAD and SAVE as the
// ROM sends them, kept byte for byte on a volume. It is not a model of the
// drive's own mechanics or disk format.
//
// One drive: X: and Y: are the same drive, a COPY from one letter to the
// other asks for the other disk (status FF, the PC's "INSERT DISK INTO d:")
// and writes the copy into whatever volume is in when the PC sends FF.
// Statuses: 00 done; 01 end of file for EOF(n); FF only for the disk change;
// 10-1F an error, each with its meaning (Status), which the PC shows as
// ERROR 8 and the drive's log line names. On an error the ROM stops at the
// status, so nothing follows it.
// Text the computer wrote stays byte for byte; a text file from the
// computer's side loads with a bare LF as a line end and without the final
// 1A. INPUT# items are split here (CE-140F manual p.22): the ROM takes
// each item whole.

namespace c1403 {

class Ce140fDrive final : public Ce140fWire::Link {
public:
    // The drive's errors (the ROM maps all of them to ERROR 8).
    enum Status : std::uint8_t {
        kOk = 0x00,
        kEndOfFile = 0x01,
        kChangeDisk = 0xFF,
        kNotFound = 0x10,
        kExists = 0x11,
        kProtected = 0x12,
        kDiskFull = 0x13,
        kWriteProtected = 0x14,
        kNoDisk = 0x15,
        kNotOpen = 0x16,
        kBadName = 0x17,
        kBadSum = 0x18,
        kUnknownCommand = 0x19,
        kRefused = 0x1A,     // INIT on a host folder
        kAlreadyOpen = 0x1B,
        kWrongMode = 0x1C,   // e.g. PRINT# to a file open for INPUT
        kIoError = 0x1D,
        kPastEnd = 0x1E,     // INPUT# after the last item
    };

    // `log`: one line per thing worth telling (an error, a refused INIT).
    explicit Ce140fDrive(std::function<void(const std::string&)> log = {});

    Ce140fWire& wire() { return wire_; }
    // The medium; null: no disk (every command answers kNoDisk). Open files
    // stay with the volume they were opened on: a swap writes them out first.
    void insert(std::unique_ptr<Ce140fVolume> v);
    Ce140fVolume* volume() { return volume_.get(); }

    // Ce140fWire::Link.
    void selected(std::uint8_t code) override;
    void received(std::uint8_t byte) override;

    // The meaning of a status, for the log ("file not found").
    static const char* meaning(std::uint8_t status);

private:
    struct OpenFile {
        enum class Mode { Input, Output, Append } mode = Mode::Input;
        std::string name;                 // 11 characters
        std::vector<std::uint8_t> bytes;  // read whole at OPEN, written whole at CLOSE
        std::size_t position = 0;
        bool dirty = false;
    };

    // What the bytes from the computer are now.
    enum class Expect {
        Command,     // a frame: its command byte
        Parameters,  // the command's parameters and the sum
        SaveData,    // a block of SAVE / SAVE M data and its sum
        TextData,    // a data frame of PRINT# or SAVE ,A: text up to its end, then the sum
        DiskChange,  // COPY: the raw FF after the PC's prompt
        Continue,    // INPUT# A(*): the raw FF (another element) or 00 (stop)
        Nothing,     // a frame that wants nothing more
    };

    void frame(std::uint8_t command, const std::vector<std::uint8_t>& params);
    void textEnded();
    // The status alone, or with data and their sum (the sum from the status on).
    void answer(std::uint8_t status);
    void answer(std::uint8_t status, const std::vector<std::uint8_t>& data);
    void fail(std::uint8_t status, const std::string& what);
    // The next INPUT# item of file n, or none at its end.
    std::optional<std::vector<std::uint8_t>> nextItem(OpenFile& f, bool number);
    static bool atEnd(const OpenFile& f);
    OpenFile* openFile(std::uint8_t n);
    void closeAll();
    std::uint8_t closeFile(int n);
    std::uint8_t volumeStatus(VolumeError e) const;

    Ce140fWire wire_;
    std::function<void(const std::string&)> log_;
    std::unique_ptr<Ce140fVolume> volume_;
    std::array<std::optional<OpenFile>, 8> files_;   // #2-#7 used

    Expect expect_ = Expect::Nothing;
    std::uint8_t command_ = 0;
    std::vector<std::uint8_t> params_;
    std::size_t paramCount_ = 0;
    std::uint8_t sum_ = 0;
    std::uint8_t status_ = 0;     // the last status: a data frame's sum starts with it
    bool sumNext_ = false;        // a text frame ended: its sum comes next
    char letter_ = 'X';           // of the last FILES

    // FILES: the listing of 05 and the entry shown (06 next, 07 back).
    std::vector<VolumeEntry> listing_;
    int listed_ = -1;
    // LOAD (0E, 17, 0F, 12): the file being read and how far.
    std::vector<std::uint8_t> loading_;
    std::size_t loadPos_ = 0;
    // SAVE (10, 11, 16, data frames): the file being written.
    std::string saveName_;
    std::vector<std::uint8_t> saving_;
    std::size_t saveSize_ = 0;      // binary: header + data, from 11
    std::vector<std::uint8_t> block_;
    // PRINT# (15 + data frame): the file it goes to.
    int printTo_ = 0;
    // COPY between letters: the source while the PC asks for the other disk.
    std::string copyTo_;
    std::vector<std::uint8_t> copyBytes_;
    // INPUT# A(*): the file read from.
    int inputFrom_ = 0;
    std::uint8_t inputCommand_ = 0;
};

} // namespace c1403
