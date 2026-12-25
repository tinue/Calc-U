# CE-140F disk drive: specification for an emulator

This is what a program or device must do so that a Sharp pocket computer takes it for a CE-140F, the pocket disk drive
on the 11-pin port. It is written for a person or an agent who implements one, and it needs no other document.

Calc-U-1600 implements it in software (Annex C). [SharpManager](https://github.com/codaris/SharpManager) does it with
an Arduino and a PC. Annex B is a checklist for an implementation that already exists.

**Must** marks what the computer's ROM or a real drive was seen to require. Where the behaviour of a real drive is not
known, the text says so and gives a choice that works. Each rule rests on one of these:

| Mark | Meaning |
|---|---|
| [ROM] | read in the PC-1403's ROM (bank 0A), which is the computer's side of the protocol |
| [HW] | seen on a real CE-140F (§7) |
| [Trace] | recorded while the real PC-1403H ROM ran against Calc-U-1600's drive. The computer's bytes are therefore Sharp's, the drive's bytes are ours |
| [SM], [OM] | Sharp's CE-140F service manual, operation manual |
| [Choice] | unknown on the real drive; what Calc-U-1600 does |

All byte values are hexadecimal. The low byte of a number comes first. "Computer" is the pocket computer, "drive" the
emulator, "host" the machine the emulator keeps its files on.

## 1. Who does what

The computer never sees sectors. It asks for files by name, so a folder on the host can be the disk.

| The computer's ROM | The drive |
|---|---|
| parses the BASIC commands and the file names | finds, creates, deletes, renames, copies and protects files |
| formats what `PRINT#` writes: sign, spaces, 20-character fields, CR LF | stores those bytes unchanged, and **adds 1A when the file is closed** (§5.2) |
| asks for "the next string" or "the next number" | **splits the file into items** (§5.3) and knows when the end is reached |
| builds and checks the 16-byte header of binary files | stores it unchanged |
| turns a status into ERROR 1 or ERROR 8 | gives the status |

The two rules in bold are the ones implementations get wrong. They are not visible in the computer's ROM.

### 1.1 Computers

The drive needs a computer with the lines IO1 and IO2: PC-1360, PC-1403, PC-1403H, PC-1425, PC-1460 [OM p.5]. The
other models do not have them for a drive (`drives` in `core/Machine/Models1403.cpp`). This specification was checked with the ROMs of the PC-1403H and the
PC-1360.

### 1.2 BASIC commands

| Command | Commands sent (§4.3) | What the user expects |
|---|---|---|
| `SAVE "X:P"`, `SAVE M` | 10, 11, data | a binary file; an existing file is replaced, a protected one is an error |
| `SAVE "X:P",A` | 10, then 16 and data per line | a text file ending in 1A |
| `LOAD`, `MERGE`, `CHAIN`, `LOAD M` | 0E, 17, then 0F (binary) or 12 (text) | the first byte FF means binary, anything else text |
| `OPEN … FOR INPUT\|OUTPUT\|APPEND AS #n` | 03 | n is 2 to 7: six files at once. #1 is the serial port and never reaches the drive |
| `CLOSE`, `RUN`, `END` | 04 | one file or all |
| `PRINT #n` | 15 and data | |
| `INPUT #n` | 13, 14; for `A(*)` 1F, 20 | |
| `EOF(n)`, `LOF n`, `LOC n`, `DSKF 1` | 1A, 1B, 1C, 1D | |
| `FILES`, `LFILES` | 05, 06, 07 | names one at a time, ↓ or ENTER next, ↑ back |
| `KILL`, `NAME`, `SET`, `COPY`, `INIT` | 0A, 0B, 0C, 0D, 08 and 09 | |

## 2. Limits that come from the protocol

| Item | Limit |
|---|---|
| Drive letters | X and Y. The real CE-140F is one drive; Y: is the same drive with another disk in it [OM p.18] |
| Names | 14 bytes `X:NNNNNNNN.EEE`, name and extension space-padded; no folders, no long names |
| Name characters | 20 (space), 23–2A, 2D, 30–39, 3F–5A, 5E–7B, 7D, A1–DF (katakana); lower case arrives as typed [ROM] |
| File size | 3 bytes: 16 777 215 |
| `DSKF` | 3 bytes. A real disk side has 62 464 bytes in 122 units of 512 [OM p.37] |
| `FILES` | the count is one byte: 255 names |
| Files on a real disk side | 48 [OM p.33] |

## 3. The wire

### 3.1 Lines

Pin 1 is at the top with the computer seen from its left side, display up.

| Pin | Line | Driven by | Use here |
|---|---|---|---|
| 2 | GND | — | the **positive** rail (Sharp's naming) |
| 3 | VGG | — | the negative rail, 0 V for external logic |
| 4 | BUSY | computer | strobe |
| 5 | DOUT | both | select bits; nibble bit 2 |
| 7 | XOUT | computer | high during a device select; also the tape and buzzer output |
| 8 | DIN | both | nibble bit 3 |
| 9 | ACK | drive | handshake; wired-OR of all devices on the port |
| 10 | IO2 | both | nibble bit 1 |
| 11 | IO1 | both | nibble bit 0 |

High is the level near pin 2. The real drive pulls XOUT and BUSY down to its ground with 220 kΩ and drives its outputs
high through diodes [SM p.3, p.5]. The drive **must** let go of IO1, IO2, DOUT and DIN whenever it is not sending,
because the computer drives the same lines.

### 3.2 Device select

Every command frame starts with a select: the code goes bit by bit, least significant bit first, over DOUT.

| Step | Computer [ROM] | Drive |
|---|---|---|
| 1 | all lines low for 16–18 ms | ACK low |
| 2 | XOUT **and** DOUT high for 40–42 ms | raise ACK. XOUT alone is a tone or a tape, not a select for this drive |
| 3 | looks for ACK high for about 30–36 ms; without it there is no device | |
| 4 | per bit: puts it on DOUT, waits 6 ms, waits for ACK high, raises BUSY | at BUSY high take DOUT, then ACK low |
| 5 | waits for ACK low, drops BUSY about 27 µs later | at BUSY low raise ACK for the next bit; **after the eighth bit leave it low** |
| 6 | DOUT low, checks that DIN is low, then drops XOUT | drive nothing |
| 7 | 2.0 ms after XOUT fell: ACK must be high within about 5 ms, then low again within about 20 ms | for codes 41 and 45: ACK high from the fall of XOUT, for 8 ms |

- **41**: a command frame follows.
- **45**: nothing follows. The computer sends it at the end of a cold start and when it powers off. It waits for the
  fall of ACK **without a time limit**, so a drive that leaves ACK high hangs the computer. What a real drive does
  with 45 is not known. Write and close all open files [Choice]: it is the last chance before the power goes.
- **Other codes** belong to other devices (0F and 20 printer, 10 and 00 cassette remote): take the bits, answer
  nothing. A device that is also the printer answers those by the printer's own rules.
- **A rise of XOUT always starts a new select.** Whatever was under way is dropped: the user may press BRK at any
  time.

### 3.3 Bytes

A byte is two nibbles, the low one first, on DIN (bit 3), DOUT (2), IO2 (1), IO1 (0), with XOUT low.

**Computer to drive** [ROM]

| Step | Computer | Drive |
|---|---|---|
| 1 | low nibble on the lines; **ACK must already be low**, else ERROR 8 at once | |
| 2 | BUSY high | take the nibble, ACK high (time limit 9.7–10.2 s) |
| 3 | BUSY low, high nibble on the lines | ACK low (2.6–3.1 s) |
| 4 | BUSY high | take the nibble, ACK high (2.6–3.1 s) |
| 5 | BUSY low, lines released | ACK low (no limit, only BRK ends the wait) |

**Drive to computer** [ROM]

| Step | Drive | Computer |
|---|---|---|
| 1 | low nibble on the lines, then ACK high | waits up to 9.7–10.2 s for the first nibble, 2.0–2.6 s for the second |
| 2 | | reads, BUSY high |
| 3 | ACK low | BUSY low |
| 4 | high nibble on the lines, then ACK high | reads, BUSY high |
| 5 | ACK low; after BUSY low release the lines | BUSY low |

Before the first byte of an answer keep ACK low long enough for the computer to see it: 1 ms works in Calc-U-1600. The
service manual draws more than 10 ms, which the ROM does not check [SM p.4].

### 3.4 Time

- The computer waits about 10 s for a status. All of the host's file work has to fit in there.
- A frame has no length field and no end mark. **Know each command's length** (§4.3) and act on the last byte. Ending
  a frame after a pause also works, but every frame then costs that pause. In the traces the computer's bytes followed
  each other within 6 ms, and a data frame started within 5 ms of the status before it [Trace].
- If a wait in the drive times out, it **must** drop ACK, release the four data lines and wait for a select.

## 4. Frames

### 4.1 Form

```
select 41
computer:  command  parameters…  sum
drive:     status
           status  data…  sum             (commands that return data)
```

- The computer's sum is the 8-bit sum of the command and its parameters. Check it and answer an error status when it
  is wrong.
- The drive's sum is the 8-bit sum of the status and the data. The computer checks it: a wrong one is ERROR 8.
- **A status with no data has no sum.** It is one byte.
- **After an error status send nothing.** The computer stops reading there. A further byte waits for a BUSY that does
  not come, and collides with the next select.
- Some commands are followed by more bytes from the computer **without a new select**: §4.4.

### 4.2 Status

| Status | The computer's reaction [ROM] | Use it for |
|---|---|---|
| 00 | goes on | done |
| 01–0F | handed to the caller; only `EOF` expects it | 01: `EOF(n)` is true |
| 10–FE | ERROR 8 | **every error** |
| FF | ERROR 1. For `COPY`: "INSERT DISK INTO d:" | only the disk change of `COPY` |

ERROR 8 is also what the user sees with no drive at all. Which codes a real drive sends from 10 to FE is not known,
and the computer does not distinguish them. Calc-U-1600 uses these, and writes their meaning to its log [Choice]:

| | | | |
|---|---|---|---|
| 10 file not found | 11 the file exists | 12 the file is protected | 13 disk full |
| 14 disk write-protected | 15 no disk | 16 file not open | 17 unusable name |
| 18 wrong sum | 19 unknown command | 1A refused | 1B file number already open |
| 1C open in the other direction | 1D host file error | 1E read past the end | 1F disk not formatted |
| 20 the file is open | | | |

### 4.3 Commands

*Name* is the 14 bytes of §2. "Bytes" counts the parameters without command and sum. The answer is what follows a
status 00.

| Cmd | Use | Parameters | Bytes | Answer |
|---|---|---|---|---|
| 03 | `OPEN` | name, mode (01 INPUT, 02 OUTPUT, 03 APPEND), file 02–07 | 16 | — |
| 04 | `CLOSE` | file, or FF for all | 1 | — |
| 05 | `FILES`: start | name with wildcards | 14 | count, sum |
| 06 | next entry | — | 0 | entry (15 bytes), sum |
| 07 | previous entry | — | 0 | entry (15 bytes), sum |
| 08 | `INIT` | drive: 01 X, 02 Y | 1 | — |
| 09 | `INIT`, second frame | — | 0 | — |
| 0A | `KILL` | name | 14 | — |
| 0B | `NAME` | old name, new name | 28 | — |
| 0C | `SET` | name with wildcards, then 00 01 (set P) or FF FE (clear P) | 16 | — |
| 0D | `COPY` | source, destination (wildcards possible) | 28 | — ; or status FF, §4.4 |
| 0E | open a program or memory file | name | 14 | type, size (3), sum |
| 0F | the rest of a binary file | 00 or 01 | 1 | blocks, §4.4 |
| 10 | create for `SAVE` | name, 20 | 15 | — |
| 11 | size for a binary `SAVE` | 00 (`SAVE`) or 01 (`SAVE M`), size (3) | 4 | — ; data follows, §4.4 |
| 12 | one line of a text program | 01 | 1 | text to CR or 1A, sum, status |
| 13 / 14 | `INPUT#`: a string / a number | file | 1 | item, 00, sum, status |
| 15 | `PRINT#` | file | 1 | — ; data follows, §4.4 |
| 16 | one line of `SAVE ,A` | 01 | 1 | — ; data follows, §4.4 |
| 17 | one byte of the file opened by 0E | 01 | 1 | byte, sum |
| 1A | `EOF` | file | 1 | status only: 00 false, 01 true |
| 1B | `LOF` | file | 1 | size (3), sum |
| 1C | `LOC` | file | 1 | records of 256 bytes (2), sum |
| 1D | `DSKF` | drive: 01 X, 02 Y | 1 | free bytes (3), sum |
| 1F / 20 | `INPUT# A(*)`: strings / numbers | file | 1 | as 13 / 14, then §4.4 |

Commands 12, 13, 14, 1F and 20 **close with a second status** (00) after the sum.

The rules per command:

- **03 OPEN.** INPUT: the file must exist. OUTPUT: creates it, replacing an existing one. APPEND: writes behind the
  existing text, in place of its 1A (§5.2); the file must exist [OM p.32]. A protected file is an error for OUTPUT and
  APPEND, a number already in use too [OM p.32].
- **04 CLOSE.** Closing a file that is not open is no error [Choice]. The computer sends `04 FF` at `RUN` without
  having opened anything, and that must succeed [Trace].
- **05–07 FILES.** 05 takes the matching files in a fixed order and puts a cursor **before the first**. 06 moves the
  cursor one on and returns that entry, 07 moves it one back and returns that entry: 06, 06, 07 gives entries 1, 2, 1.
  A `FILES` without a name arrives as `X:*       .*  ` [Trace]. An entry is `X:NNNNNNNN.EEE` and an attribute: bit 0
  is P (protected), bit 1 makes the computer show "I" (meaning unknown).
- **08, 09 INIT.** 09 comes only after 08 was answered 00. For a host folder refuse 08 with an error [Choice]; the
  user would lose a whole folder.
- **0A KILL**, **0B NAME.** No wildcards. A protected file is an error. `NAME` onto an existing file is an error [OM
  p.25, p.31].
- **0C SET.** The P of every matching file. No match is an error.
- **0A, 0B, 0C on an open file** are errors [OM p.31, p.36]; for `NAME` the new name counts too. The computer does not
  check this, it sends the frame [Trace].
- **0D COPY.** Replaces an existing destination. `COPY "X:*.*" TO "Y:*.*"` copies all files [OM p.18]; the computer
  sends the wildcards as they are [Trace]. A wildcard in the destination stands for the source's characters at that
  place.
- **0E.** Type is 20, or 21 for a protected file [Choice]. The size is the whole file. For a text file the size is not
  critical.
- **17.** The computer reads the first byte this way, and for a binary file the other 15 of the header. 12 and 0F go
  on from there.
- **1C LOC.** The operation manual says: 256-byte records read or written since `OPEN` [OM p.28]. Measured on a real
  CE-140F with a PC-1403H (2026-12-20): a file being written gives its size / 256, rounded down; a file being read gives
  the position / 256, rounded down, plus 1, so 1 right after `OPEN` [HW].

### 4.4 Commands with more than one exchange

**Binary SAVE (11).** Size is the length of the file, header included. After the status the computer sends the file in
blocks of 256 bytes, the last one shorter. Each block is followed by its sum, and the drive answers each with one
status. The sum starts from the status sent before it, which is 00. The file is complete when **size** bytes have
come.

**Text SAVE (16).** For each line: frame 16, status, then the line with CR LF and a sum, status. The last line is the
single byte 1A, and it belongs to the file.

**PRINT# (15).** Frame 15, status, then the data, a 00 and a sum, status. The 00 ends the data and is not stored. One
`PRINT#` is **several such exchanges**: one for each item and one for the line end (`0D 0A 00`). An array `A(*)` is a
single exchange with CR LF after each element.

**Binary LOAD (0F).** One answer: status, then the rest of the file in blocks of 256 bytes **counted from here**, not
from the start of the file, each with its sum, then a closing status. The sum of the first block includes the opening
status, the others start at 0.

**INPUT# A(\*) (1F, 20).** The first element is answered as 13 or 14. Then the computer sends one bare byte, with no
select and no sum: FF asks for another element, 00 ends it. After FF the drive sends item, 00, sum, status. There is
**no** status in front, and the sum starts at 0. After 00 it sends nothing.

**COPY from X: to Y: with one disk (0D).** The drive reads the source and answers FF. The computer shows "INSERT DISK
INTO Y:". After ENTER it sends the bare byte FF. The drive writes the copy to the disk that is in now and answers 00,
or FF to ask again. A drive with both disks at hand copies at once and answers 00.

### 4.5 Transcripts

Recorded from the PC-1403H's ROM [Trace]. `>` is the computer, `<` the drive. Every `>` line with a command starts
with select 41; the lines marked `>>` come without one.

```
OPEN "X:T1.DAT" FOR OUTPUT AS #2
> 03 58 3A 54 31 20 20 20 20 20 20 2E 44 41 54 02 02 E5
< 00

PRINT #2,"AB"                                  two exchanges
> 15 02 17
< 00
>> 41 42 00 83
< 00
> 15 02 17
< 00
>> 0D 0A 00 17
< 00

PRINT #2,A(*)                                  A(0)=0, A(1)=1
> 15 02 17
< 00
>> 20 30 2E 20 0D 0A 20 31 2E 20 0D 0A 00 6B
< 00

CLOSE #2
> 04 02 06
< 00

INPUT #2,A$                                    file: AB CR LF …
> 13 02 15
< 00 41 42 00 83 00

INPUT #2,B(*)                                  file: " 0. " CR LF " 1. " CR LF
> 20 02 22
< 00 30 2E 00 5E 00
>> FF
< 31 2E 00 5F 00
>> 00

EOF(2) at the end
> 1A 02 1C
< 01

LOF 2                                          54 bytes
> 1B 02 1D
< 00 36 00 00 36

SAVE "X:T1"                                    231 bytes
> 10 58 3A 54 31 20 20 20 20 20 20 2E 42 41 53 20 0B
< 00
> 11 00 E7 00 00 F8
< 00
>> (231 bytes, FF 20 00 00 21 …) 75
< 00

LOAD "X:T1"
> 0E 58 3A 54 31 20 20 20 20 20 20 2E 42 41 53 E9
< 00 20 E7 00 00 07
> 17 01 18                                     16 times: the header
< 00 FF FF
> 0F 00 0F
< 00 (215 bytes) 26 00

SAVE "X:T2",A                                  line 90 and the end
> 16 01 17
< 00
>> 39 30 20 43 4C 4F 53 45 0D 0A 16
< 00
> 16 01 17
< 00
>> 1A 1A
< 00

LOAD "X:T2"                                    the same two lines
> 12 01 13
< 00 39 30 20 43 4C 4F 53 45 0D 0C 00
> 12 01 13
< 00 1A 1A 00

FILES                                          two files, the first is L.BAS
> 05 58 3A 2A 20 20 20 20 20 20 20 2E 2A 20 20 39
< 00 02 02
> 06 06
< 00 58 3A 4C 20 20 20 20 20 20 20 2E 42 41 53 00 C2

SET "X:T3.BAS","P"  and then  SET "X:T3.BAS"," "
> 0C 58 3A 54 33 20 20 20 20 20 20 2E 42 41 53 00 01 EA
< 00
> 0C 58 3A 54 33 20 20 20 20 20 20 2E 42 41 53 FF FE E6
< 00

COPY "X:*.*" TO "Y:*.*"                        the computer's frame
> 0D 58 3A 2A 20 20 20 20 20 20 20 2E 2A 20 20 59 3A 2A 20 20 20 20 20 20 20 2E 2A 20 20 76
```

## 5. What the files contain

Store what the computer sends byte for byte. Then a file made here works on a real disk and the other way round.

### 5.1 Programs and memory

A binary file is a 16-byte header and the data [ROM]:

| Offset | Bytes | Content |
|---|---|---|
| 0 | 1 | FF: binary |
| 1 | 1 | 20 on the PC-1403, 30 on the PC-1360; each loads only its own |
| 2 | 2 | 00 00 |
| 4 | 1 | 21 `SAVE`, 10 `SAVE M` |
| 5 | 3 | length of the data |
| 8 | 2 | start address |
| 10 | 1 | 00 |
| 11 | 2 | entry address |
| 13 | 3 | 00 00 0F |

`SAVE` leaves offsets 5 to 14 at 00, so **the length is only in command 11**.

A text program has CR LF after each line and 1A at its end. On `LOAD`, command 12 answers a line up to and including
CR and **leaves the LF out**: the computer takes the byte after CR for the sum. At the 1A, or at the end of a file
without one, the answer is the single character 1A. An LF without a CR before it is sent like any other character. The
computer drops it [ROM], so a text whose line ends are bare LFs does not load: convert it before it goes on the disk.

### 5.2 Data files end with 1A

**The drive adds one 1A when it closes a file opened for OUTPUT or APPEND.** The computer never sends it [HW] [ROM].

| Written by | Bytes in the file [HW] |
|---|---|
| `OPEN … FOR OUTPUT`, `CLOSE` | `1A` |
| `PRINT #2,"AB"` | `41 42 0D 0A 1A` |
| then, `FOR APPEND`, `PRINT #2,"CD"` | `41 42 0D 0A 43 44 0D 0A 1A` |
| `PRINT #2,A(*)`, values 0, 1, 2 | `20 30 2E 20 0D 0A 20 31 2E 20 0D 0A 20 32 2E 20 0D 0A 1A` |

- APPEND writes in place of the old 1A, so a file has exactly one.
- An empty file is the 1A alone.
- `LOF` counts the 1A: 1 for an empty file [HW].
- When reading, the 1A is the end. It is never part of an item. Treat the end of a file without 1A the same way.
- Every way of closing adds it: `CLOSE #n`, `CLOSE` of all, select 45, the disk taken out.

Numbers arrive formatted by the computer: sign or space, digits, and a **space behind them**. `PRINT #2,1` is `20 31
2E 20`, then CR LF. With `,` behind it an item is padded to 20 characters, with `;` it is not.

### 5.3 INPUT#: splitting the text into items

The computer asks for one string (13, 1F) or one number (14, 20) and takes the answer whole. The drive decides where
an item ends. These rules reproduce what a real CE-140F did with ten test files (§7.2):

1. Spaces in front of an item are skipped.
2. A **string** ends at a comma or a line end. Spaces at its end are **kept**.
3. A **number** ends at a comma, a line end or a space.
4. A line end is CR LF, a lone CR or a lone LF.
5. The spaces after a number, **together with** the comma or line end behind them, are one delimiter. If other text
   follows the spaces, it is the next item.
6. A string that starts with `"` runs to the next `"`, commas included; the quotes are not part of it. Spaces and one
   delimiter after the closing quote are skipped. Other text there is the next item: `"IJ"KL` is `IJ` and `KL`.
7. A `"` further inside a string is an ordinary character.
8. Two delimiters in a row give an empty item.
9. An item has at most 80 characters. The rest is the next item.
10. After the delimiter of an item the drive looks at the next character. If that is the 1A or the end, `EOF(n)` is
    true from now on.
11. Directly after `OPEN`, `EOF(n)` is false, even for an empty file. `INPUT#` then gives one empty item, and `EOF(n)`
    is true.
12. `INPUT#` when `EOF(n)` is true is an error: a status from 10 up (Calc-U-1600: 1E). A status 01–0F makes the
    computer wait for an item.

The operation manual (p.22) says that text after a `"` inside a string is ignored. The real drive does not do that.

As code; `None` means rule 12:

```python
class OpenFile:
    def __init__(self, data):
        self.data, self.pos, self.ended = data, 0, False

    def next_char(self):
        if self.pos >= len(self.data) or self.data[self.pos] == 0x1A:
            self.ended = True                      # EOF(n)
            return None
        c = self.data[self.pos]
        self.pos += 1
        if c == 0x0D and self.data[self.pos:self.pos + 1] == b"\n":
            self.pos += 1                          # CR LF counts as one CR
        return c

    def next_non_blank(self):
        c = self.next_char()
        while c == 0x20:
            c = self.next_char()
        return c

    def next_item(self, number):
        if self.ended:
            return None
        item = bytearray()
        c = self.next_non_blank()
        quoted = not number and c == 0x22
        if quoted:
            c = self.next_char()
        line_or_comma = (0x2C, 0x0D, 0x0A)
        while c is not None:
            if quoted:
                ends = c == 0x22
            else:
                ends = c in line_or_comma or (number and c == 0x20)
            if not ends:
                item.append(c)
                if len(item) == 80:
                    return bytes(item)
                c = self.next_char()
            elif quoted or c == 0x20:              # closing quote, or a space after a number
                quoted = False
                c = self.next_non_blank()
                if c is not None and c not in line_or_comma:
                    self.pos -= 1                  # the first character of the next item
                    return bytes(item)
            else:                                  # comma or line end
                at = self.pos
                self.next_char()                   # look ahead: sets ended
                self.pos = at
                return bytes(item)
        return bytes(item)
```

## 6. Files on the host

- **Names.** Remove the padding to get the host name: `T1      .DAT` is `T1.DAT`, an extension of spaces is none.
  Compare without regard to case. Create new files in upper case, and keep the spelling of a file that exists
  [Choice]. Refuse names the host cannot hold with an error.
- **Wildcards.** `?` is any character, `*` fills the rest of its field. They arrive in 05, 0C and 0D.
- **Listing.** Show only files whose names fit 8.3, sorted, at most 255. A shortened long name could not be opened.
- **Replacing.** Start from an empty file. Writing over the old bytes leaves the tail of a longer old file.
- **Writing.** Write to a temporary file and rename it when complete, so that a BRK in the middle of a `SAVE` leaves
  the old file whole [Choice].
- **Protection.** The host's read-only attribute can be P.
- **Free space.** The real free space, at most FFFFFF, or 62 464 for an authentic disk.
- **Errors.** Every failure of the host's file system must become a status. With no answer the computer waits 10 s.
- **Content.** Never change what is stored: no line end conversion, no character set. Read and write bytes.

Annex A describes the real disk format, for an emulator that keeps disk images.

## 7. Hardware tests

The drive's firmware has never been read out, so these rules come from tests with a real PC-1403H and CE-140F.

### 7.1 Files written by the drive

Seven files were taken from a disk a CE-140F had written: five from a program that opened, printed, appended and
closed (§5.2 shows four of them), and two with `PRINT #2,A(*)` of six numbers. Each ended with exactly one 1A, and
each was one byte longer than what the computer had sent.

**Settled:** the drive adds the 1A at `CLOSE`, APPEND replaces it.

### 7.2 Files read by the drive (18 December 2026)

A program wrote ten files, one per case. A second program read them back on the real machine and showed, for every
file, the number of items and the length of the first three. The same was done on a PC-1600 with a CE-1600F, whose ROM
splits the items itself and can be read. Each computer read the files of both.

| File | Bytes (without the closing 1A) | Read as | Items of the real drive |
|---|---|---|---|
| A | `␠1.␠⏎-2.5␠␠3.␠⏎`, 17 spaces, `4.␠␠5.␠⏎` | strings | 3, lengths 3, 9, 7 |
| A | the same | numbers | 5, sum 10.5 |
| B | `AB␠␠⏎␠␠CD⏎` | strings | 2, lengths 4, 2 |
| C | `EF`, 18 spaces, `GH⏎` | strings | 1, length 22 |
| D | `"IJ"KL,MN⏎` | strings | 3, lengths 2, 2, 2 |
| E | `OP"QR,ST⏎` | strings | 2, lengths 5, 2 |
| F | `2*3⏎` | string; number | 1, length 3; the computer makes 2 of it |
| G | `UV,,WX⏎` | strings | 3, lengths 2, 0, 2 |
| H | `YZ`, LF, `AA`, CR, `BB⏎` | strings | 3, lengths 2, 2, 2 |
| I | nothing | strings | `LOF` 1; 1 item, length 0 |
| J | 100 digits, `⏎` | strings | 2, lengths 80, 20 |

(`⏎` is CR LF, `␠` a space.)

**Settled:** the rules of §5.3 give exactly these counts and lengths. Files written by the CE-140F and by the CE-1600F
read alike. The PC-1600 splits all files the same way, with one difference: for an empty file its `EOF` is true at
once.

**Not shown by the test:**

- The items' characters, only their number and lengths.
- A comma between quotes (the operation manual, p.22, has that rule), spaces behind a closing quote, and a line of
  exactly 80 characters.

For these, §5.3 follows the PC-1600's ROM, which gives the same counts and lengths for the ten files.

### 7.3 What this changed in Calc-U-1600

| Case | Wrong | Right |
|---|---|---|
| `CLOSE` of a written file | stored as the computer sent it | 1A added |
| Number, space, CR LF | the line end became an empty item: `A(*)` 0, 1, 2, 3 read back as 0, 0, 1, 0 | one delimiter |
| Spaces at the end of a string | removed | kept |
| `"IJ"KL,MN` | `IJ`, `MN` | `IJ`, `KL`, `MN` |
| `OP"QR,ST` | `OP`, `ST` | `OP"QR`, `ST` |
| 100 characters | 80, the rest lost | 80, then 20 |
| Empty file | `EOF` true after `OPEN` | false, one empty item, then true |

With these fixes the reading program shows the same lines in Calc-U-1600 as on the real PC-1403H.

## 8. Checking an implementation

**Without a computer:** the transcripts of §4.5 as byte strings, the file contents of §5.2, and the table of §7.2 for
the item reader. Add: a wrong sum, a file of 616 bytes through 0F (blocks of 256, 256 and 88), saving a shorter file
over a longer one, a missing file, and an unknown command.

**With a computer:** load and run these two programs on a PC-1403 or PC-1403H.

```basic
10 REM WRITE PROBES P3A..P3J
20 M$="3":Q$=CHR$(34)
30 DIM L$(0)*50,F$(0)*16
40 FOR I=1 TO 5:L$(0)=L$(0)+"0123456789":NEXT I
50 K=1:GOSUB 900:PRINT #2,1:PRINT #2,-2.5;3:PRINT #2,4,5:CLOSE #2
60 K=2:GOSUB 900:PRINT #2,"AB  ":PRINT #2,"  CD":CLOSE #2
70 K=3:GOSUB 900:PRINT #2,"EF","GH":CLOSE #2
80 K=4:GOSUB 900:PRINT #2,Q$+"IJ"+Q$+"KL,MN":CLOSE #2
90 K=5:GOSUB 900:PRINT #2,"OP"+Q$+"QR,ST":CLOSE #2
100 K=6:GOSUB 900:PRINT #2,"2*3":CLOSE #2
110 K=7:GOSUB 900:PRINT #2,"UV,,WX":CLOSE #2
120 K=8:GOSUB 900:PRINT #2,"YZ"+CHR$(10)+"AA"+CHR$(13)+"BB":CLOSE #2
130 K=9:GOSUB 900:CLOSE #2
140 K=10:GOSUB 900:PRINT #2,L$(0);L$(0):CLOSE #2
150 END
900 F$(0)="X:P"+M$+CHR$(64+K)+".DAT"
910 OPEN F$(0) FOR OUTPUT AS #2:RETURN
```

```basic
10 REM READ PROBES, SHOW THE CODE
30 DIM A$(0)*80,F$(0)*16,C$(0)*48,L(3):WAIT
40 C$(0)="33:"
50 FOR K=1 TO 10
60 F$(0)="X:P3"+CHR$(64+K)+".DAT"
70 OPEN F$(0) FOR INPUT AS #2
75 IF K<>9 THEN 80
76 V=LOF(2):GOSUB 800
80 N=0:L(1)=-1:L(2)=-1:L(3)=-1
90 IF EOF(2) THEN 120
100 INPUT #2,A$(0):N=N+1
105 IF N>3 THEN 90
110 L(N)=LEN(A$(0)):GOTO 90
120 CLOSE #2:V=N:GOSUB 800
125 FOR I=1 TO 3:V=L(I):GOSUB 800:NEXT I
130 IF K=1 THEN 300
140 IF K=6 THEN 400
150 NEXT K
160 FOR I=1 TO LEN(C$(0)) STEP 16
170 PRINT MID$(C$(0),I,16):NEXT I
180 END
300 OPEN F$(0) FOR INPUT AS #2:N=0:S=0
310 IF EOF(2) THEN 330
320 INPUT #2,X:N=N+1:S=S+X:GOTO 310
330 CLOSE #2:V=N:GOSUB 800:V=2*S:GOSUB 800:GOTO 150
400 OPEN F$(0) FOR INPUT AS #2:INPUT #2,X:CLOSE #2
410 V=X:GOSUB 800:GOTO 150
800 V=INT(V):IF V<0 THEN 840
810 IF V>35 THEN 850
820 IF V<10 THEN 860
830 C$(0)=C$(0)+CHR$(55+V):RETURN
840 C$(0)=C$(0)+"-":RETURN
850 C$(0)=C$(0)+"*":RETURN
860 C$(0)=C$(0)+CHR$(48+V):RETURN
```

A correct drive shows these three lines, ENTER after each. They are what the real PC-1403H showed:

```
33:33975L242-1M-
-3222252-13--232
023222110--2*K-
```

After `33:` there are four characters per file, A to J: the number of items and the lengths of the first three. 0–9,
then A = 10 and so on to Z = 35, `*` is more, `-` is none. Extra characters: after A the count of numbers and twice
their sum (`5L`), after F the value of `2*3` (`2`), before I its `LOF` (`1`).

Then by hand: `SAVE` and `LOAD` of a program over 256 bytes, binary and with `,A`; the same again after shortening it;
`FILES` with ↓ and ↑ over three files; `KILL`, `NAME`, `SET`; `INPUT #2,A(*)`; `LOAD` of a missing name followed **at
once** by a correct command; BRK during a `LOAD`, then a correct command; OFF and ON with a file open for OUTPUT.

## 9. Not known

| Question | Until then |
|---|---|
| What a real drive does at select 45 | close all files |
| Its error codes from 10 to FE | §4.2 |
| The meaning of the parameters 00 and 01 of 0F, 12, 16, 17 | ignore them |
| Type 20 or 21 in the answer to 0E; attribute bit 1 ("I") | 20, 21 for a protected file; 0 |
| A line of exactly 80 characters: whether its line end then gives an empty item | it does, by the code in §5.3 and by the PC-1600's ROM |
| Whether the drive itself folds the case of names | compare without case |
| How `COPY` with wildcards runs when the disks must be changed | read all files, ask once with FF, write all |
| `KILL` of an open file: the manual's sentence (p.25) is garbled | an error, as on the PC-1600 |
| `COPY` from or to a file that is open | Calc-U-1600 copies what is on the disk; the PC-1600 refuses an open source |

---

# Annex A. The disk format

Only for an emulator that keeps disk images. The CE-140F uses the format of the CE-1600F, the drive of the PC-1600:
both drives' published figures agree, and a user reported that disks go both ways between the two real drives.

A disk has two sides, one in use at a time; the user turns it over. Each side is a volume of its own: 16 tracks × 8
sectors × 512 bytes, 128 logical sectors (track × 8 + sector).

| Sector | Offset | Content |
|---|---|---|
| 0 | `$0000` | boot sector, not used |
| 1 | `$0200` | FAT: byte 0 is the media ID `F2`, bytes 1–122 are the clusters 1–122 |
| 2 | `$0400` | copy of the FAT |
| 3–5 | `$0600` | directory, 48 entries of 32 bytes |
| 6–127 | `$0C00` | data: cluster *c* is sector *c* + 5 |

**FAT entries:** `00` free, `01`–`7A` the next cluster, `F0` the last cluster. Only bytes 0–122 are written. A side
whose byte 0 is not `F2` is not formatted.

**Directory entry:**

| Offset | Bytes | Field |
|---|---|---|
| `00` | 8 | name, space-padded; first byte `E5` deleted, `00` end of the directory |
| `08` | 3 | extension, space-padded |
| `0B` | 1 | attribute: b0 P, b1 I (meaning unknown), b2 hidden, b5 always set; a new file has `20` |
| `0C` | 10 | `00` |
| `16` | 2 | time, MS-DOS packing |
| `18` | 2 | date, MS-DOS packing |
| `1A` | 1 | first cluster, then `00` |
| `1C` | 4 | size in bytes |

A new file takes the first free entry and the lowest free clusters. The CE-140F has no clock, so Calc-U-1600 leaves
time and date at 0. `INIT` writes both FATs with `F2` and clears the rest.

Data files and text programs written on one computer read on the other. A binary program does not load there: the
PC-1600's header differs (`FF 10 …`).

---

# Annex B. Checklist for an existing implementation

For [SharpManager](https://github.com/codaris/SharpManager) or any other drive that already works in part. Each line
is a mistake that is easy to make, because simple programs still run with it. Calc-U-1600 had made some of them itself
(§7.3).

**The link. Check this first: a fault here also spoils the command after it.**

- An error answer is one byte, from 10 to FE, not FF and not followed by a 00 (§4.1, §4.2).
- Every time-out drops ACK and releases the four data lines (§3.4).
- The answer to a select waits for the fall of XOUT (§3.2).
- Select 45 is answered, ACK falls again, and all open files are closed.
- A new select ends a transfer the user broke off with BRK; the next bytes are a command, not data.
- The sum of every frame and data block is checked.
- Every failure on the host, such as a missing file, gives a status.

**Data files**

- `CLOSE` adds the 1A, APPEND replaces it, and reading stops at it (§5.2).
- A number's trailing space and its CR LF are one delimiter. If they count as two, every other number reads as 0
  (§5.3, rule 5).
- Strings end at commas too, and the rules for quotes, lone CR or LF and 80 characters hold (§5.3).
- One `PRINT#` is several exchanges (§4.4). A store that keeps one record per exchange gets an empty record for each
  line end.
- The file name extension changes nothing: `.DAT` and `.BIN` are stored like any other file.
- `INPUT# A(*)` gives one element per request and takes the bare FF or 00 after each (§4.4).
- `EOF` is implemented: the usual reading loop depends on it. `INPUT#` past the end is an error.

**Programs**

- `SAVE` over an existing file starts empty, and is complete when the announced number of bytes has **come**, whatever
  size the old file had.
- `SAVE ,A` stores the final 1A, and `LOAD` stops at the first 1A.

**Directory**

- `FILES` uses the pattern. The cursor of 06 and 07 stands on the entry shown last (§4.3).
- Names that do not fit 8.3 are left out, and the count stays at 255 or less.
- `KILL`, `NAME`, `SET`, `COPY`, `LOF`, `LOC` are there. `INIT` is refused on a host folder.

**Done when** §8 passes: the byte tests as unit tests, which need no hardware, then the two programs and the list by
hand on a real computer.

Calc-U is under the GPL 3.0. A project under another licence implements from this text and does not copy Calc-U's
source.

---

# Annex C. The implementation in Calc-U-1600

For those who work on Calc-U. The hardware facts and their sources are in PC-1403-Ref `Shared/11-Pin-Port.md`
(protocol 3, CE-140F frames), the disk format in PC-1600-Ref `Storage/PC-1600-Filesystem.md` §5 and
`Storage/PC-1600-Floppy-CE-1600F.md` §2.

### C.1 Layers

The drive is emulated at the port's lines and the ROM does the rest. A trap in the ROM would be smaller, but would
bypass the select, the time-outs, BRK and the printer on the same lines.

```
SC61860 ports ─▶ board's 11-pin port ─▶ Port11 bus ─┬─▶ Ce140fWire ─▶ Ce140fDrive ─▶ Ce140fVolume
                                                     └─▶ Ce126p (printer)            ├ HostFolderVolume
                                                                                      └ FloppySideVolume
```

The parts in `port11/` are a library of their own, `calcu1403_port11`, on the standard library alone:
Sharp-Data-Exchange-Hardware builds the same files for a microcontroller. The others are in `core/`.

| Part | Task |
|---|---|
| `port11/Port11/Port11.hpp`, `Port11Select.hpp` | the bus: every device sees every line change with its cycle, ACK is the wired-OR; the select every device runs |
| `port11/Port11/Ce140fWire` | §3, on its host's clock (the board's: 256 000 cycles per second), never host time, so a run repeats exactly. It knows no command. It asks for the next part of a long answer when its queue is empty (`drained`), and says when a nibble is on the lines (`sending`) |
| `port11/Port11/Ce140fDrive` | §4 and §5: frames, open files, the listing, `nextItem`, the statuses |
| `port11/Port11/Ce140fVolume` | the store: list, read, write, remove, rename, protect, free space, format. Files are read (`VolumeReader`) and written (`VolumeWriter`) in pieces of at most 256 bytes; a new file is in place only after `commit` |
| `port11/Port11/WholeFileVolume` | the pieces for a volume that reads and writes a file whole, as the two below |
| `core/Ce140f/HostFolderVolume` | a folder, by the name, case and P rules of the library's `files/HostFolder`, written with `settings::writeFileAtomically` |
| `core/Ce140f/FloppySideVolume` | a side of a Sharp pocket floppy, through libsharpdx's `sde_disk_*`, without a time stamp |

### C.2 The two drives

They plug into the 11-pin port of the PC-1403H, PC-1403 and PC-1360, alone or both, without a power cycle. One
`Ce140fDrive` answers select 41 while either is in, and `Pc140xMachine::assignVolumes` puts the volume behind each
letter. `countDrives` tells it that there are two drives while Y: has a disk or folder of its own, else one.

| | Host drive | CE-140F |
|---|---|---|
| Place, preset | `host-drive`, `host-drive: { folder: … }` | `disk-drive: CE-140F`; media places `floppy` (X:) and `floppy-y` (Y:), `- floppy: { name: Formatted, place: floppy-y }` |
| Letters | alone: X:, and Y: is the same drive, so `COPY` to Y: asks for the other folder. Beside the CE-140F: Y: | X: and Y:, and `COPY` runs at once. An empty Y: is X:'s disk. With the host drive in, `floppy-y` takes no disk ("Y: is the host drive."); the disk in it is Y: again when the host drive goes |
| Capacity | the folder's free space, at most FFFFFF | 62 464 bytes, 48 files |
| `INIT` | refused, 1A | formats the side that is up |
| Names | files with a space inside, katakana or no 8.3 name are not shown; such a name is refused, 17 | the ROM's set |
| Disk file | — | `sharp-floppy` version 3 (`docs/formats/media.md` §2), the same file as for the CE-1600F |
| GUI | File ▸ Host Drive… and Unmount (the library's `media/HostDrive`; not on the Web) | the place on the bar and in Machine ▸ Peripherals, disk controls for X: and Y: |

- With no disk in, commands answer 15 and the drive is still present, so a cold start passes. An unformatted side is
  1F. The disk's write-protect tab is not modelled; 14 is never sent.
- A disk that goes out, or is turned, first gets the drive's open files (`mediumChanging`).
- The lamp: the drive counts its frames per letter (`uses`, `MediaPlace::activity`), and the GUIs keep it lit for 250
  ms (`shell::LampHold`). While the folder is Y:, the Y: control is disabled but its lamp lights.
- Errors are lines in the session's log (`c1403.drive-log`, `app/DriveLog1403`), failures of host files also in the
  app log.

### C.3 Tests

`tests/ce140f_wire_tests.cpp` (the lines, against a scripted computer with the ROM's timing),
`tests/ce140f_frame_tests.cpp` (bytes in, bytes out; `ce140f_frames_input_items` is the table of §7.2),
`tests/ce140f_rom_tests.cpp` (the real ROM, BASIC typed at the prompt; `ce140f_rom_close_ends_with_1a` is the table of
§5.2).
