# The harness with Calc-U-1600

`calcu --product c1600` runs every model of Calc-U-1600, and the PC-1421,
PC-1261, PC-1460, PC-1350 and PC-1350J, without a window (what is the SC61860 models' own:
[Harness.md](../../sc61860/docs/developer/Harness.md) there); its alias
`--product c1403` starts the PC-1403H instead of the startup model: the product's app layer (`app/SharpAppPart`, as the frontends host
it; `app/HarnessProduct.cpp`) in emulated time only, so two runs give the
same replies. This file holds what is Calc-U-1600's: where the run finds
its files, the product's values of the common commands, and the `c1600`
commands (`app/SharpHarnessCommands.cpp`). The common harness (commands,
replies, `--json`, options, exit status, `serve`, `attach`) is in
`docs/formats/harness.md` at the repository root; the DAP server of
`serve --dap <port>` is in the repository's `docs/DAP.md`.

## Running it

| What | How |
|---|---|
| Build | the target `calcu` of a root tree: `cmake --build ../../build/tests --target calcu`; the program is `build/tests/library/harness/cli/calcu` |
| One-shot | `calcu --product c1600 wait 2s then display-text then ticks` |
| Serve | `calcu --product c1600 serve`: one command per line, one reply per line; from Python `library/harness/python/calcu_serve.py` |
| Debugger | `calcu --product c1600 serve --dap <port>` (`docs/DAP.md`) |
| Attach | a development or test build of the Qt6 app (`CALCU_ATTACH`) listens on `--attach-port N`, else 59059; `calcu attach [--port N] [--json] [--messages]` drives its session |
| pytest | Calc-U-SDK's test kit `calcu-testkit` (`calcu_testkit.pc1600.Machine`, on `calcu serve` or `Calc-U-1600 --serve`; guide `docs/testkit/manual.md` there) |
| Scratch output | `headless/` (`--output-folder headless`) |

The run finds, in the source tree:

| Files | Where |
|---|---|
| ROMs | `roms/` (else the folder `CALCU1600_ROMS_DIR` names), through the product's ROM lookup (`lookUpRoms`, `app/Families`) |
| Module definitions (`*.module.yaml`) and RAM cards (`*.ramcard.yaml`) | `frontends/qt6/resources/cards/`, and the ROM set's `CE-502B.module.yaml` and `CE-157.module.yaml` |
| Host drive ROM | `firmware/pc1600-hostdrive/` |
| Bundled presets | `examples/` (`examples/bundle.yaml`; `examples:<path>`) |

It starts the startup model (the PC-1500A under the default settings),
cold booted, at key readiness. The host drive may be given a host folder
(`host-drive`, the library's command); serial ports get a host link only on `c1600 serial …
link`.

## Product values of the common commands

Those of the PC-1500, PC-1500A and PC-1600, but where a row says otherwise.

| Command | Calc-U-1600's values |
|---|---|
| `model <m>` | `PC-1500`, `PC-1500A`, `PC-1600`, `PC-1403H`, `PC-1403`, `PC-1401`, `PC-1402`, `PC-1360`, `PC-1421`, `PC-1261`, `PC-1460`, `PC-1350`, `PC-1350J` |
| `variant <v>` | PC-1500: `A01`, `A03`, `A04` (default `A04`); PC-1500A: `A04`; PC-1600: `New`, `Old` (default `New`); PC-1360: `5`, `2` (default `5`); PC-1350 and PC-1350J: `1`, `0` (default `1`) |
| `attach <place> <peripheral>[:<variant>]` | places `slot-1` (`slot-2` on the PC-1600), `printer` (`CE-150`, `CE-1600P`), `interface` (`CE-158`), `host-drive` (PC-1600: `host-drive`), `bus-rom` (`bus-rom`, several in plug order); a module by its name (`CE-1600M`, …); `CE-1600P:new`, `CE-1600P:old` |
| `key <key ID> …`, `key-down`, `key-up` | the key IDs, any case; `break` for `on` |
| `type <text>` | the text and ENTER; replies when ENTER is up |
| `wait` (idle), `wait-finished`, `idle-state` | the questions and their signals per model: [Idle](Idle.md) |
| `display-text` | the rows of text, the cell under the cursor read as the character the ROM saved there (`app/LcdTextPart`), then `indicators:` and `not text:`, or `display off` |
| `display` | PC-1600: `parts: IC2 on\|off, IC3 on\|off`, each display controller by its own switch (command `&3E` off, `&3F` on, at port `&58` IC2, `&54` IC3, `&50` both; e.g. BASIC `OUT &58,&3E`); `on: false` only with both off. The PC-1500/1500A's display is switched as a whole (no `parts:`) |
| `audio <file.wav>` | the piezo's sound into a WAV |
| `expect`, `not-expect` | text in one line of `display-text`, or `/regex/` |
| `screenshot <name>` | Copy Screen's picture, into `--output-folder`; refused on the SC61860 models (`There is no picture of the display.`) |
| debug targets | PC-1500, PC-1500A: `LH5801`; PC-1600: `SC7852`, `LH5803` |
| `watch … log`, `watch-log` | a line per hit without cycle (`-`), the SC7852's with the bank of its instruction (`3a`, `0x00`, `0x02/0x05`), the LH5803's without (`-`), the value, and only the first watched access of an instruction (`docs/formats/watch-log.md` §3) |
| `coverage`, `profile report` | each target's code space; the SC7852's cells by the page's bank of port 31H, page B's bank 3 as `3a` and `3b`, page C's banks 2 and 3 with Slot 2's vertical bank (port 28H): `SC7852 memory 3b 0x4000 …`, `SC7852 0x8000 bank=0x02 vbank=0x05 …`; the LH5803's without bank; no target offers `access-marks`, so `coverage on marks` is refused (`docs/formats/coverage.md` §3) |
| `peek`, `poke` spaces | `LH5801`, `LH5803`: `me0`, `me1`, `me1-written`, `bank=` PU × 2 + PV; `SC7852`: `memory`, `io`, `io-written`; `peek … file=<file>` writes the bytes to a file. A `poke` on `me1` is the CPU's store to ME1, on `io` the SC7852's `OUT`, with their effects (`poke SC7852 io 0x58 0x3E` switches IC2's display off); `me1-written` and `io-written` keep it and take no poke. A `peek` on `io` reads the bank ports `&28`, `&31`, `&3C` only; on `me1` a register whose read has an effect is `unreadable` |
| `bank=`, `vbank=` of `SC7852 memory` | `bank=` the page's bank in port 31H; on page B (4000–7FFF) bank 3 is one ROM chip with two halves, port 3DH bit 2 selecting them, named `3a` (P1-B3, bit 2 = 1) and `3b` (the hidden P1-B3B, bit 2 = 0), whatever the port selects now (`bank=3b`); a plain `bank=3` there is refused (`The space memory has bank 3 there only as 3a or 3b.`), and page B takes no `vbank=`. `vbank=` on page C (8000–BFFF) the vertical bank of the module in slot 2 (port 28H). The SC7852's qualifier `bank` (`break SC7852 <address> bank=3a`) is the page bank at the address, written as `bank=` takes it: `0`–`7`, page B's bank 3 as `3a` or `3b`; a plain `3` on page B, or `3a`/`3b` elsewhere, is refused. The kanji ROM of the Japanese models (bank 4 of page C with port 3DH = 02H, as the ROM's SELJROM sets it) is not emulated: bank 4 of page C reads as open bus, FFH, with or without it |
| `paper` | `paper text\|marks\|png <path>\|copy\|cut [CE-150\|CE-1600P]`, `cut-paper`; `paper text` is refused (`The CE-150 has no text layer.`): the plotters draw marks only |
| media places | `slot-1`, `slot-2` (modules), `floppy` (CE-1600P, sides 0 and 1), `cassette-recorder` (CE-150, CE-1600P) |
| media kinds | `battery-backed-module` (`.module.yaml`), `floppy-disk` (`.floppy.yaml`), `cassette` (`.cassette.yaml` with its WAV); codecs in `app/SharpMediaKinds` |
| `tape record`, `tape status` | the cassette recorder of the CE-150 or the CE-1600P; refused without one |
| media steps | `floppy { name: Formatted, side: 1 }`, `cassette { file: x.cassette.yaml }`, `eject floppy\|cassette`, `saveas { place: slot-1, as: live, name: Mine }` |
| `open <path>` | presets `.pc1500`, `.pc1500a`, `.pc1600` (or by their `model:` line); media `.module.yaml`, `.floppy.yaml`, `.cassette.yaml`; a BASIC program (`basic-program`) or machine code (`machine-code-program`) loaded at once (a WAV's first file; headerless code is refused, it needs an address); an assembly source `.asm` (`assembly-source`), assembled and loaded as machine code — the library's program kinds (`opening/ProgramFileKind`) over `app/SharpProgramLoader` |
| preset keys and sections | `program:` (the library's `opening/ProgramSection` over `app/SharpProgramLoader`), `host-drive:`, `slot-N-rom:`, `bus-rom:`, `debug:` (`app/SharpPresetKeys`, rules `app/SharpPresetRules`) |
| `state-save`, `state-restore` | the whole machine with its plugged peripherals and their media: processors, all memory with its banks, chips and clocks, modules, the CE-150's and CE-1600P's mechanism, the CE-158, the disk with its side, the cassette with its sound and position, the host drive's open handles (not its folder). Not in it: what a media place is believed to hold, the `tape record` path, the paper, the serial queues, breakpoints and history. The records: `core/Machine/StateRecords.hpp` |

## The `c1600` commands

Every command is offered on every model; one that needs what the model
lacks is refused with a sentence that says so. A command that needs a
machine is refused with the session's "no machine" sentence when there
is none. A file argument is a path relative to the working directory.

| Command | Does |
|---|---|
| `c1600 serial ce158\|rs232c feed <file> [hold=<n>]` | feeds a file into a serial port |
| `c1600 serial ce158\|rs232c capture <file>` | writes what the port sends into a file |
| `c1600 serial ce158\|rs232c link` | gives the port a host link |
| `c1600 serial ce158\|rs232c report` | the port's settings and traffic |
| `c1600 call <target> <address> [timeout=<duration>]` | runs a routine on a paused machine until it returns |
| `c1600 save-basic <file>` | the BASIC program of an SC61860 model into a listing, or a tape image (`.tap`) ([its Harness.md](../../sc61860/docs/developer/Harness.md)) |

`calcu --help` lists them.

### Program files

#### The classifier

The common harness's `program-kind`, `load-basic` and `load-code`
(`docs/formats/harness.md` §5.4) and every loader ask one classifier
(`programfile::classify`, `core/ProgramFile.cpp`; `sharp::loaders::fileKind`,
`core/Loaders.cpp`). It looks at the content, never at the name.

| Kind | The file |
|---|---|
| `empty` | no bytes |
| `basic-listing` | an ASCII BASIC listing |
| `basic-pc1500` | tokenized BASIC behind a CE-158 header |
| `basic-pc1600` | tokenized BASIC behind a PC-1600 header |
| `code-lh5801` | machine code behind a CE-158 header |
| `code-z80` | machine code behind a PC-1600 header |
| `headerless` | any other binary: machine code without a header |
| `other` | a Reserve Area, variables, plain text, or a cassette WAV without a file that can be read |

A cassette WAV is decoded and described as its first readable file; its
readable files are listed in tape order.

Header fields (for the four headered kinds):

| Field | Meaning |
|---|---|
| name | the file name the header carries; may be empty |
| load address | code only: 16 bits; `code-z80`: the bank in bits 16–23 of the header's address |
| bank | `code-z80` only; 0 otherwise |
| length | the payload length the header gives |
| start | code only: the auto-run address; a header with 0 or FFFF has none |

Words of an `other` file: `a Reserve Area (CE-158 header)`, `a Reserve
Area as text`, `variables (CE-158 header)`, `variables as text`, `plain
text`; a WAV without a readable file: `a cassette recording without a file
that can be read (<why>)`.

`damaged`: a header's start without a complete header of a known kind, or
a payload that does not decode.

#### What the PC-1500/1600 adds to the program commands

- `program-kind`: the kinds above as `kind:`; `load:` and `start:` for
  `code-lh5801`, `code-z80`; `bank:` for `code-z80`; `looks-like:
  lh5803|z80` for `headerless` bytes that look like LH5801 or Z-80 code (a
  guess; it never chooses the processor); `file <i>:` for each readable
  file of a cassette WAV (a file without a name is `(no name)`).
- `load-basic`: `<n>` chooses the file of a cassette WAV. Its sentences
  include `This file holds <words>, not a BASIC program.`, `This is
  neither a BASIC listing nor tokenized BASIC with a CE-158 or PC-1600
  header.`, `This is a PC-1600 tokenized BASIC program -- load it on a
  PC-1600.`, `The cassette recording holds <k> file(s).`, `The file is no
  cassette recording with <n> files.`; on a PC-1600 in MODE 1 a listing is
  read as PC-1500 BASIC, and a refusal says so.
- `load-code`: the code option `cpu=lh5803|z80` (PC-1600: the processor
  whose address space `address=` is in, any case; `There is no processor
  "<cpu>" (lh5803, z80).`); `length=` is taken. `range:` is in the
  processor's address space; `area: S0|S1|S2` and `bank:` on the PC-1600
  only; `new:` is `NEW &<a>` or `NEW "S<n>:",&<a>`; `start:` is `CALL
  &<a>`, `CALL #<bank>,&<a>` or `XCALL &<a>` where the header names a
  start other than 0 or &FFFF, else empty; a warning names code in a
  work area BASIC can overwrite. Other sentences: `Not a hex address
  (&0000-&FFFF).`, the classifier's for a file that is no machine code
  (`This is a BASIC listing, not machine code -- use Load BASIC
  Program.`, …).

#### The listing: `list-basic`

The common harness's `list-basic` gives the program as listing lines, one per program line, as the detokenizer
(`libsharpdx`, `sde_detokenize`) writes them, with the model's keyword
table: no blank between a variable or number and the keyword after it
(`40 ON N+1GOTO 70,50`). PC-1500, PC-1500A: the program from BASPRG_ST
($7865) to its FFH end mark. PC-1600: the program area TITLE selects (S0,
or the S1/S2 program module), read across its module banks and internal
RAM as the BASIC loader lays it down: a module bank's part ends with its
00 00 mark. No program: `done` and no lines.

`--json`: `["10 PRINT 1", "20 GOTO 10"]`.

Refusals: `The machine has
no BASIC memory.`; `list-basic reads a program in MODE 0 only.` (a PC-1600
in MODE 1); the placement's reason when the program area can't be worked
out; `The program can't be read: <the detokenizer's reason>`.

### The INSPECTOR's views: `inspect [<view>]`

The INSPECTOR's views are the library's command `inspect`
(docs/formats/harness.md §5.5), the session's requests `inspector-menu`
and `inspector-view` the panel sends too; Calc-U-1600's machines offer
these views by name:

| View | Shows |
|---|---|
| `pointers` | Pointers |
| `inventory` | Inventory |
| `lh` | LH5801 View (PC-1500) / LH5803 View (PC-1600) |
| `z80` | Z80 View |
| `basic` | BASIC Area |
| `programs` | Program Areas |
| `disks` | Disk Areas |
| `physical` | Physical RAM |
| `dump-basic` | the BASIC area as a dump |
| `dump-ml` | the Machine-Language Area as a dump |
| `dump-s1`, `dump-s2` | Program Area S1, S2 as a dump |
| `dump-disk-s1`, `dump-disk-s2` | Disk S1:, S2: as a dump |

The BASIC program's pointers (BASPRG_ST, BASPRG_END, the edit head, the
variables' start) are rows of `pointers`; its bytes are in `dump-basic`,
the whole BASIC area (PC-1600: S0) as a dump.

`inspect` alone lists the model's views (the PC-1500 and PC-1500A have no
`z80`, `programs`, `disks`, `dump-s1`, `dump-s2`, `dump-disk-s1`,
`dump-disk-s2`; the PC-1600 no `dump-ml`). A view the model lacks, asked
by name, is a done reply of one line, `<title>: not on the PC-1500` or
`<title>: not on the PC-1600`. Module YAML is the Web's request
`c1600.module-yaml`, no harness command.

### `c1600 serial ce158|rs232c …`

`ce158` is the CE-158's port, `rs232c` the PC-1600's own. The port is the
running machine's; a port it does not offer is refused, and nothing is
kept for a machine built later. No port has a host link unless `link`
asks; once asked, the file follows its port as in the app: it goes when the
port goes (a model switch, a detach) and comes back with it.

| Sub-command | Does | Reply |
|---|---|---|
| `feed <file> [hold=<n>]` | Offers the file's bytes to the port, one in each character time (ten bits at the speed the port is set to; 300 baud while it has none), counted in emulated ticks, after `n` character times of nothing. A second `feed` replaces what was left of the first | `done` |
| `capture <file>` | Makes the file empty, then appends the bytes the port sends. It is complete at `quit`, at the end of the run, and when another `capture` names another file | `done` |
| `link` | Gives the port its host link: a serial port file (`calcu1600-ce158.serial`, `calcu1600-rs232c.serial`) in the run's serial-link folder | `path: <path>`; `--json` `{"path"}` |
| `report` | The port's settings and what went through it | the lines below |

`report` lines:

```
speed: <baud> baud | not set
bits: <n> | not set
used: yes|no
host link: yes|no
received: <taken> of <fed> bytes fed
sent: <n> bytes
| <text line>
printer: <n> bytes          (ce158 only: the CE-158's printer port)
| <text line>
```

`sent` holds every byte the port sent since the machine was built; under
`sent:` and `printer:` the bytes follow as text, one `| ` line per line.

Bytes as text: a line end (LF) and printable ASCII (20–7E) as they are, a
carriage return left out, any other byte `<XX>` in hex
(`core/Connector/PrintableBytes.hpp`; the CE-158's printer pane uses the
same rule).

`report --json`: `{"baud", "used", "taken", "fed", "sent", "printer"?}`;
`baud` 0 when not set, `sent` and `printer` the text.

Refusals: `usage: c1600 serial ce158|rs232c feed <file> [hold=<n>] |
capture <file> | link | report`; `The machine has no CE-158.`; `The
machine has no RS-232C port: only the PC-1600 has one.`; `hold= takes a
number of character times.`; `The port has a host link; feed and capture
are refused for it.`; `The file <file> cannot be read.`; for `capture` the
reason the file cannot be written; `This host has no pseudo-terminals: the
port gets no host link.`; through `attach`: `This command needs a run of
calcu; it is not offered through attach.`

### `c1600 call <target> <address> [timeout=<duration>]`

The machine must be paused. `<target>` is a debug target (any case);
`<address>` a number of 16 bits (`&`, `$` or `0x` for hex, else decimal).
The target's processor makes the call from the current state as its own
call instruction does (the return saved, the program counter set to the
address); then the machine runs until the routine has returned (the
debugger's step-out), at most `timeout` of emulated time (default `10s`;
a duration with its unit, `2s`, `500ms`). Past the timeout the machine is
paused.

Reply lines:

```
returned: yes | no, timeout
<register> = 0x<hex>        (one per register of the target)
ticks: <n>
seconds: <s>
```

`--json`: `{"returned", "registers": {"<name>": "0x<hex>"}, "ticks",
"seconds"}`.

Refusals: `usage: c1600 call <target> <address> [timeout=<duration>]`;
`timeout= takes a duration: <why>`; `The address <a> is no address of 16
bits.`; `The machine is not paused (pause first).`; `The machine has no
debug target <target>.`

## Pitfalls

- `key` and `type` do not wait until the machine is idle; `wait` without a
  duration does.
- Headerless machine code needs `address=`; `open` refuses it.
- `serial … feed` and `capture` are refused on a port with a host link.
- The save folder of a run is empty and removed at the end unless
  `--save-folder` names one.
