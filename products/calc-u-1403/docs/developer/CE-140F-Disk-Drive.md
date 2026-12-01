# CE-140F disk drive — what the user sees, what is fixed, what is free, how it is built

The Calc-U-1403 disk drive: a peripheral on the 11-pin port that the PC-1403's own ROM drives as a CE-140F pocket
disk drive. It is not a model of the real drive's mechanics or firmware. It answers the CE-140F **protocol**, so the
PC-1403 ROM runs unchanged, and keeps the files on a folder of the computer (the host drive, §6) or on the Sharp
pocket floppy (the CE-140F, §7).

Sources: the protocol and the BASIC side are ROM-verified in PC-1403-Ref `Shared/11-Pin-Port.md` (§ Protocol 3 and §
CE-140F frames) and `PC-140x/PC-140x-BASIC.md`; the hardware in `Shared/Peripherals.md`; the user view in the CE-140F
operation manual (`_text/CE-140F-OPERATION-MANUAL-EN-DE-FR`, pages cited as "manual p.N"). Open points are in
PC-1403-Ref `Open-Questions.md` (§ CE-140F select code 45, § CE-140F parameter 01 …). This page repeats only what the
design needs.

## 1. What the user sees

The PC-1403 has the disk commands in its ROM (bank 0A); the drive adds no keywords. Every command takes a **file
descriptor** `"X:NAME.EXT"`.

| Command | Syntax | What it does |
|---|---|---|
| `SAVE` | `SAVE "X:name"[,A]`, `SAVE M` | program to disk: binary (tokenized, closes all files) or with `,A` as ASCII text; `SAVE M` writes a memory block |
| `LOAD` | `LOAD "X:name"[,R]`, `LOAD M` | program from disk (binary or ASCII; ASCII is tokenized by the PC); `,R` runs it. Direct command only |
| `MERGE` | `MERGE "X:name"` | appends a program to the one in memory |
| `CHAIN` | `CHAIN "X:name"[,line or "label"]` | loads and runs from a program |
| `OPEN` | `OPEN "X:name" FOR INPUT\|OUTPUT\|APPEND AS #n` | opens a data file, n = 2–7 (six files at once; #1 is the serial port) |
| `CLOSE` | `CLOSE [#n[,#n…]]` | closes files; `END`, `NEW`, `RUN`, a binary `SAVE`/`LOAD`/`MERGE` and auto power off close all |
| `PRINT#` | `PRINT #n, item[,;]…`, `PRINT #n, A(*)` | writes text: `;` packs, `,` pads to 20-byte fields, no separator ends with CR LF |
| `INPUT#` | `INPUT #n, var[,var…]`, `INPUT #n, A(*)` | reads items; delimiters comma, CR LF, and for numbers also space; quotes protect commas |
| `EOF(n)` / `LOF n` / `LOC n` | functions | end of file reached; size in bytes; records (256 bytes) read or written |
| `DSKF(1)` | function | free bytes on the disk |
| `FILES` / `LFILES` | `FILES ["X:pattern"]` | lists names with attributes, one at a time (↓/ENTER next, ↑ back); `LFILES` prints them |
| `KILL` | `KILL "X:name"` | deletes one file (no wildcards) |
| `NAME` | `NAME "X:old" AS "X:new"` | renames |
| `SET` | `SET "X:pattern","P"` or `," "` | sets or clears the protection attribute P |
| `COPY` | `COPY "X:a" TO "[X:\|Y:]b"` | copies a file; X: to Y: asks for a disk swap ("INSERT DISK INTO Y:") |
| `INIT` | `INIT "X:"` | formats the disk side |

**Names** (ROM, FNAME_PARSE 7EE8): drive `X:` or `Y:` (lower case accepted and upper-cased), up to 8 name characters,
optionally `.` and up to 3 extension characters; longer parts are cut, not refused. Name characters are 20 (space),
23–2A, 2D, 30–39, 3F–5A, 5E–7B, 7D and the katakana A1–DF; **lower case is kept** (FNAME_CHAR 7F79). `*` and `?` pass
the ROM's check; the drive decides where they mean wildcards. `LOAD`/`SAVE` add `.BAS` when no extension is given.
The drive always receives 14 bytes `X:NNNNNNNN.EEE`, space-padded.

**Errors**: the PC-1403 maps every drive status to three outcomes only: 00 OK, 01–0F handed to the caller (EOF), FF
ERROR 1, everything else ERROR 8. ERROR 8 also means "no drive". So the user sees ERROR 8 for "file not found", "disk
full", "protected" alike.

## 2. What is fixed, what is given by the drive, what is free

### 2.1 Fixed by the PC-1403 ROM (cannot change without changing the ROM)

| Item | Value | Consequence for us |
|---|---|---|
| Device select | code 41 + command frame, code 45 alone (cold start, MEM_PACK_OFF, power-off) | we must answer both; 45 waits for the ACK fall **without limit**, so a half-implemented drive hangs the cold start |
| Wire protocol | select phase bit-serial, then bytes as two nibbles on IO1/IO2/DOUT/DIN with BUSY/ACK handshake | emulated at signal level, see §4 |
| Frames | command, parameters, 8-bit sum; no length field; status reply, data + sum | the drive must know every command's parameter count (Ref § CE-140F frames) |
| Drives | letters X and Y only | at most two "drives" |
| Names | 8.3, the character set above, 14 bytes on the wire | no long names, no paths, no subfolders from BASIC (no `CDIR`) |
| Open files | #2–#7 | six at once |
| Sizes on the wire | file size 3 bytes (LOF, 0E, 11), DSKF 3 bytes, LOC 2 bytes of 256-byte records, FILES count 1 byte | file ≤ 16 777 215 bytes, DSKF shows ≤ 16 777 215, at most **255** names per FILES listing |
| Binary file layout | 16-byte header FF 20 00 00 type(21 SAVE / 10 SAVE M) len(3) start(2) 00 entry(2) 00 00 0F, then the data | this is what a binary file *is*; stored as is |
| Text layout | ASCII program: lines with CR LF, last frame 1A; data: as PRINT# formats it | stored as is |
| Errors shown | ERROR 1 / ERROR 8 only | finer errors only in our logs |
| Disk swap in COPY | status FF → "INSERT DISK INTO d:", ENTER, single byte FF | only used if we choose a one-drive model |

### 2.2 Given by the CE-140F hardware (ours to keep or drop)

| Item | Real CE-140F | Manual / Ref |
|---|---|---|
| Medium | 2.5" disk, two sides, one side in use; flip the disk for the other | manual p.24, Peripherals.md |
| Capacity | 64 KB per side, 62 464 bytes user area (122 × 512) | manual p.37 |
| Allocation | 512-byte units (a 200-byte file takes 512) | manual p.19, p.29 |
| Files | 48 per side, programs and data together | manual p.33, p.35 |
| Drives | one physical drive; `Y:` is the same drive with another disk (COPY swaps) | manual p.18 |
| Write protection | a tab per side | manual p.9 |
| Speed | ≈1700 bit/s to the PC-1403 | SM-CE140F p.2 |
| Case of names | unknown whether the drive folds case | — |
| On-disk format | GCR, 16 tracks × 8 sectors × 512 bytes; directory and FAT layout unknown | Ref: "not covered" |
| Error statuses | which codes 10–FE it sends: unknown (the ROM doesn't care) | — |
| Item parsing | the drive splits INPUT# items (commands 13/14/1F/20 return one item each) | Ref § frames |
| Power order | PC on first, then the drive, insert the disk last | manual p.7 |

### 2.3 Free: proposed choices

| Question | Proposal | Why |
|---|---|---|
| Capacity | DSKF reports the real free space of the backing store, capped at FFFFFF; an **authentic** option limits a disk to 62 464 bytes / 48 files with 512-byte rounding | 64 KB is a nuisance on a host; the option keeps old programs that probe DSKF honest |
| Number of files | no limit on the store; FILES shows the first 255 matches, sorted | the ROM's count is one byte |
| File size | up to 16 MB − 1 (wire limit); programs are bounded by the PC's RAM anyway | — |
| Sides | not modelled on a host folder; a disk file has sides A and B and a "Flip disk" action | flipping is a media action, not a BASIC one |
| X: and Y: | two independent places, `floppy` (X:) and `floppy-y` (Y:); COPY between them answers 00 at once, no swap prompt. With Y: empty, Y: means X: | the swap dance exists only because there was one drive |
| Write protection | per place (the medium's switch, `MediumInfo::writeProtected`); P attribute = host owner-write bit, as on the PC-1600 host drive | same rules as Calc-U-1600 |
| Case | match case-insensitively; show and create upper case; keep the host spelling when overwriting | same as the PC-1600 host drive; lower-case names typed on the PC still find the file |
| Katakana / odd characters | names with A1–DF or a space inside are stored with those bytes mapped to a reversible escape (`%A3`), otherwise left out | host file systems choke on raw bytes ≥ 80 |
| Text files from the host | when the drive reads text (ASCII LOAD 12, INPUT# 13/14/1F/20) a bare LF counts as CR LF, a missing 1A is supplied at the end; nothing is converted on write | lets a plain `.BAS` or `.TXT` written on a Mac load directly; files the PC wrote stay byte for byte |
| Speed | instant drive (it answers each handshake at once); the remaining time is the ROM's own select delays (≈ 120 ms per frame: 9 + 21 TEST 02 ticks of set-up, 8 bits of 6 ms, the answer). An optional turbo runs the machine unpaced while a disk frame is in flight | 1700 bit/s is authentic but pointless; turbo is the same pacing tool as for the cassette |
| Error detail | statuses 10–1F with a meaning each (not found, exists, protected, disk full, write-protected, no disk, not open, bad name), shown in the RUN LOG and the app log | the PC shows ERROR 8; the log tells the user why |
| `INIT` | on a disk file: empties the side; on a host folder: **refused** (status → ERROR 8) | a format must never wipe a host folder (PC-1600 rule) |

**Can a folder on the computer be a floppy?** Yes. The ROM never sees sectors; it asks for files by name. Anything that
can list, read, write, rename and delete files can back the drive. The limits that remain are the ROM's: 8.3 names, no
subfolders reachable from BASIC, six open files, 255 names per listing, 16 MB per file. The Web frontend has no folder
access by default; there the disk file is the backing store (a Chromium-only File System Access backend is possible
later).

## 3. Files on the backing store

Every file is stored byte for byte as the PC-1403 sends it:

| Written by | Content on the host |
|---|---|
| `SAVE "X:P"` | 16-byte header (type 21) + tokenized program; `P.BAS` |
| `SAVE M` | 16-byte header (type 10, start, entry) + memory |
| `SAVE "X:P",A` | text lines with CR LF, ending with 1A |
| `PRINT#` | text items as the PC formats them, CR LF line ends; no 1A |

`LOAD` decides by the first byte: FF = binary, anything else ASCII. So any text file on the host is loadable as a
program, and a binary `.BAS` can be read by Sharp-Data-Exchange (header + tokens of the PC-1403).

## 4. Implementation in Calc-U-1403

### 4.1 Signal level, not a ROM trap

The drive is emulated at the 11-pin port's lines, and the PC-1403 ROM's own bank-0A code does the rest. A trap on
FDD_SENDBYTE/FDD_RECVBYTE would be smaller, but it would bypass the select phase, the time-outs, BRK during transfers
and the printer sharing the same lines, and it would not exist for a different ROM version or a program that talks to
the drive itself. The signal-level drive also gives the trace and debugger real port activity, and the same wire
layer serves the CE-126P printer too (CE-126P-Printer.md), later the cassette remote.

### 4.2 Layers

```
SC61860 ports ─▶ Board1403 11-pin port ─▶ Port11 bus ─┬─▶ Ce140fWire ─▶ Ce140fFrames ─▶ Ce140fDrive ─▶ Ce140fVolume
 (3A00 b0–b3, IB b4–b7,     (lines, wired-OR ACK)      └─▶ Ce126p (printer)                             ├ HostFolderVolume
  control port XOUT, BUSY, 3C00 b7 ACK)                                                                  └ DiskFileVolume
```

1. **Board1403 / Port11** (product `core/Board1403/`). The board takes the port's devices (a drive and the printer) as one
   11-pin bus: the computer's outputs (XOUT, BUSY, DOUT, IO1, IO2, DIN when driven) and the inputs as the
   wired-OR of all attached devices (ACK; the data lines when the computer reads). Every device sees every line change
   with its cycle time. Pin assignment: Ref `Shared/11-Pin-Port.md` and `PC-140x-Machine-Overview.md`.
2. **Ce140fWire**: a state machine on line changes and **machine time** (Board1403's 256 000 cycles/s), never host time.
   - select phase: XOUT and DOUT high ≥ 40 ms → raise ACK; per bit ACK high, take DOUT on BUSY high, ACK low, wait for
     BUSY low; after XOUT drops answer only codes 41 and 45: ACK high after ≥ 2 ms and ≤ 5 ms, low again within 20 ms;
   - byte phase: receive nibbles (low first) on BUSY edges; send nibbles: put the nibble, ACK high, wait for BUSY high,
     ACK low, wait for BUSY low;
   - scheduled answers use a small event queue keyed by cycle count, so the drive is deterministic and replays exactly.
   It yields bytes up and takes bytes down; it knows nothing of commands.
3. **Ce140fFrames**: the command table (parameter count per command, Ref § CE-140F frames), the checksums, the status
   reply, and the follow-on frames without a new select (SAVE data blocks of 256, `SAVE ,A` lines, PRINT# data, the
   INPUT# `A(*)` FF/00 continuation byte, the COPY FF byte). A wrong sum is answered with a status ≥ 10. Select 45:
   close all files, nothing else (until Open-Questions § select code 45 says more).
4. **Ce140fDrive**: the drive's logic: the open-file table (#2–#7, mode, position), the directory cursor of 05/06/07,
   INPUT# item splitting (the rules of manual p.22), the LOAD/SAVE header handling, DSKF/LOF/LOC, the capacity mode,
   the status codes of §2.3. Pure logic, testable with byte frames only.
5. **Ce140fVolume** (interface): `list(pattern)`, `read(name)`, `write(name, bytes)`, `append`, `remove`, `rename`,
   `attributes`/`setAttributes`, `freeBytes`, `writeProtected`. Files are read whole on open and written on close
   (programs are ≤ 32 KB, data files small), so a crash never leaves a host file half written; a write goes to a
   temporary file and is renamed into place.
   - **HostFolderVolume**: the visible-name rule, case folding and attribute mapping of the PC-1600 host drive
     (`products/calc-u-1600/core/Connector/HostDirectoryDrive.hpp`). That rule is not PC-1600 specific: move it into the
     library (`library/files`) and put both products on it, in one branch, per "the products must not drift apart".
   - **DiskFileVolume**: a Calc-U medium `<name>.disk140.yaml` (new kind, spec in `docs/formats/media.md`): disk name,
     write-protect switch, sides A and B, each a list of files (name, attribute, bytes as `addressed-hex` or base64).
     File level, not sector level: the real on-disk format is unknown, and a file list is what users want to diff and
     share. Works in every frontend, on the shelf and in presets.

The wire, frames and drive layers are SC61860-family specific (the CE-140F also served the PC-1360/1425/1460) and stay
in the product until a second product needs them. The media kind, the place, the host-folder name rules and the pacing
hooks are library parts.

### 4.3 Places, GUI, presets

- Offered on the PC-1403 and PC-1403H only (the PC-1401/1402/1421 have no IO1/IO2 lines); not shown on the others, per
  the no-jumping-controls rule.
- Media places `floppy` (X:) and `floppy-y` (Y:), holding; each takes a disk file or a host folder. Desktop: File ▸
  Disk X: / Disk Y: ▸ (Insert…, Host Folder…, Flip, Eject, Name & Save…); Web: disk files only.
- Preset section `disk: { x: <file or folder>, y: … }`; the drive's on/off as a peripheral like the printer.
- No disk inserted: commands answer the "no disk" status (ERROR 8), the drive is still present (cold start passes).

### 4.4 Tests

- `Ce140fDrive` frame tests: byte frames in, byte frames out, for every command row of the Ref table, on a temporary
  host folder and on a disk file.
- Wire tests: a scripted computer side driving the lines with the ROM's timings, including BRK in mid-byte and the
  time-outs.
- End to end with the real ROM, BASIC typed at the prompt (as `pc1600_host_drive_tests.cpp`): SAVE/LOAD binary and
  ASCII, OPEN/PRINT#/INPUT#/EOF, FILES with more than 255 files, COPY X: → Y:, KILL of a protected file, a cold start
  with and without the drive.
- Against hardware (if a CE-140F is at hand): logic-analyser captures of the same scenarios settle the open questions
  and become reference runs.

## 5. Decisions

| Question | The host drive | The CE-140F |
|---|---|---|
| X: and Y: | one drive: Y: is the same drive; `COPY` from X: to Y: asks for the other disk (status FF, "INSERT DISK INTO Y:"), Host Drive… swaps the folder, ENTER (the raw FF) writes the copy into the folder in then | two drives, `floppy` (X:) and `floppy-y` (Y:) |
| Capacity | unlimited: DSKF is the folder's free space, capped at FFFFFF; no file limit (FILES shows the first 255) | authentic: 62 464 bytes, 48 files, 512-byte units |
| Name in the GUI | File ▸ Host Drive… / Unmount (the library's host drive, as on Calc-U-1600) | CE-140F |
| Katakana and other bytes ≥ 80, a space inside a name | such host files are not shown; a name with them is refused (status 17) | — |
| Disk file | — | the Sharp pocket floppy of Calc-U-1600's CE-1600F (`sharp-floppy`, version 3, docs/formats/media.md §2): two 64 KB sides with the PC-1600's F2H FAT layout, files through libsharpdx; one file per disk, interchangeable between the products |
| `INIT` | refused (status 1A, ERROR 8), the folder never touched | formats the side in the drive (`sde_disk_format`) |
| Plugging | without a power cycle, as the manual's order (PC on, then the drive) allows: the pin-out's after-change is nothing | the same; the port takes one of the two (both answer select 41): two pin-outs of the 11-pin connector, each `Takes::Chain` (the printer has a third), one drive at a time the machine's rule (`Pc1403Machine::productRefusal`) |

## 6. The host drive as built

- `core/Ce140f/`: `Ce140fWire` (§4.2 layer 2), `Ce140fDrive` (layers 3 and 4: the frames and the drive's logic in one),
  `Ce140fVolume` with `HostFolderVolume` on the library's `files/HostFolder` (the 8.3 visible-name, case and P rules
  that Calc-U-1600's host drive uses too). The board's 11-pin port: `core/Board1403/Port11.hpp`; the device runs on
  the board's clock. Place `host-drive` on the connector `11-pin` of both models; the capabilities
  `host-drive-folder` (the library's) and `c1403.drive-log` (the lines `app/DriveLog1403` puts into the RUN LOG, a
  failure of the computer's files also into the app log).
- The library's `media/HostDrive` gives File ▸ Host Drive… and Unmount (Qt; the Web hands over no folder), the
  command `mount-host-drive`, the preset key `host-drive: { folder: … }` and the harness's `host-drive`.
- Timing: the drive answers each handshake at once; the select answer is ACK high from XOUT's fall for 8 ms (the ROM
  looks after 2 ms, within 5 ms, and for the fall within 20 ms); the first byte the drive sends after the computer's
  own waits 1 ms, so the computer sees ACK low first.
- Statuses: 00; 01 only for `EOF(n)` at the end; FF only for the disk change; 10–1E errors with a meaning each
  (`Ce140fDrive::Status`). On an error status the ROM stops, so nothing follows it. INPUT# past the last item is
  status 1E (ERROR 8): a status 01–0F there would make the ROM wait for an item.
- What the ROM needs that the Ref's table leaves open (from the bank 0A code, PC-1403-ROM-Dev's listing): 0F sends
  the rest in blocks of 256 counted from the start of its reply (file offset 16), the first block's sum from the
  status on, the later ones from 0, then a closing status; 12 sends a line up to its CR and no LF after it in the same
  reply (the ROM reads the sum right after CR), the end of the file as 1A; 13/14 and 1F/20 send the item, 00, the
  sum and a closing status, and the drive splits the items (manual p.22); PRINT#'s data frame ends at its 00,
  `SAVE ,A`'s at LF or the lone 1A of the last frame.
- Select 45 (cold start, MEM_PACK_OFF, power-off) closes every open file: a file open for OUTPUT is written then.
- Tests: `tests/ce140f_wire_tests.cpp`, `ce140f_frame_tests.cpp`, `ce140f_rom_tests.cpp` (the real ROM, BASIC typed
  at the prompt), `docs/test-groups.md`.

## 7. The CE-140F as built

- **The disk.** The CE-140F's published figures (62 464 bytes in 122 units of 512, 48 files per side, two sides of
  16 × 8 × 512, the disk turned by hand) are exactly the PC-1600's 64 KB floppy row (media ID F2H: two FAT copies,
  48 directory entries, data from sector 6, MAXCLS 7B; PC-1600-Ref `Storage/PC-1600-Filesystem.md` §5). The drive
  keeps its files in that layout, on the Sharp pocket floppy of the library (`media/Floppy`), so a disk goes between
  Calc-U-1403 and Calc-U-1600. That the real CE-140F writes this layout is an inference: a dump of a real CE-140F disk
  would settle it (PC-1403-Ref, open question).
- **The drives.** Peripheral `CE-140F` at the place `disk-drive`; its media places `floppy` (X:) and `floppy-y` (Y:),
  each a library `DiskPlace` over `core/Ce140f/FloppyDrive`; the drive's volumes `FloppySideVolume` (libsharpdx's
  `sde_disk_*` on the side in, no time stamp: the drive has no clock). Y: with no disk is X:'s disk (the swap prompt
  of the host drive); with two disks `COPY` copies at once. A side without the FAT answers status 1F ("not
  formatted", ERROR 8); 48 files or a full side status 13. A disk going out or in first gets the drive's open files
  (`DiskPlace::Drive::beforeChange`).
- **The lamp.** The drive counts each frame it works on a disk (`Ce140fDrive::uses`, the place's
  `MediaPlace::activity`); the library's `media-activity` lists the place while the count moved since the last flush,
  and the GUIs keep the lamp lit a moment longer (`shell::LampHold`, 250 ms of wall time); the drive answers at once.
- **GUI.** The place `disk-drive` on the bar (a button: one peripheral fits) and in Machine ▸ Peripherals ▸; plugged
  in, the shell's disk control for X: and Y: (`mediaPlaceLabels`), on a phone too (`mobileBarMedia`). Presets:
  `disk-drive: CE-140F`, `- floppy: { name: Formatted }` (X:), `- floppy: { name: Formatted, place: floppy-y }` (Y:).
- Tests: `tests/ce140f_frame_tests.cpp` (the disk rows), `ce140f_rom_tests.cpp` (the real ROM), the Qt window's
  `ce140f_on_the_bar`, the Web's `the CE-140F and its disks`.
