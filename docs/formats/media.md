# Media and the constant memory file

A **medium** is a removable item that holds user data and can be named
and saved. Each kind of medium has a format of its own. The
battery-backed module, the fourth kind of medium, is a module definition
([modules.md §1](modules.md#1-module-definition)); the PC-1360's RAM card,
the fifth, has a format of its own (§5).

| Medium | Format | Place | Products |
|---|---|---|---|
| Magnetic card | §1, version 3 | the TI-59's card reader (pass-through) | [59: TI-59] |
| Floppy disk | §2, version 3 | the CE-1600F drive of the CE-1600P (holding); the CE-140F's drives X: and Y: | [1600: PC-1600], [1403: the models with a disk drive port (`diskDrive` in `products/calc-u-1600/models.json`)] |
| Cassette | §3, version 1 | the cassette recorder of a CE-150 or CE-1600P (holding); the CE-126P's | [1600], [1403] |
| RAM card | §5, version 1 | the module slots `slot-1` and `slot-2` of the PC-1360 and of the PC-1475 (also 64 KB), `slot-1` of the PC-1460 and of the PC-1350 and PC-1350J (8 and 16 KB) | [1403: PC-1360, PC-1475, PC-1460, PC-1350, PC-1350J] |

§4 specifies the TI-58C's constant memory file, which is not a medium.

Common rules: [README.md](README.md).

## Templates and instances

What happens to a medium's file is decided by the file, not by where it
is stored:

- **`template: true`:** a **template**. The product never writes the
  file. Every bundled medium is one; a user may make their own (a user
  template) by putting such a file into the save folder.
- **No `template` key (or `false`):** an **instance**, saved in place
  after each change (autosave).
- **Name & Save** gives a template a name and saves a copy as an
  instance, without the `template` key (a magnetic card: §1.3). A preset's `saveas:` can also
  save a copy as a template ([preset.md §5.2.1](preset.md#521-saveas)).
- **`insert-notice`** (every kind, optional): one line the user has to
  know before using the medium (a module that needs its own setup
  program). When the user puts a template that carries it into its place
  (a choice in the place's picker, Start new, an opened or dropped file;
  a module slot once the module is plugged), the product shows it as a
  notice. An instance shows nothing, though it keeps the line: Name &
  Save, autosave and a preset's `saveas:` keep it as they keep
  `description`. A preset or a startup preset that inserts a template
  shows nothing either.
- **`menu-sort`** (every kind, optional): a text that stands in for a
  template's name when its picker is sorted; the picker still shows the
  name. A picker lists the bundled templates, then the user's, then the
  instances, each group in alphabetical order without regard to case:
  a template by its `menu-sort`, one without it by its name, equal ones by
  name. A number is compared as text too (`100` comes before `20`), so
  numbers have the same count of digits. Only a product's bundled templates
  carry it, set by hand as `10`, `20`, …; no writer adds it (a
  Calc-U-1600 module instance keeps its template's line, as it keeps the
  rest of the file; a template saved by a preset's `saveas:` does not).
  Instances ignore it and are listed by name.
- The magnetic card has one template, the **fresh** card (§1). It is
  always there and has no file.
- A medium is addressed by its name tag or by its file
  ([README.md §3](README.md#3-addressing-a-resource)). A `name:`
  reference finds bundled media first, then the save folder. Of two
  files in the save folder with the same name tag, the one whose file
  name the name gives wins, else the first by file name.
- **Every file a product writes for a medium** starts with a comment
  line that names the product and the kind (`# Calc-U-59 magnetic card`,
  `# Calc-U-1600 floppy disk image`, `# Calc-U-1600 cassette`,
  `# Calc-U-1600 memory module instance …`) and carries `saved`, the
  time of the write. So does the constant memory file (§4). Readers
  ignore the comment; `saved` is informational.
- **The header** (`format`, `format-version`, the name tag,
  `description`, `insert-notice`, `template`, `saved`, `menu-sort`) is read alike for every kind and
  for the constant memory file: `format` and `template` exactly as
  written, the name tag required and not empty (the constant memory file
  has none). A file of another `format` or another `format-version`
  cannot be read, like any other file that breaks its section; the
  reason names the format ("unsupported floppy disk format-version 1
  (this build reads 3)").

---

## 1. Magnetic card

The TI-59's removable magnetic strip, with two sides, 0 and 1. A side
holds one bank, a quarter of the TI-59's memory, numbered 1 to 4. Both
sides can hold the same bank number. A card is **fresh** while neither
side has been written.

### 1.1 Keys

```yaml
# Calc-U-59 magnetic card
format: ti59-magnetic-card
format-version: 3
card-name: "My Program"
description: "Bank 1 and 2 of the plotter program"
saved: 2026-11-12T10:00:00Z
cue-card:
  title: My Program
  A: run
sides:
  0:
    partition: 0x1C
    data-type: program
    bank: 1
    protection: false
    checksum: 0x02
    encoding: register-hex
    bytes: |
      R000: 00 29 43 59 40 58 21 67
      # … 30 rows in all
  1:
    # …
```

| Key | Required | Value |
|---|---|---|
| `format` | yes | `ti59-magnetic-card` |
| `format-version` | yes | `3` |
| `card-name` | yes | The name tag. Must not contain `"` or a newline |
| `description` | no | One line about the card |
| `insert-notice` | no | One line, shown when the template is inserted (Templates and instances) |
| `template` | no | `true`: a template |
| `menu-sort` | no | Sorts a template in its picker instead of its name ([Templates and instances](#templates-and-instances)) |
| `saved` | no | ISO-8601 UTC time of the last write, `YYYY-MM-DDTHH:MM:SSZ`. Informational |
| `cue-card` | no | The card's labels ([cue-card.md](cue-card.md)) |
| `sides` | yes | A mapping with `0`, `1` or both. A side not written yet is left out; an empty `sides` is a fresh card |

Each side:

| Key | Required | Value |
|---|---|---|
| `partition` | yes | The header's partition byte, as the ROM writes it |
| `data-type` | yes | `program` or `data` |
| `bank` | yes | 1–4; shown in that side's corner of the card |
| `protection` | yes | `true` or `false`: the side was written protected (`−n Write`) |
| `checksum` | yes | The header's checksum byte |
| `encoding` | yes | `register-hex` |
| `bytes` | yes | Exactly 30 rows, the bank's registers. The row labels are the bank's register numbers, (bank − 1) × 30 … + 29, and are informational. Byte order: [README.md §1.1](README.md#11-byte-blocks) |

- A damaged file is refused as a whole. A side is never read with parts
  blanked: every side key and all 30 rows are required.
- The ROM checks what it checks on real hardware: the partition on a
  read at idle, the bank number on `n INV Write`.

### 1.2 Card files and in-file cards

A card file holds a side as the ROM writes it: header bytes and raw
registers. A preset's **in-file card** ([preset.md §3.1](preset.md#31-magnetic-cards-59-ti-59))
describes a side by its contents instead (bank, program, data), and is
built into the same bytes when it goes in. A preset saves an in-file
card, with its cue card, by `saveas:` ([preset.md §5.2.1](preset.md#521-saveas));
there is no other way to save one. A card the user starts new is the
fresh card, under a name given when it is armed (§1.3).

### 1.3 Using a card

- **Arm** (`arm:` in a preset, or the frontend): the card is made ready
  for the user to feed. It is fitted, not read, and the machine doesn't
  detect it. The user feeds it by tapping a corner.
- **Insert** (`card:` in a preset, or the user feeding an armed card):
  one side passes through the reader, which reads it or writes it. After
  it has passed, the card is fitted ([cue-card.md §2](cue-card.md#2-fitting)).
- A reference to a card file that doesn't exist is an error. A frontend
  asks for the name when it arms a fresh card: that is Name & Save done up
  front, and the instance's file is written at the card's first write. The
  fresh card itself is never written.

### 1.4 Written cards

- A side the machine writes goes into the card's file (an instance), or
  stays in memory for an in-file card.
- A write into a card file rewrites the file whole, in the key order of
  §1.1, after the comment line `# Calc-U-59 magnetic card`. It replaces
  only the side that was written, keeps `card-name`, `description`,
  `insert-notice`, `template` and `cue-card` as they were, and sets `saved` to the time of
  the write. Other comments in the file are not kept.
- A template card is never written; the product makes an instance first
  or refuses the write.
- A card file's cue card is its own `cue-card`; a saved in-file card
  takes the one it was defined with. A card saved without a cue card
  gets one whose title is its card name.
- The corners of a card's cue card show the banks of its written sides;
  they follow from the sides and are not set by hand.

---

## 2. Floppy disk

The Sharp 2.5" pocket floppy disk, with two sides, 0 and 1, used one at a
time: the disk of the PC-1600's CE-1600F, and the one file format of every
product with a floppy drive, so a disk goes from one product to another.
The file holds the raw bytes of both sides and nothing else. It knows
nothing about files: the filesystem inside a side is Sharp's, which the
CE-1600P ROM reads as on real hardware. The reader and writer are the
library's (`library/media/Floppy`). The
filesystem inside a side is described in the research repository:
[PC-1600-Filesystem.md](https://github.com/tinue/PC-1600-Ref/blob/main/Storage/PC-1600-Filesystem.md) §5 and
[PC-1600-Floppy-CE-1600F.md](https://github.com/tinue/PC-1600-Ref/blob/main/Storage/PC-1600-Floppy-CE-1600F.md) §2.

### 2.1 Keys

```yaml
# Calc-U floppy disk image
format: sharp-floppy
format-version: 3
disk-name: "Formatted"
description: "Formatted, both sides empty"
template: true
saved: 2026-09-19T10:17:46Z
sides:
  0:
    encoding: addressed-hex
    bytes: |
      $0000: 00...
      $0200: F2 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00
      $0210: 00...
      $0400: F2 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00
      $0410: 00...
  1:
    encoding: addressed-hex
    bytes: |
      $0000: 00...
```

Side 1 of the example is unformatted; side 0 has just been through
`INIT`.

| Key | Required | Value |
|---|---|---|
| `format` | yes | `sharp-floppy` |
| `format-version` | yes | `3` |
| `disk-name` | yes | The name tag; non-empty. Writers double-quote it, so it must not contain `"` or a newline |
| `description` | no | One line, the picker's tooltip. Written double-quoted, or single-quoted when it holds a `"`. Name & Save and autosave keep it |
| `insert-notice` | no | One line, shown when the template is inserted (Templates and instances). Quoted as `description`; Name & Save and autosave keep it |
| `template` | no | `true`: a template. Written only by a preset's `saveas:` as a template; Name & Save never writes it |
| `menu-sort` | no | Sorts a template in its picker instead of its name ([Templates and instances](#templates-and-instances)) |
| `saved` | no | ISO-8601 UTC time of the last write, `YYYY-MM-DDTHH:MM:SSZ`. Informational |
| `sides` | yes | Exactly the keys `0` and `1` |
| `sides.0`, `sides.1` | yes | Exactly `encoding` and `bytes` |
| `…encoding` | yes | `addressed-hex` |
| `…bytes` | yes | A `\|` block scalar in `addressed-hex` covering exactly `0x10000` bytes |

Version 2 (Calc-U-1600 0.9: `format: ce1600f-floppy`, `format-version: 2`,
the same body) is read as version 3; a file is written as version 3. A
file of another version cannot be read, like any other file that does
not follow this section. Converting version 1 (Calc-U-1600 0.8.x) is
[preset.md §9.4](preset.md#94-calc-u-1600-floppy-disk-version-1).

### 2.2 Sides and byte order

- Each side is 65536 bytes: 16 tracks × 8 sectors × 512 bytes. The drive
  is single-sided and the disk is turned by hand, so each side is its own
  volume.
- Byte offset within a side = logical sector × 512, where logical sector
  = track × 8 + sector, sectors numbered from 0 (the CE-1600P ROM's
  numbering). The boot sector is at `$0000`, the FAT at `$0200`, its copy
  at `$0400`, the directory at `$0600`–`$0BFF`, the first data cluster at
  `$0C00`.
- Sector ID fields, gaps and other on-track formatting are not stored.

### 2.3 Writing

- Writers emit, in this order: the comment line
  `# <product> floppy disk image` (`# Calc-U-1600 floppy disk image`), `format`, `format-version`,
  `disk-name`, `description` (when set), `insert-notice` (when set),
  `template` (when true), `saved`, `sides`. Indent 2 spaces per level; `addressed-hex` in its canonical
  form ([README.md §1.1](README.md#11-byte-blocks)).
- `saved` is set on every write; the file is always rewritten whole.
- A product keeps an inserted disk in memory and rewrites the whole
  file about half a second after the machine writes to it (under the
  harness: at the end of the command). A change another tool makes to
  the file while the disk is inserted is lost at the next such write:
  eject the disk (or quit the product) before editing its file, and
  insert it again afterwards.
- The reader and writer: `library/media/Floppy`.

---

## 3. Cassette

A cassette for the cassette recorder of a CE-150, CE-1600P or
CE-126P (the media place `cassette-recorder`, the place word
`cassette`). What the cassette holds, its tape, is sound,
in a `.wav` file. The **cassette definition** (`.cassette.yaml`) gives
it a name and a description, like any other medium, and refers to the
sound file, as a preset refers to a `.bas` or `.bin` file.

### 3.1 Keys

```yaml
# Calc-U-1600 cassette
format: cassette
format-version: 1
cassette-name: "Games"
description: "Three games saved with CSAVE"
saved: 2026-11-17T10:00:00Z
audio: { file: games.wav }
position: 0
```

| Key | Required | Value |
|---|---|---|
| `format` | yes | `cassette` |
| `format-version` | yes | `1` |
| `cassette-name` | yes | The name tag. Must not contain `"` or a newline |
| `description` | no | One line about the cassette |
| `insert-notice` | no | One line, shown when the template is inserted (Templates and instances) |
| `template` | no | `true`: a template. Its sound file is never written either |
| `menu-sort` | no | Sorts a template in its picker instead of its name ([Templates and instances](#templates-and-instances)) |
| `saved` | no | ISO-8601 UTC time of the last write. Informational |
| `audio` | yes | The sound file, by `file:` only, relative to the cassette definition |
| `position` | no | Reserved for future use (where the tape stands, in seconds from the start of the sound). Must be `0`, the default; any other value is an error |

- The sound file is a WAV file of the tape's sound. Its sample format is
  PCM of 8, 16, 24 or 32 bits or 32-bit float, any rate, the channels
  mixed down when read; a recording
  is written as mono 16-bit PCM at 48 000 samples per second.
- A cassette is the same file for every model; what is on its tape is
  the machine's own format, so a PC-1403's CLOAD finds nothing on a
  PC-1500's tape.
- The library bundles one template, **Blank** (`library/media/cassettes/`):
  a tape without sound, which records.
- Recording onto an instance writes into its sound file. Name & Save
  copies the definition and the sound file, and writes them side by
  side. A definition written by hand around an existing WAV may name it
  by any relative path.
- Writers emit, in this order: the comment line `# <product> cassette`
  (`# Calc-U-1600 cassette`),
  `format`, `format-version`, `cassette-name`, `description` (when set),
  `insert-notice` (when set), `template` (when true), `saved`, `audio`,
  `position`.
- Several recordings on one tape are part of the sound, not of this
  format. Which recorder connection a cassette is used on belongs to the
  machine, not to the cassette.
- A `.wav` file on its own is a program file, not a cassette: a preset's
  `program:` loads it into the program area. A cassette definition is a
  medium, inserted into the cassette recorder.

---

## 4. Constant memory file

The TI-58C's RAM that keeps its contents while the calculator is off,
together with the cue card fitted at the time. The product writes it and
reads it back when a TI-58C starts. It can't be inserted or ejected, and
there is one per product. Where it is kept is the product's.

A preset doesn't write the file. Its cold boot zeroes the machine's
constant memory, not the file, before the processor starts; the machine
then holds what the ROM's start-up leaves there and what the preset
puts there. When a TI-58C starts from the file, its RAM is loaded from
it before the processor is powered. That machine keeps the file up to
date like an instance: at the latest half a second after its constant
memory or its fitted cue card changes, and when the session is
suspended or the product quits.

### 4.1 Keys

```yaml
# Calc-U-59 TI-58C constant memory
format: ti58c-constant-memory
format-version: 1
saved: 2026-11-17T10:00:00Z
cue-card:
  title: Loan
  A: n
ram:
  encoding: register-hex
  bytes: |
    R000: 00 00 00 00 00 00 00 25
    R059: 00 00 00 00 00 00 10 00
```

| Key | Required | Value |
|---|---|---|
| `format` | yes | `ti58c-constant-memory` |
| `format-version` | yes | `1` |
| `memory-name` | no | A name tag, for a product that lists constant memory files |
| `description` | no | One line |
| `saved` | no | ISO-8601 UTC time of the last write, written each time. Informational |
| `cue-card` | no | The cue card fitted when the file was written ([cue-card.md](cue-card.md), a stand-alone cue card). Absent: none fitted |
| `ram` | yes | `encoding: register-hex` and `bytes`: the constant memory as its 64 raw registers, `R000`–`R063`; the registers H00 to H03 are `R060` to `R063`, and a register above `R063` is an error. A register that is not listed is zero; writers leave out registers that are zero. Byte order: [README.md §1.1](README.md#11-byte-blocks) |

---

## 5. RAM card

A RAM card of the PC-1360, the PC-1475, the PC-1460 and the PC-1350: battery-backed static RAM of 2,
4, 8, 16, 32 or 64 KB and nothing else, no controller and no ID. The file holds the
card's bytes and its size, nothing about what the ROM keeps in it; which
Sharp card it was (CE-212M, CE-2H32M …) and its shape are not stored. The
module slots hold the cards, the PC-1350's and PC-1350J's those of 8 and 16 KB,
64 KB only the PC-1475's: the templates are the product's
bundled cards, one per size, empty (`RAM card 8 KB`; Calc-U-1600's
`frontends/qt6/resources/cards/`);
Name & Save of a card in a slot makes an instance. The reader and writer:
Calc-U-1600's `sc61860/app/MediaKinds1403`.

### 5.1 Keys

```yaml
# Calc-U-1600 RAM card
format: ram-card
format-version: 1
card-name: "Programs"
saved: 2026-12-16T10:00:00Z
size-kb: 8
content:
  encoding: addressed-hex
  bytes: |
    $0000: 20 21 22 23 24 25 10 30  E0 31 E0 30 E0 D0 F9 00
    $0010: 00...
```

| Key | Required | Value |
|---|---|---|
| `format` | yes | `ram-card` |
| `format-version` | yes | `1` |
| `card-name` | yes | The name tag; non-empty. Writers double-quote it, so it must not contain `"` or a newline |
| `description` | no | One line, the picker's tooltip. Quoted as in §2.1; Name & Save and autosave keep it |
| `insert-notice` | no | One line, shown when the template is inserted (Templates and instances). Quoted as `description`; Name & Save and autosave keep it |
| `template` | no | `true`: a template. Written only by a preset's `saveas:` as a template; Name & Save never writes it |
| `menu-sort` | no | Sorts a template in its picker instead of its name ([Templates and instances](#templates-and-instances)) |
| `saved` | no | ISO-8601 UTC time of the last write, `YYYY-MM-DDTHH:MM:SSZ`. Informational |
| `size-kb` | yes | The card's size in KB: `2`, `4`, `8`, `16`, `32` or `64` |
| `content` | no | Exactly `encoding` and `bytes`. Left out: an empty card, all bytes 00. Writers always write it |
| `content.encoding` | in `content` | `addressed-hex` |
| `content.bytes` | in `content` | A `\|` block scalar in `addressed-hex` covering exactly the card's size (`size-kb` × 1024 bytes) |

### 5.2 Bytes

- Offset 0 is the card's first byte, whatever address the slot puts it
  at; the card's last byte is its top. Where the PC-1360 sees a card
  depends on the cards in both slots (PC-1403-Ref
  `PC-1350-1360/PC-1360-Memory-Map.md`, RAM cards).
- A card leaves the machine as switching off leaves it: what is written
  while the machine runs carries the power-off routine's mark and the card's
  header as the ROM would write them at OFF, so the card can be put into
  another PC-1360 and its contents are kept. Saving does not change the
  card in the slot. A card that is the PC-1475's RAM disk `F:` carries
  neither: it is written as it is.

### 5.3 Writing

- Writers emit, in this order: the comment line
  `# <product> RAM card`, `format`, `format-version`, `card-name`,
  `description` (when set), `insert-notice` (when set), `template` (when
  true), `saved`, `size-kb`, `content`. Indent 2 spaces per level;
  `addressed-hex` in its canonical form ([README.md
  §1.1](README.md#11-byte-blocks)).
- `saved` is set on every write; the file is always rewritten whole.
- An instance in a slot is rewritten after the machine changes the card
  (autosave, Templates and instances).
