# CE-140F disk drive — what the user sees, what is fixed, what is free, how it is built

The Calc-U-1403 disk drive: a peripheral on the 11-pin port that the PC-1403's own ROM drives as a CE-140F pocket
disk drive. It is not a model of the real drive's mechanics or firmware. It answers the CE-140F **protocol**, so the
PC-1403 ROM runs unchanged, and keeps the files on a folder of the computer (the host drive, §6) or on the Sharp
pocket floppy (the CE-140F, §7).

Sources: the protocol and the BASIC side are ROM-verified in PC-1403-Ref `Shared/11-Pin-Port.md` (§ Protocol 3 and §
CE-140F frames) and `PC-140x/PC-140x-BASIC.md`; the hardware in `Shared/Peripherals.md`; the user view in the CE-140F
operation manual (`_text/CE-140F-OPERATION-MANUAL-EN-DE-FR`, pages cited as "manual p.N"). Open points are in
PC-1403-Ref `Open-Questions.md` (§ CE-140F select code 45, § CE-140F parameter 01 …). The
disk format (§8) is the CE-1600F's, from PC-1600-Ref `Storage/PC-1600-Filesystem.md` §5 and
`Storage/PC-1600-Floppy-CE-1600F.md` §2. This page repeats only what the design needs.

§1–§4 are the design as written before the build; §5–§8 are what was built. Where they differ, §5–§8 win.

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
| Disk swap in COPY | status FF → "INSERT DISK INTO d:", ENTER, single byte FF | used by the host drive, and by the CE-140F while Y: is empty (§5) |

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
| On-disk format | GCR, 16 tracks × 8 sectors × 512 bytes; the CE-1600F's layout (§8): disks go from a CE-1600F to a CE-140F and back | Ref § Protocol 3 |
| Error statuses | which codes 10–FE it sends: unknown (the ROM doesn't care) | — |
| Item parsing | the drive splits INPUT# items (commands 13/14/1F/20 return one item each) | Ref § frames |
| Power order | PC on first, then the drive, insert the disk last | manual p.7 |

### 2.3 Free: proposed choices

The proposals from before the build. §5 holds the decisions: the X:/Y:, capacity and INIT rows were built as proposed
here, write protection and the disk file were not.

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
SC61860 ports ─▶ Board1403 11-pin port ─▶ Port11 bus ─┬─▶ Ce140fWire ─▶ Ce140fDrive ─▶ Ce140fVolume
 (3A00 b0–b3, IB b4–b7,     (lines, wired-OR ACK)      └─▶ Ce126p (printer)            ├ HostFolderVolume
  control port XOUT, BUSY, 3C00 b7 ACK)                                                 └ FloppySideVolume
```

As built, the planned `Ce140fFrames` layer is part of `Ce140fDrive` (items 3 and 4 are one class), and the planned
`DiskFileVolume` is `FloppySideVolume` on the Sharp pocket floppy (§7, §8).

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
5. **Ce140fVolume** (interface, as built): `present`, `formatted`, `list(pattern)`, `find(name)`, `read(name)`,
   `write(name, bytes)`, `remove`, `rename`, `setProtected`, `freeBytes`, `format`, `where`; names in the
   11-character form `NAMEXXXXEXT`. There is no `append` (APPEND reads the file whole at OPEN) and no
   `writeProtected`. Files are read whole on open and written on close (programs are ≤ 32 KB, data files small), so a
   crash never leaves a host file half written; on a host folder a write goes to a temporary file and is renamed into
   place (`settings::writeFileAtomically`).
   - **HostFolderVolume**: the visible-name rule, case folding and attribute mapping of the PC-1600 host drive, now
     in the library (`library/files/HostFolder`) with both products on it.
   - **FloppySideVolume**: the side of a Sharp pocket floppy that faces up in a drive (`FloppyDrive`, in
     `FloppySideVolume.hpp`), through libsharpdx's `sde_disk_*`. The disk format is in §8. This replaces the planned
     `DiskFileVolume` (a file-level `<name>.disk140.yaml`). That plan rested on the format being unknown. Using the
     CE-1600F's format instead means one disk file works in both products.

The wire, frames and drive layers are SC61860-family specific (the CE-140F also served the PC-1360/1425/1460) and stay
in the product until a second product needs them. The media kind, the place, the host-folder name rules and the pacing
hooks are library parts.

### 4.3 Places, GUI, presets

As built (§6, §7). This replaces the plan for one drive whose places took either a disk file or a host folder.

- Offered on the PC-1403 and PC-1403H only (the PC-1401/1402/1421 have no IO1/IO2 lines).
- Two drive peripherals for the 11-pin port, each on its own or both: the **host drive** (place `host-drive`, a folder, File ▸
  Host Drive… / Unmount; preset `host-drive: { folder: … }`) and the **CE-140F** (place `disk-drive`, with the media
  places `floppy` (X:) and `floppy-y` (Y:), each holding a disk file of kind `floppy-disk`, sides 0 and 1; preset
  `disk-drive: CE-140F` and `- floppy: { …, place: floppy-y }`). A host folder is not a medium of the floppy places.
  Both in: X: is the CE-140F's `floppy`, Y: the folder (§5).
- No disk inserted: commands answer the "no disk" status 15 (ERROR 8), the drive is still present (cold start
  passes).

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
| X: and Y: | alone, one drive: X: is the folder, Y: the same drive; `COPY` from X: to Y: asks for the other disk (status FF, "INSERT DISK INTO Y:"), Host Drive… swaps the folder, ENTER (the raw FF) writes the copy into the folder in then. Beside the CE-140F: Y: | two drives, `floppy` (X:) and `floppy-y` (Y:). With the host drive in too, Y: is the folder: `floppy-y` takes no disk ("Y: is the host drive.", the control state's reason and the insert's refusal), the disk in it stays and is Y: again when the host drive goes; `COPY` between X: and Y: runs at once |
| Capacity | unlimited: DSKF is the folder's free space, capped at FFFFFF; no file limit (FILES shows the first 255) | authentic: 62 464 bytes, 48 files, 512-byte units |
| Name in the GUI | File ▸ Host Drive… / Unmount (the library's host drive, as on Calc-U-1600) | CE-140F |
| Katakana and other bytes ≥ 80, a space inside a name | such host files are not shown; a name with them is refused (status 17) | — |
| Disk file | — | the Sharp pocket floppy of Calc-U-1600's CE-1600F (`sharp-floppy`, version 3, docs/formats/media.md §2): two 64 KB sides with the PC-1600's F2H FAT layout, files through libsharpdx; one file per disk, interchangeable between the products |
| `INIT` | refused (status 1A, ERROR 8), the folder never touched | formats the side in the drive (`sde_disk_format`) |
| Write protection | the file's P by the library's host-folder rule | the file's P is attribute bit 0 in its directory entry (§8); the disk's write-protect tab is not modelled (status 14 unused) |
| Plugging | without a power cycle, as the manual's order (PC on, then the drive) allows: the pin-out's after-change is nothing | the same; the port takes both: two pin-outs of the 11-pin connector, each `Takes::Chain` (the printer has a third); one `Ce140fDrive` answers select 41 while either is in, and what is in decides the volume behind each letter (`Pc140xMachine::assignVolumes`); the log lines name the drive of the volume ("CE-140F", "Host drive") |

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
- Statuses: 00; 01 only for `EOF(n)` at the end; FF only for the disk change; 10–1F errors with a meaning each
  (`Ce140fDrive::Status`; 14 "write-protected" is defined but nothing sends it yet, 1F "not formatted" comes only
  from a floppy side, §7). On an error status the ROM stops, so nothing follows it. INPUT# past the last item is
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

- **The disk.** The CE-1600F's format (§8), on the library's Sharp pocket floppy (`media/Floppy`), so a disk goes
  between Calc-U-1403 and Calc-U-1600.
- **The drives.** Peripheral `CE-140F` at the place `disk-drive`; its media places `floppy` (X:) and `floppy-y` (Y:),
  each a library `DiskPlace` over a `FloppyDrive` (`core/Ce140f/FloppySideVolume.hpp`); the drive's volumes
  `FloppySideVolume` (libsharpdx's `sde_disk_*` on the side up, no time stamp: the drive has no clock). Y: with no disk is X:'s disk (the swap prompt
  of the host drive); with two disks `COPY` copies at once. A side without the FAT answers status 1F ("not
  formatted", ERROR 8); 48 files or a full side status 13. A disk going out or in first gets the drive's open files
  (`DiskPlace::Drive::beforeChange`).
- **The lamp.** The drive counts each frame it works on a disk (`Ce140fDrive::uses`, the place's
  `MediaPlace::activity`); the library's `media-activity` lists the place while the count moved since the last flush,
  and the GUIs keep the lamp lit a moment longer (`shell::LampHold`, 250 ms of wall time); the drive answers at once.
  The count is the letter's, whatever volume it holds: while the host drive's folder is Y:, the Y: control is
  disabled but its lamp lights for the folder.
- **GUI.** The place `disk-drive` on the bar (a button: one peripheral fits) and in Machine ▸ Peripherals ▸; plugged
  in, the shell's disk control for X: and Y: (`mediaPlaceLabels`), on a phone too (`mobileBarMedia`). Presets:
  `disk-drive: CE-140F`, `- floppy: { name: Formatted }` (X:), `- floppy: { name: Formatted, place: floppy-y }` (Y:).
- Tests: `tests/ce140f_frame_tests.cpp` (the disk rows), `ce140f_rom_tests.cpp` (the real ROM), the Qt window's
  `ce140f_on_the_bar`, the Web's `the CE-140F and its disks`.

## 8. The diskette format

The CE-140F's disk uses the **CE-1600F's format**: the PC-1600's 64 KB floppy layout, media ID F2H. That format is
confirmed. It comes from the PC-1600 ROM's geometry table and the Technical Reference Manual, and it was checked on
disks the CE-1600P ROM wrote in Calc-U-1600 (PC-1600-Ref `Storage/PC-1600-Filesystem.md` §5,
`Storage/PC-1600-Floppy-CE-1600F.md` §2). We use it for the CE-140F too because the two drives' specifications match
in every published figure:

| | CE-140F (manual) | CE-1600F, row F2H |
|---|---|---|
| Medium | 2.5" disk, two sides, one in use, turned by hand (p.24) | the same (FDU-250, one-sided drive) |
| Geometry per side | 16 tracks × 8 sectors × 512 bytes, 64 KB | 16 × 8 × 512, 64 KB |
| User area | 62 464 bytes (p.37) | `DSKF` = (MAXCLS 7B − 1) × 512 = 62 464 |
| Allocation unit | 512 bytes (p.19, p.29) | one sector per cluster |
| Files per side | 48 (p.33, p.35) | 48 directory entries |

No CE-140F document gives its sector layout, but the format is the same on real hardware: a user reported that disks go
both ways, from a CE-1600F to a CE-140F and back, so the CE-140F writes this layout itself (PC-1403-Ref `Shared/11-Pin-Port.md`, the end of § Protocol 3).

### 8.1 A side

Each side is its own volume of 128 logical sectors of 512 bytes (logical sector = track × 8 + sector, from 0; byte
offset = sector × 512). Sector IDs, gaps and the GCR encoding are not stored.

| Sector | Offset | Content |
|---|---|---|
| 0 | `$0000` | boot sector: all zero after `INIT` on an emulated disk, never read |
| 1 | `$0200` | FAT: byte 0 = media ID `F2`, bytes 1–122 = clusters 1–122 |
| 2 | `$0400` | FAT copy, kept identical to sector 1 |
| 3–5 | `$0600`–`$0BFF` | directory, 48 entries of 32 bytes |
| 6–127 | `$0C00`–`$FFFF` | data: cluster *c* is sector *c* + 5 |

**FAT entries**: `00` free, `01`–`7A` the next cluster of the file, **`F0` the last cluster**. A RAM disk uses `FF`
for the last cluster, the floppy uses `F0`. Only bytes 0–122 are written; the rest of the FAT sectors is left as it
is. A side whose FAT byte 0 is not `F2` is not formatted: the drive answers status 1F (ERROR 8) until `INIT`.

### 8.2 Directory entry

| Offset | Bytes | Field |
|---|---|---|
| `00`–`07` | 8 | name, space-padded; `E5` in byte 0 = deleted, `00` = end of the directory |
| `08`–`0A` | 3 | extension, space-padded |
| `0B` | 1 | attribute: b0 P (protected, `SET`), b1 I (meaning unknown), b2 hidden, b5 always set; a new file gets `20` |
| `0C`–`15` | 10 | reserved, `00` |
| `16`–`17` | 2 | time, MS-DOS packing |
| `18`–`19` | 2 | date, MS-DOS packing |
| `1A` | 1 | first cluster (`1B` is `00`) |
| `1C`–`1F` | 4 | file size in bytes, low byte first |

A new file takes the first free directory slot (one freed by `KILL` is reused) and the lowest free clusters.

### 8.3 What the CE-140F writes there

- **The file bytes** as the PC-1403 sends them (§3): a binary file with its own 16-byte header
  (`FF 20 00 00 21 …`), text with CR LF and 1A. libsharpdx stores and returns them untouched (`SDE_DISK_PUT_MODE_RAW`,
  `SDE_DISK_GET_MODE_RAW`). The PC-1403's header is not the PC-1600's (`FF 10 00 00 …`, 3-byte addresses), so a
  PC-1403 binary on a disk is a file the PC-1600 can list and copy but not load as a program. ASCII files read on
  both machines.
- **No time stamp.** The CE-140F has no clock, so the time and date words are `0000` (`SDE_DISK_NO_TIME`). Emulator
  runs therefore repeat byte for byte. A file the CE-1600F wrote has the PC-1600's clock time and year field 6.
- **Names**: the PC-1403's 8.3 set in upper case (§1). `FILES` shows them sorted by name.
- **`INIT`** (`sde_disk_format`): the FAT and its copy with `F2`, an empty directory, everything else zero. This is
  what a CE-1600P `INIT` leaves, and what the bundled "Formatted" disk holds.

### 8.4 The disk file

Both sides together are one file of kind `floppy-disk`: `<name>.floppy.yaml`, format `sharp-floppy` version 3
(version 2, `ce1600f-floppy` of Calc-U-1600 0.9, is still read). It holds `sides.0` and `sides.1`, each exactly
`0x10000` bytes in `addressed-hex` (Calc-U `docs/formats/media.md` §2). The file knows nothing about files. The
same file goes into Calc-U-1600's CE-1600F and into Calc-U-1403's CE-140F.
