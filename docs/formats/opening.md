# Opening a file

How a file handed to a product is classified and what it is opened as:
by a drop, by Open With, as the file named when a desktop program
starts, from the file dialog of Load Preset…, or from the harness. The frontend decides nothing about the
file; the app session classifies it and opens it.

Terms follow `docs/GLOSSARY.md` (Open, File kind, Preset, Medium,
Notice).

| Thing | Defined in |
|---|---|
| The command, its request and reply | `library/opening/OpenRequest.hpp` |
| The checks in order, `looksLikePreset`, `wouldTake` | `library/opening/Classify.cpp` |
| What follows each result; several files; a file kept | `library/opening/OpenPart.cpp` |
| How a preset and a medium are opened (the presets and media parts) | `library/opening/OpenPart.cpp` |
| A product's file kind | `library/opening/FileKind.hpp` |
| The program file kinds, a program loader | `library/opening/ProgramFileKind.cpp`, `library/opening/ProgramLoader.hpp` |
| Loading a program: requests and commands (§8) | `library/opening/ProgramPart.cpp` |
| The program items of File (§8) | `library/shell/MenuModel.cpp` (`ShellProduct::programSuffixes`) |
| The frontends' program flows (§8) | `library/qt6/ProgramLoading.cpp`, `library/web/components/useProgramLoading.jsx` |
| The start file | `library/opening/StartFile.cpp` |
| Calc-U-59's file kinds | `products/calc-u-59/app/TIFileKinds.cpp` |
| Calc-U-1600's size limits | `products/calc-u-1600/app/SharpFileKinds.cpp` |
| Calc-U-1600's program loader | `products/calc-u-1600/app/SharpProgramLoader.cpp` |

---

## 1. The command

```
open             {files: [{name, path?, bytes?}], way, upload?, confirmed?}
open-would-take  {name, size?} → {takes}
```

| Key | Meaning |
|---|---|
| `files` | One file; several only from a Web file dialog (§5). Each needs a `name` or a `path` |
| `name` | The file's name without folders. Without it, the last part of `path` |
| `path` | Where the host has the file |
| `bytes` | The file's content. Absent: the host could not read it |
| `way` | `drop`, `open-with`, `start`, `dialog` or `harness`. Absent: `drop` |
| `upload` | The host cannot write the file back (a Web frontend). A preset is then opened from an upload folder (§5), or from its content without one; a medium is imported first |
| `confirmed` | The user said yes to replacing a medium of the same name (§4) |

**Reply.** `{as, file, detail}`:

| `as` | `detail` |
|---|---|
| `preset` | empty |
| `medium` | the place word of the media place it went into, or `imported` |
| `file-kind` | the file kind's name (§3) |
| `kept` | empty: the session was busy or had no machine; the file is opened when it is free (§6) |

A refusal is the reply `done = false` with its sentence, and the same
sentence as a notice; the app log takes it at warn ("A file was not
opened: <sentence>"). Every sentence names the file.

`open-would-take` answers for a drag before the drop: `takes` is true
when the drop would not be refused by size or as hidden, and the name has
a preset extension (when presets are opened), a media suffix, or a file
kind's name rule takes it (`FileKind::takesName`). The size is checked against the `drop` limit,
only when `size` is given.

## 2. The checks, in order

Names are compared in ASCII lower case. The first check that applies
decides.

| # | Check | Result |
|---|---|---|
| 1 | `bytes` absent | refused: "`<name>` could not be read." |
| 2 | more bytes than the way's limit (§2.1) | refused: "`<name>` is larger than `<limit>` and is not opened." |
| 3 | the name starts with `.` | refused: "`<name>` is a hidden file and is not opened." |
| 4 | presets are opened, and the name ends in one of the product's preset extensions | a preset, whatever it holds |
| 5 | the name ends in one of the product's media suffixes | a medium (§4) |
| 6 | the first of the product's file kinds, in its order, that takes the file | that file kind (§3) |
| 7 | presets are opened, and `looksLikePreset(bytes)` | a preset |
| 8 | none | refused: "`<product>` cannot open `<name>`." |

`<product>` is `Calc-U-59` or `Calc-U-1600`. Presets are opened when the
open part is given the presets part. A preset that does not load is
refused with the preset loader's sentence.

### 2.1 Size limits

| Product | `drop` | `open-with` | `start` | `dialog` | `harness` |
|---|---|---|---|---|---|
| Calc-U-59 | none | none | none | none | none |
| Calc-U-1600 | 1 MiB | 1 MiB | 1 MiB | none | none |

`<limit>` is written as `<n> MiB` or `<n> KiB` when it is a whole number
of them, else `<n> bytes` (`sizeText`).

### 2.2 `looksLikePreset`

True when all of these hold, after an optional UTF-8 byte-order mark
(`EF BB BF`):

- some line starts with `model:` in its first column (the first line, or
  a line after a `\n`);
- the content holds no zero byte;
- the content is well-formed UTF-8: no overlong form, no surrogate,
  nothing above U+10FFFF.

### 2.3 Suffixes per product

| Product | Preset extensions | Media suffixes |
|---|---|---|
| Calc-U-59 | `.ti59` `.ti58` `.ti58c` | `.magnetcard.yaml` |
| Calc-U-1600 | `.pc1500` `.pc1500a` `.pc1600` | `.module.yaml` `.floppy.yaml` `.cassette.yaml` |
| Calc-U-1403 | `.pc1403h` `.pc1403` | — |

## 3. File kinds

A product's file kinds are asked in the order of the tables. `takes`
decides on the whole file; `takesName` decides on the name alone and
answers `open-would-take`.

### 3.1 Calc-U-59

Each kind decides by the name alone (`takes` is `takesName`). No two take
the same name.

| Kind name | Takes | What follows |
|---|---|---|
| `asm-overlay` | a name that ends in `.asm` and is longer than it | read into the debug panel as by its Select File |
| `keystroke-program` | a name that ends in `.keystrokes.yaml` and is longer than it | its steps are written into the machine's program memory, as a preset's `program:` writes them, without a cold boot; the partition, the data registers and the steps it does not list stay. Also while paused |
| `rom-module-file` | a name that ends in `.rom.yaml` and is longer than it | refused (§3.3) |
| `constant-memory-file` | the name `ti58c.memory.yaml` | refused (§3.3) |

`.u59` and `.bin` files are taken by nothing and refused by check 8.

### 3.2 Program files

A product with a program loader (`LibraryPartsSetup::programLoader`) has
the library's two kinds `basic-program` and `machine-code-program`, asked
after its own kinds, BASIC first. Both take every name (`takesName` is
always true); the content decides (the loader's `kindOf`, which may also
read the name).

What follows:

| Way | Then |
|---|---|
| `harness` | loaded at once: BASIC by `loadBasic`, machine code by `loadCode` without an address; a container's first program. Code that needs an address is refused |
| every other way | the stream topic `program-opened {name, kind, bytes, path}` (`kind` the kind's name, `path` empty when the host has none); the frontend runs the flow of File ▸ Load BASIC Program… or Load Machine Code… on it, without their file dialog (§8) |

Calc-U-1600 (over `programfile::classify` in
`products/calc-u-1600/core/ProgramFile.hpp`):

| The file is | Kind name |
|---|---|
| a BASIC listing, or tokenized BASIC of the PC-1500 or PC-1600 | `basic-program` |
| machine code behind a CE-158 or PC-1600 header (LH5801 or Z-80) | `machine-code-program` |
| headerless, taken for code by the classifier, and named `….bin` (any case) | `machine-code-program` |
| headerless otherwise (also `.rom`) | neither |
| a cassette WAV: its first readable file | the kind of that file, by the rows above |
| a cassette WAV without a readable file | `basic-program` (its loader says why) |
| empty, or anything else | neither: checks 7 and 8 follow |

Calc-U-1403 (`products/calc-u-1403/app/Loader1403`, over the core's
`core/Program/ProgramFile.hpp`):

| The file is | Kind name |
|---|---|
| named `….bin`, or a `CSAVE M` tape image (ID 76) named `….bas`, `….tap` or `….img` | `machine-code-program` |
| named `….bas`, `….tap` or `….img` otherwise (any case; its loader says why one is no program) | `basic-program` |
| named anything else | neither: checks 7 and 8 follow |

### 3.3 Refusal sentences of the file kinds

| Product | Case | Sentence |
|---|---|---|
| Calc-U-59 | `rom-module-file` | "`<name>` was not opened: this release takes a Solid State ROM module by its ID only." |
| Calc-U-59 | `constant-memory-file` | "`<name>` was not opened: it is Calc-U-59's own constant memory file." |
| Calc-U-59 | `keystroke-program`, no bytes | "`<name>` could not be read." |
| Calc-U-59 | `keystroke-program`, not a valid file or a step beyond the model's last step | "`<name>`: `<the keystroke program reader's reason>`" |
| Calc-U-59 | `asm-overlay` | the ASM overlay reader's sentence |
| a program loader | `harness`, the loader refuses | "`<name>`: `<the loader's reason>`" |

## 4. Media

A file taken by a media suffix is read by the product's media kind first.

| Case | Result |
|---|---|
| unreadable | refused with the media reader's sentence |
| it fits more than one place now | refused: "`<name>` fits more than one place; choose it in the picker of the place it should go into." |
| it fits no place now, not an upload | refused: "The `<model>` has no place for `<name>` now; a `<kind name>` goes into `<places>`." (`<places>` joined with `, ` and a last ` or `; without any place in the catalogue the sentence ends after "now.") |
| it fits no place now, an upload | imported into the save folder, the same sentence as a notice; reply `detail: imported` |
| one place, which refuses now | refused with that place's sentence; nothing imported |
| one place, not an upload | used from where it lies, written back there unless it is a template |
| one place, an upload | imported into the save folder, then put into the place |

An import whose name is already taken, and not `confirmed`, is a
question, not a refusal: the reply's reason begins with `asks: ` and
holds the question, and no notice is given. The frontend asks; on yes it
sends the same `open` with `confirmed: true`, on no nothing.

## 5. Several files, and an uploaded preset

Several files come only from a Web file dialog, and are one folder only
with an upload folder (`/uploads`). Without one, or without a preset
loader, the first file is opened alone. An uploaded preset alone (one file
with `upload` that check 1 to 3 take as a preset) goes the same way, a
folder of its own.

1. A new folder `<upload folder>/open-<n>` is made (`n` counts up from 1,
   past folders that exist), and every file with bytes is written into
   it under its name without folders.
2. The preset is the first by name (ASCII lower case) among the files with
   a preset extension; when there are none, among the files that
   `looksLikePreset`. Hidden files and files without bytes are passed
   over.
3. With no such file, the first file of the request is opened alone.
   Else the preset passes checks 1 to 3 and is loaded from its path in the
   folder as an upload: a relative `file:` it names is looked up in the
   folder by its last part alone (`cards/a.magnetcard.yaml` is
   `a.magnetcard.yaml`), since the files lie there without their folders;
   `~/` and absolute paths resolve as for any preset. The messages name the
   preset by its file name.

| Case | Sentence |
|---|---|
| the folder cannot be made | "The files could not be put together in `<folder>`: `<reason>`" |
| a file cannot be written | "`<file>` could not be written to `<folder>`: `<reason>`." |
| a relative file the preset names is neither in the folder nor in the file cache | "The preset `<preset>` names the file `<path>`, which was neither chosen with it nor earlier: choose the preset together with every file it names." |

### The file cache (the Web)

The Web host gives a file cache, `<mount>/cache` in the browser's kept
storage (`OpenSetup::cacheFolder`, `files/FileCache.hpp`). It keeps every
file the page uploads or picks but a preset it loads once: every file of an
`open` with `upload` but the preset it opens, and every file of the host's
file picker (Import Media…), by its name without folders, a newer file of
a name replacing the older. A relative file an uploaded preset names that is not in
its folder is looked up in the cache by its last part; so a preset whose
files were opened before can be opened, or chosen as a startup preset,
alone. A file that cannot be kept is opened all the same; the app log says
why at warn.

## 5a. Choosing a startup preset

`choose-startup-preset {model, ref}` or, on the Web, `{model, files:
[{name, bytes}]}` is the settings row's "Choose…". The command needs the
settings file and the presets (`OpenSetup::settings`); `model` must have a
`[preset]` key.

1. With `files` (only where there is a file cache), every file is written
   into the cache, the preset as well, chosen among them as in §5 step 2;
   `ref` is the preset's path in the cache.
2. The preset is read as the startup load reads it (`PresetsPart::checkStartup`):
   the files it names, and its model is `model`.
3. Only when it passes is `[preset] <model>` set to `ref`; the settings topic
   shows it. A file that cannot be written keeps the value for the run, with
   the notice of `set-setting`.

| Case | Sentence |
|---|---|
| no preset among the files | "None of the chosen files is a preset." |
| the preset cannot be kept | "The preset `<name>` could not be kept in the file cache: `<reason>`." |
| the check fails | "The preset `<name>` cannot be the startup preset of the `<model>`: `<reason>`" |

Each is the refusal, a notice and the app log line `Settings: [preset]
<model> not chosen: <sentence>` (warn). A
startup preset in the cache is read as an upload there at every start.

## 6. A file while the session is busy

When the session runs an operation or has no machine, the request is
kept and replied to with `as: kept`. A later request replaces the kept
one (the app log says so, at info). The kept file is opened when the session is free; a
refusal is then a notice only, and a question becomes the notice
"`<name>` was not opened: `<question>`".

## 7. The ways in

| Way | Qt6 (macOS, Windows, Linux) | Swift (Calc-U-59, iOS and iPadOS) | Web |
|---|---|---|---|
| `drop` | one file dragged onto the window; the window is raised first | none | exactly one file dropped onto the page; a drop of more is ignored. `upload: true` |
| `open-with` | macOS: a file opened from Finder or dropped onto the Dock icon, also at a cold launch | none | none |
| `start` | the last argument after the program's name that does not start with `-` and names an existing file, opened once the window is shown | none | none |
| `dialog` | the file chosen in Load Preset… | the file chosen in the file importer of Load Preset… | the files chosen in Load Preset… (the product's `presetUploads`: the presets and the files a preset can name), `upload: true` |
| `harness` | the harness's `open <path>` | — | — |

The settings row's "Choose…" (§5a) is no `open`: Qt6 sends the chosen
path, Swift the path picked in its file importer (and keeps a
security-scoped bookmark of it, so that the next start can read it), the
Web the files picked with the product's `presetUploads`.

A drag shows a pointer that accepts only one file the session would take
(`open-would-take`, with the file's size). Calc-U-59's Qt6 frontend takes
its own options and their values (`--grab`, `--after`, `--pacing-probe`)
out of the arguments before the start file is looked for
(`programArguments`).

## 8. Loading a program

`opening/ProgramPart.hpp`: the requests and commands of a product with a
program loader, for File ▸ Load BASIC Program… and Load Machine Code…,
the flow on `program-opened` (§3.2) and the harness. Each call carries the
file's bytes; nothing is kept between calls.

| Name | Shape | Arguments | Value |
|---|---|---|---|
| `program-kind` | request | `{bytes, name?}` | `ProgramKindReply` |
| `code-plan` | request | `{bytes, file?, address?, length?, …}` | `CodePlanReply` |
| `load-basic` | command | `{bytes, name, file?}` | — |
| `type-basic` | command, an operation | `{bytes, name}` | — |
| `load-code` | command; an operation with `run` | `{bytes, name, file?, address?, length?, run?, …}` | `CodeLoadedReply` |
| `program-opened` | stream topic | — | `{name, kind, bytes, path}` |

- `file`: the program of a container (a cassette WAV), from 1; without
  it the first. `name`: the file's name, put in front of every refusal
  ("`<name>`: `<reason>`"). `address`: the text the user typed, read by
  the loader; `length`: a number of bytes; a product's own arguments
  follow (Calc-U-1600: `cpu`, `lh5803` or `z80`, for headerless code).
- `program-kind` answers what a file is: `program` (what it opens as:
  `basic-program`, `machine-code-program` or empty), `kind` (the
  product's name of the format), `words`, `looksLike`, `damaged`,
  `hasHeader`, `headerName`, `loadAddress`, `bank`, `length`, `start`,
  and for a container `tapeFiles`, `tapeKinds` (as `kind`) and
  `tapePrograms` (as `program`). A frontend asks which program of a
  container to load when there are several, and takes the flow of that
  program's `tapePrograms` entry.
- `code-plan` is asked again with every change of the address dialog's
  text: `refusal` (empty: the plan holds), `needsAddress`, `proposed`,
  `placeholder`, `length`, `cpu` and `cpuNote` (a machine with two
  processors), `where`. Text that is no address the loader reads gives
  the plan without an address with the loader's hint as `refusal`,
  `needsAddress` false and `where` empty.
- `load-basic` and `load-code` write at once. `load-code` answers
  `summary`, `range`, `area`, `bank`, `newCommand`, `newNote`,
  `callCommand`, `callNote` (how to keep BASIC off the code and how to
  start it; empty where the product has nothing to say, and the
  frontends then leave that part of their dialog out and type nothing),
  `warnings` and `started`. With `run`, and a file that names where to start, it is an
  operation: it types the starting command, then waits until the machine
  is idle (its prompt ready for 20 frames in a row), at most one hour of
  emulated time (then done all the same, with a `log` line); `started`
  is then true.
- `type-basic` types a listing in, or other text (a line without a
  number is typed and then not stored); only where the loader types in.
  Refused: "`<name>`: The file is empty.", "`<name>`: Only a BASIC
  listing (text) can be typed in.", or the loader's reason with the lines
  not stored ("`<name>`: `<Reason>`: "`<line>`", "`<line>`".").
- Every call is refused while an operation runs ("Another operation is
  running."); every one but `program-kind` needs a machine.
- The preset section `program:` (`opening/ProgramSection`, preset.md
  §4.1) carries out the same loads; its keys follow the loader's
  capabilities: `text:` and `typed:` only where it types in, `length:`
  only where it takes a length.
- The frontends' side is the library's too. A product with a program
  loader names the suffixes of its files per kind in its shell product
  (`shell::ShellProduct::programSuffixes`); the menu model then puts Load
  BASIC Program… (`load-basic-program`) and Load Machine Code…
  (`load-machine-code`) into File, and More, before the product's own
  items there. The flows above (the file dialog with the kind's filter or
  accept list and its folder of `[folders]`, which program of a container,
  the address dialog, what was loaded, the flow on `program-opened`) are
  `qt6/ProgramLoading` with `qt6/CodeAddressDialog` and the Web's
  `useProgramLoading` with `CodeAddressDialog.jsx`.
