# Calc-U

Calc-U is a family of emulators for vintage calculators and pocket
computers. This glossary fixes one meaning per term for every document,
skill, comment and visible label in the project.

## Products and machines

**Product**:
One separately released emulator of the family, with its own version,
releases and help site: Calc-U-59, Calc-U-1600.
_Avoid_: app, emulator (for the released whole)

**Family**:
All Calc-U products together, recognisable as one family by their users.
_Avoid_: suite

**Model**:
A real device a product reproduces and the user picks: TI-59, TI-58,
TI-58C; the Sharp models are those of `products/calc-u-1600/models.json`.
_Avoid_: machine variant, variant (for this)

**Model family**:
Models that share their hardware and code: the TI-58/58C/59 in Calc-U-59;
in Calc-U-1600 the PC-1500/1500A/1600 and the **SC61860 models**, named
after their CPU. Of these, the models with a **disk drive port** take the CE-140F,
and the models with **RAM cards** have one or two card slots.

**Model group**:
The models of a product with the same firmware, which differ in memory or
the like: PC-1500/1500A/1500D/1501, PC-1401/1402, PC-1403/1403H, PC-1350/1350J. It has no name; its
label is built from its models ("PC-1500 / 1500A / 1500D / 1501"). ROM variants do not
split it.
In a preset `family: <any member>` names it.
_Avoid_: model family (for this)

**Default model**:
The model that stands for its model group: a setting, else the group's
most powerful model (never a regional version: the PC-1350, not the
PC-1350J). Not the **startup model**.

**Variant**:
A user-selectable revision of a model or device that changes behaviour,
mostly a ROM version: PC-1500 ROM A01/A03/A04, PC-1600 ROM New/Old,
CE-1600P ROM New/Old.
_Avoid_: revision, version (for this)

**Machine**:
One emulated model at run time, as a whole: its chips, its connectors and
whatever is plugged into them. Switching the model builds a new machine.
_Avoid_: emulator, calculator (for the running whole)

**Core**:
A product's emulation of the hardware of its model family (CPUs, chips,
memory), which builds machines. It stays per product.
_Avoid_: engine, emulator

**Machine descriptor**:
The static description of a model and its variants: ROMs needed, tick
rate, display, keys, connectors, places, components and their modelling
depth. A **peripheral descriptor** is the same for a peripheral; a
product's **catalogue** lists all of its descriptors.
_Avoid_: model info, machine info

**Emulated time**:
The time a machine has run, counted by the machine itself and independent
of the host's clock.

**Tick**:
The unit of emulated time of a model: one period of a real clock of that
model, at the rate its machine descriptor gives.
_Avoid_: cycle, step (for the unit across models)

## Hardware

**Connector**:
The physical part a peripheral plugs into, with its form and contacts: the
40-pin connector, the 60-pin connector, the PC-100C printer connector, the
11-pin connector of the PC-1403.
_Avoid_: port, bus, slot (for the physical part)

**Pin-out**:
Which signal is on which contact of a connector, and what it means. One
connector can carry different pin-outs: the 40-pin connector is the
PC-1500 memory slot, PC-1600 Slot 1 or PC-1600 Slot 2.
_Avoid_: interface, port (for this)

**I/O port**:
An input/output address of a CPU, such as port 3CH.

**Serial port**:
An RS-232 connection of a peripheral, such as the CE-158's.

**Host link**, **Serial port file**:
A host link connects a machine's serial port to the user's computer. The
serial port file is the pseudo-terminal under which it appears there,
which any serial program can open.

**Component**:
A modelled part inside a machine: a chip or a functional block such as the
display, the keyboard matrix or the clock.
_Avoid_: device, part (for this)

**Chip family**:
A group of chips of one design that differ in content, such as the
TMC0540 family of Solid State ROMs.

**Chip**:
One concrete part, a member of a chip family or a single design, such as
the TMC0541 (Master Library ROM) or the LH5801.

**Peripheral**:
Emulated hardware outside the machine's main unit that plugs into one of
its connectors: a printer, the CE-158 with its serial port, a floppy
drive, a cassette recorder, a module.
_Avoid_: card, periphery; device (a peripheral of a kind of its own)

**Device**:
A peripheral of Calc-U-1600 written in C++ and compiled to a shared
library, which Calc-U loads while it runs (`docs/formats/device.md`).
_Avoid_: plug-in, extension

**Control**:
A switch or key that is not a key of the machine: a peripheral's, such
as the PC-100C's TRACE, PRINT and ADV, or the machine's own outside its
key matrix, such as the PC-1403's POWER switch or the PC-1261's slide
switch, which has several positions; set with `set-control`
(the machine's own without a peripheral), a preset's own switch with
`switch:`.

**Printer**:
A peripheral that prints or plots: PC-100C, CE-150, CE-1600P, CE-126P.

**Mark**:
One thing a printer put on its paper: a dot, or a pen stroke with its
colour. The **text layer** is the characters of each printed line with
their place on the paper, where the printer knows them.

**Display kind**:
The form of a machine's display output: a **segment display** (positions
of named segments) or a **dot-matrix display** (dots, optionally in
character cells). An **indicator** is a named symbol of either kind
outside its positions or dots, such as a status-line symbol.

**Calc indicator**:
The TI-58/58C/59's C indicator: segments A, F, E, D of the leftmost
display position, driven from the CPU's flags with a brightness of its
own (topic `c59.calc-indicator`).

**Module**:
A peripheral that holds memory (ROM or RAM) and plugs into a module slot.
The two kinds are the solid state ROM module and the memory module.
_Avoid_: card, memory card, software-defined card

**Solid State ROM module**:
A TI-58/59 module holding one ROM of the TMC0540 chip family, such as the
Master Library.
_Avoid_: Solid State Software module, library module

**Library program**:
One of the numbered programs of a Solid State ROM module, selected with
`Pgm`.

**Memory module**:
A Sharp module with RAM or ROM, such as the CE-161, CE-155, CE-1600M or
CE-502B.
_Avoid_: memory card, card, RAM card

**Program module**:
A module that the PC-1500 ROM takes as holding a program: it cannot be
written and starts with a module header. The CE-502B is one; a CE-161
becomes one with its write-protect switch set.
_Avoid_: ROM card

**Battery-backed module**:
A memory module whose module definition says `battery: true`, such as
the CE-161: its RAM keeps its contents, so the product keeps it as a
medium. It is installed in a module slot, not inserted.
_Avoid_: battery card, battery-card save

**Write-protect switch**:
The switch on a memory module that blocks every write to its RAM; on the
CE-161 the manual calls it the "Exclusive Readout Area Set Switch".
_Avoid_: Set Switch, read-only flag

**Module slot**:
A connector of a machine with the pin-out for modules: the TI-59's 8-pin slot,
the PC-1500's memory slot, the PC-1600's Slot 1 and Slot 2, the PC-1360's
and the PC-1475's `slot-1` and `slot-2`, which hold RAM cards.
_Avoid_: card slot, bay

**Module definition**:
The file (`.module.yaml`) that describes one memory module: its memory,
how it is addressed and the hosts it fits.
_Avoid_: card definition, card file

**Place**:
A named position on a machine or peripheral where the user puts a
peripheral or a medium, named by its ID: `slot-1`, `printer`,
`interface`, `disk-drive`, `card-reader`, `floppy`, `cassette-recorder`. Several places
can share one connector.
_Avoid_: bay, slot (for this), port

**Media place**:
A place for a medium: the card reader, a floppy drive, the cassette
recorder of a CE-150, CE-1600P or CE-126P. It is **pass-through** (takes the
medium through and gives it back, as the TI-59 card reader) or
**holding** (keeps it until it is ejected).
_Avoid_: bay, drive (for the general term)

**Place word**:
The word preset steps and the media commands use for a media place: the
eject word of its kind where only one place of the machine holds that
kind (`cassette`, `floppy`), else the place's ID (`card-reader`,
`slot-1`, `floppy-y` for the CE-140F's second drive). A preset step never names `cassette-recorder`.

**Host drive**:
A drive that the emulator backs with a folder on the computer, chosen
with File ▸ Host Drive… (the PC-1600's S3:; the PC-1403's X:, or its Y:
beside a CE-140F; on the PC-1500 the files of `CSAVE` and `CLOAD`, by a
bundled device, the **host drive module**). It has no
real counterpart (the PC-1403 sees a CE-140F).
_Avoid_: mounted directory, virtual drive

**Constant memory**:
The TI-58C's RAM that keeps its contents while the calculator is off.
The **constant memory file** (`ti58c.memory.yaml`) holds it with the
fitted cue card between starts.
_Avoid_: continuous memory, permanent memory

**Partition**:
The TI-58/59's split of its RAM between program steps and data registers.

**Data register**:
One of the TI-58/58C/59's numbered memories for a number, 00–99, that
`STO` and `RCL` reach; the partition says how many there are. Not a CPU
register.

## Code structure

**Library**:
The code and material used by more than one product. It has an internal
structure of its own, which may again contain parts used across that
structure.
_Avoid_: kit, shared layer, common layer (for this)

**App layer**:
The frontend-independent code of one product, used by all of that
product's frontends.
_Avoid_: shared layer, Shared (for this)

**Frontend**:
One GUI implementation of a product: Swift/SwiftUI, Qt6, Web.
_Avoid_: GUI, client (for this), platform

**Frontend interface**:
The interface through which the app layer calls back into a frontend.
_Avoid_: platform (for this)

**Platform**:
An operating system and CPU architecture, or the browser, that a frontend
is built for: macOS arm64, iOS, Windows x86_64, Linux aarch64, …
_Avoid_: target, OS (for this)

**Harness**:
The family's one documented interface for running a product without a
GUI, made for agents: development, test scenarios, ROM tracing. It has
product-specific commands where the hardware differs. It is not a
frontend and not meant for end users.
_Avoid_: CLI, API, headless emulator, agentic runner

**Product word**:
The short word that names a product wherever a developer types or reads
it: `c59`, `c1600`, `c1403`. It is the harness's product command word
(`c59 asm`), the value of `--product` and, for a product with a DAP server,
the prefix of its own requests and the VS Code debug type; with a dot, the prefix of product
topics, commands and requests (`c59.cue-card`). Model names (`ti59`,
`pc1600`) stay for files and machines.
_Avoid_: short form, command word (for the product)

**Capability**:
A generic kind of function that a component or peripheral offers through
the machine, handled the same way for every product: media, real-time
clock, serial port, printer output, …
_Avoid_: extension, feature (for this), device interface

**Generic kind**:
A kind of capability that the library defines and handles the same way
for every product.

**Product kind**:
A kind of capability, topic, command or control entry that one product
defines for a function only it has; the library carries it without
naming it.
_Avoid_: extension, hook

**ROM lookup**:
The library part that finds each ROM image a machine needs among the
ROMs bundled with the product. There is no user-chosen ROM folder.

**Host service**:
Something only a frontend can give an app session: the audio sink, the
clipboard, a file or folder picker, opening a URL.

**Host value**:
A part of the host's local date or time that a preset's `type:` text
names as a placeholder, `{{ year }}`, typed as digits when the step runs.
_Avoid_: variable, macro, template (for this)

## Sessions

**Machine session**:
A machine together with its run loop, pacing and input queue.
_Avoid_: emulator session, session (bare)

**App session**:
One window's state around a machine session: settings, files and media,
the debugger, and the frontend interface.
_Avoid_: session controller, session (bare)

**Listener**:
What talks to an app session from outside: a frontend, the harness, a
test. It is sent the topics, and the replies to its own commands and
requests.
_Avoid_: client, host (for this)

**Topic**:
A named part of what an app session sends to its frontend: a **state
topic** carries its whole state, a **stream topic** what was appended.
_Avoid_: event, callback, change flag

**Control state**:
What the controls around the machine offer right now: models, variants,
places and what fits them, media places, panels, and the controls of the
plugged-in peripherals with their positions.

**Operation**:
Long work an app session runs as one unit, such as loading a preset or a
power cycle. While one runs, the session is **busy**.
_Avoid_: job, task (for the user-visible unit)

**Suspend**, **Continue** (a session):
The frontend stopping its machine while the product is in the
background, and starting it again. Pause and resume are the debugger's
words.

## User interface

**Shell**:
The parts every product's window is put together from: the menu bar,
the control bar, the settings dialog, the About dialog, the notice,
"Loading…", and the area for panels.

**Control bar**:
The bar below the calculator that holds the machine's hardware: the
model, then one picker per module slot and media place.
_Avoid_: toolbar

**Desktop, mobile**:
What a window is (`shell::Traits::mobile`), whatever its platform. Desktop
(Qt, a Web page in a browser tab on a computer) has a menu bar; mobile
(the Swift frontend on iOS, the installed Web app, a browser that asks
for the mobile site) has none, and its control bar keeps only what is
used while the machine runs. A desktop Web page is the full app (the
app page in a browser tab: all a desktop window offers, the paper in its
own window too) or the demo (the component embedded in another page:
nothing that opens windows of its own).
_Avoid_: platform, portrait, landscape (for this: a platform is the OS,
portrait and landscape are layouts)

**More**:
The button at the right edge of every control bar: a menu of every menu's
items, each menu under its heading.

**Faceplate**:
The picture of the calculator with its display and its on-screen keys.

**Hit map**:
What says which area of a faceplate is which key.

**Paper panel**:
The view of a printer's paper inside a frontend.
_Avoid_: printer view, plotter view

## Presets

**Preset**:
A file that sets up a machine: the model, its peripherals and modules,
then program, data and scripted input.
_Avoid_: state file, snapshot, setup file

**Preset format**:
The file format of presets.
_Avoid_: state file format

**Header key**:
A top-level key of a preset that describes the preset or its machine,
wherever it stands; it has a value on its line or, where allowed, a
block.

**Section**:
A top-level key of a preset with a block below it, or, where allowed,
only a value. Sections are carried out in file order.

**Step**:
One item of a step list in a preset (`- verb: value`). Not a program
step.

**Implicit wait**:
The wait of a preset, between two items, until the item before has
finished. Not after the last item.

**Skip wait**:
The preset step `skip-wait:`, which drops the implicit wait after the
item before it, so that the next step acts on a running machine.

**Let it finish**:
The preset step `let-it-finish:`, allowed only as the last item: the
machine runs on until it is idle, then the preset ends.
_Avoid_: wait (for this)

**Reference**:
A mapping that addresses a resource by exactly one of `file:`, `name:`,
`mem:` or `folder:`, with the options its owner allows.

**Startup preset**:
The preset a machine is built from when the product starts or the model is
switched, set per model, in a product with model groups per group: a bundled one, or a file of the user's own chosen with
"Choose…", checked before it is set.
_Avoid_: default preset

**File cache**:
The Web's folder in the browser's kept storage (`<mount>/cache`) that holds
every file the page uploads or picks but a preset it loads once, by its
name, and the startup presets chosen there, so that a preset whose files were uploaded before can be chosen alone.

**Example**:
A preset in a product's `examples/` folder that shows what it can do;
those its bundle file lists are bundled with the product.
_Avoid_: sample, demo

**Bundled preset**:
A preset the bundle file lists: a startup preset or an example.

**Bundle file**:
The file `examples/bundle.yaml` of a product: the presets it bundles,
every file they need, and their order and groups.

**Bundle path**:
A bundled preset's path inside the bundle, written
`examples:<path inside the product's bundled presets>`.

**Preset list**:
The presets a product bundles: its startup presets and its examples,
as its bundle file lists them.
_Avoid_: catalogue (which lists descriptors)

**Project preset**:
The preset a DAP launch configuration names with `project`: its `debug:`
block is the base of the configuration, and the session loads it unless
the configuration names another.

## Running

**Full speed**:
The emulator running a machine as fast as the host allows.
_Avoid_: turbo, fast mode, maximum speed

**Regular speed**:
The emulator running a machine paced to the real device's speed.
_Avoid_: normal speed, real time

**Volume**:
The calculator's own loudness, the setting `[sound] volume` from 0 (off)
to 100 (the sound as the emulated buzzer makes it); the system's volume
applies on top. It scales what is played, never what the harness records.
_Avoid_: gain (for the setting), level

**Slice**:
The stretch of emulated time that the pacer runs in one go. Its length
is part of the pacing profile.
_Avoid_: batch, frame (for this)

**Pacing profile**:
What a product supplies per model for the pacer: the slice length and
whether slice ends are jittered. At full speed every product's machine
runs at regular speed while it waits for the user; an operation never
counts as waiting.

**Lag**:
How far a machine's emulated time is behind the wall clock at regular
speed.

**Fast mode**:
A state of the real TI-59, found by users, in which a program runs faster
than usual; a behaviour of the machine, not of the emulator.
_Avoid_: full speed, turbo (for this)

**Idle**:
Said of a machine that waits for the user and is busy with nothing else,
without a break for a short stretch: at its prompt or key scan, in INPUT,
at a PRINT stop, in a program reading the keyboard; on the TI-59 also a
machine waiting for a magnetic card. Each product says how this is
detected for its models, with the questions behind it (takes keys,
waits); its tables call it settled.

**Finished**:
Said of a machine that is idle and whose program has ended: back at the
prompt or key scan, no program and no called machine code running.

**Key readiness**:
The machine takes an ordinary key now: the ROM or a program reads the
keyboard as input. Watching only for BREAK is not key readiness.
_Avoid_: scan loop (for the general term)

**Reset**:
The emulator restarting a machine with its memory kept. On the TI-58/59
the real calculator cannot do this; on the TI-58C it equals a power cycle;
on the PC-1500/1600 it is the reset button, on the PC-1401/1402/1403/1421
the RESET button with C·CE held.
_Avoid_: soft reset, restart, power cycle (for this)

**Cold boot**:
The emulator starting a machine as after a long battery removal, with all
memory empty, on every model. A preset builds its machine from a cold
boot.
_Avoid_: Reset All, clean reset, Clean, power cycle (for this)

**Power cycle**:
Switching a real device off and on. What survives depends on the model:
the TI-58/59 lose their RAM, the TI-58C keeps its constant memory, the
Sharp models keep all memory.
_Avoid_: reset (for this)

**Reset button**:
The physical button of the PC-1500/1600 that starts the ROM's **reset
routine**; the routine also runs after some power cycles, for example
after a module change. The PC-1600's **ALL RESET** is its deeper form.

**Battery removal**:
Power gone long enough for a real device's RAM to lose its contents.

## Media

**Medium**:
A removable item that holds user data and can be named and saved: a
magnetic card, a floppy disk, a cassette, a battery-backed module, a RAM
card.
Plural: media. A **removable medium** (a magnetic card, a floppy disk,
a cassette) is changed while the machine runs and is inserted by a
preset step; a module is installed before the machine starts, by a
header key, like the other **installed peripherals**.
_Avoid_: removable (alone), item, card

**Kind** (of medium):
What one sort of media place takes: `magnetic-card`, `floppy-disk`,
`battery-backed-module`, `cassette`, `ram-card`. Each kind has its file suffix and
format. `cassette-recording` is a kind that is only written.

**Magnetic card**:
The TI-59's removable magnetic strip that stores a program or data, with
two sides.
_Avoid_: card (bare)

**Side**, **Bank**, **Pass**, **Fresh** (of a magnetic card):
A magnetic card has two sides, 0 and 1; a side holds one bank, a
quarter of the TI-59's memory, numbered 1 to 4. A pass is one run of a
side through the card reader. A card is fresh while neither side has
been written.

**Card file**, **In-file card**:
A card file is a magnetic card saved as a file (`.magnetcard.yaml`). An
in-file card is a magnetic card a preset defines in its header key
`magnetic-cards:` and addresses with `mem:`; only `saveas:` writes it to
a file.

**Cue card**:
The card in the window above the top row of keys that labels the
TI-58/58C/59's user-defined keys for a program. Three kinds exist: the
**stand-alone cue card**, the blank non-magnetic card (all three
models); the **magnetic card** (TI-59 only); and the **module cue card**,
pre-printed for a library program of a Solid State ROM module (all three
models). The machine's **own card** is the stand-alone or magnetic card
fitted; a module cue card is shown above it while its library program
is selected.

**Fit**:
Making a cue card the one shown above the top row of keys. A card is
fitted by a preset's cue card, by a magnetic card that passed through
the reader or is armed, by a TI-58C starting from its constant memory
file, and by selecting a library program of a module. Fitting changes
nothing in the machine.
_Avoid_: insert (for this)

**Arm**:
Making a TI-59 magnetic card ready for the user to feed by hand: the
card is fitted, and the user feeds it by tapping a corner. The machine
doesn't detect the card until it is inserted.

**Floppy disk**:
The Sharp pocket floppy of the PC-1600's CE-1600F and the PC-1403's
CE-140F, one file kind for both, with two **sides**, 0 and 1, used one at
a time.
_Avoid_: disk image, floppy (bare)

**Cassette**:
The medium of the cassette recorder of a CE-150, a CE-1600P or a CE-126P, stored as a
**cassette definition** (`.cassette.yaml`) that names its sound file
(`.wav`). What it holds is a tape, whose sound the recorder plays or
records; the tape counter counts it.
_Avoid_: tape image, WAV (for this), cassette tape (as the name of the file)

**Cassette recording**:
A sound file (`.wav`) the harness records from the cassette recorder with
`tape record <path>`, written each time the motor stops and at
the eject. It is only written, never read.
_Avoid_: tape recording

**RAM card**:
The memory of the SC61860 models with card slots, battery-backed static RAM
of 2, 4, 8, 16, 32 or 64 KB (64 KB on the PC-1475 only) in a module slot, stored as a `.ramcard.yaml` file. Its one property is
its size; the templates are the bundled empty cards, one per size (`RAM card
8 KB`).
_Avoid_: memory card, CE-212M (for the medium)

**Name tag**:
The short name a file carries in its `<kind>-name` key (`card-name`,
`disk-name`, …), shown in pickers and lists and matched by a `name:`
reference.

**Template**:
A medium bundled with a product, which is never written, or one the
user made (a **user template**: a file in the save folder that says it
is one). The magnetic card's one template is the fresh card, which is
always there and has no file.
_Avoid_: bundled card, default

**Insert notice**:
The line a template's file may carry (`insert-notice`), shown as a notice
when the user puts the template into its place; never for an instance,
nor when a preset inserts it.
_Avoid_: insert warning, popup

**Instance**:
A medium whose file is not a template (no `template: true`), wherever
it came from; it saves itself in place after each change.
_Avoid_: copy, saved card

**Name & Save**:
Giving a template a name and saving it as an instance, which from then on
saves itself after each change (**autosave**).
_Avoid_: save as, duplicate

**Insert**:
Putting a medium into its place on a machine; **Eject** takes it out.
_Avoid_: mount, load, attach (for this)

**Save folder**:
The folder where a product keeps its instances and other user files
(the setting `[storage] save-folder`). Calc-U-1600 calls it the **Calc-U
folder** and has a folder in it for each kind of file
(`ProductDecl::folders`).
_Avoid_: battery-card saves, save directory, storage

**Saved media**:
The media in the save folder and its folders, and the list of them
that a Web frontend shows.

**Open** (a file), **File kind**:
To open a file is to hand it to the app session, which finds out what
it is and does what belongs to it. A file kind is one sort of file a
product opens besides presets and media.

## Programs

**Program**:
User instructions stored in a machine's memory. The kinds are the
**keystroke program** (TI-58/59), the **BASIC program** (Sharp) and the
**machine-code program**.
_Avoid_: code, listing (for this)

**Program loader**:
What loading a BASIC or machine-code program, or an assembly source,
means on a product's machines: what a file holds, where it goes, how it is kept and started.
The product gives it; the library builds the program file kinds, the
session's program commands and the preset section `program:` around it.

**Assembly source**:
A machine-code program as text (`.asm`), which the program loader assembles
with the built-in Calc-U-Asm and then loads. Not the assembly of a
keystroke program.

**Program step**:
One memory cell of a keystroke program.
_Avoid_: step (bare), instruction (for this)

**Keystroke program file**:
A TI keystroke program kept in a file of its own (`.keystrokes.yaml`),
which a preset's `program:` names by `file:`.

**Mnemonic**, **Listing**, **Assembly** (of a keystroke program):
A mnemonic is the name of a keycode, which is the name of its key. A
listing is a keystroke program written one line per step, as the
PC-100C's `List` prints it: step number, keycode, mnemonic. An assembly
is one line per instruction, mnemonics with their operands and no
keycodes. The program itself is not called a listing.

**BASIC listing**, **Tokenized BASIC**:
A BASIC program as text; the same as the machine stores it, in a file
with a header.

**Header**, **Headerless**:
The first bytes of a program file that say what it is, how long it is
and where it goes; code in a file without them.

**Program area**, **Program mode**:
The part of memory BASIC keeps the program in (on the PC-1600: S0, S1
or S2); the mode in which typed lines are stored (PRO).

**Plan**, **Starting command**:
The loader's answer to where a machine-code file would go, made before
anything is written; the BASIC command that starts loaded code.

## Input

**Key**:
A key of the emulated machine.
_Avoid_: button (for this)

**Key ID**:
The stable name of a key, listed in the machine descriptor.
_Avoid_: key name, matrix code, key code (for this)

**Host key**:
A key of the computer's keyboard.
_Avoid_: physical key, PC key

**Keyboard map**:
The mapping from host keys to keys, per model.
_Avoid_: key map, host key map

**Typing**:
Feeding text into a machine as a sequence of key presses, as when pasting
text or from a preset.
_Avoid_: keystroke file, input injection

**Typing engine**:
The library part that turns host keys, on-screen key hits and text into
key presses on a machine.
_Avoid_: key sequencer, typer

**Typing profile**:
What a product supplies per model for the typing engine: key sequences
for characters, the minimum hold, the cadence.

**Live input**, **Typed text**, **Press**, **Frame** (of typing):
Live input is what a user does now, with a host key or an on-screen
key. Typed text is a string the typing engine types by itself (a paste,
a `type` step). A press is one key going down and later up. A frame is
1/60 second of emulated time, the unit Calc-U-1600 counts key holds in;
a slice is not called a frame.

## Debugging

**Debugger**:
Stopping, stepping and breakpoints on a running machine, wherever its user
interface sits: in the frontend or in an editor through DAP.

**Debug target**:
What a machine exposes of one CPU for debugging: registers, address
spaces, breakpoints, stepping.

**Run control**:
The library part that pauses, steps and resumes a machine and checks
breakpoints.

**Level**:
What one debugger step means: `cpu` (one instruction) on every machine,
`program` (one program step) where a product declares it.

**Pause**:
The debugger stopping a running machine; **Resume** lets it run on.
Calc-U-59's debug panel labels them FREEZE and RESUME, the one exception.
_Avoid_: freeze, halt, break

**Breakpoint**:
An address of a debug target at which the run control pauses the
machine before the instruction there is carried out.

**Watch**:
A range of cells of an address space; the run control pauses the
machine after an instruction that read or wrote one of them. A watch
of mode **log** does not pause: each hit goes into the **watch log**.

**Watch log**:
The text file of the hits of the log watches, one line each
(`docs/formats/watch-log.md`); kept where traces are kept.
_Avoid_: log (alone, for this), watch trace

**History** (of a debug target):
Its last instructions, each with the registers as they were before
it.

**Trace**:
A recorded per-instruction log of a CPU, saved as a **trace file**.
_Avoid_: log (for this), trace dump

**Trace container**:
The layout every product's trace file shares: a 16-byte file header,
then typed, length-prefixed records (`docs/formats/trace-container.md`).

**Log** (of the session):
What the calculator ran, as lines of the session's topic `log` at the
**log level** off, info or debug: how a preset was carried out, the
elapsed time, Calc-U-59's register writes. Shown in Calc-U-59's RUN LOG tab and in the INSPECTOR of Calc-U-1600 (its
level under Machine ▸ Run Log ▸).
_Avoid_: app log (for this)

**App log**:
How the product ran: its start and end, every failure with its cause,
and at the lower levels what it did for the user, at the **app log
level** error, warn, info or debug (`[app-log] level`). A file in the
platform's place for logs; on the Web the browser's console. Never the
session's log.
_Avoid_: log (alone, for this), console log

**Execution counter**:
The debugger's count, per cell of each debug target (and bank), of
the instructions carried out there and, with marks, of its reads and
writes. The **profile**, the **coverage** and Calc-U-59's heatmap read
it.

**Profile**:
The debugger counting how often each address of each debug target is
carried out while it is on (`profile on|off`); its report lists the
most frequent addresses.

**Coverage**, **Marks**:
The coverage is the debugger counting, while it is on (`coverage
on|off`), every cell an instruction was carried out at and, with marks,
every cell read or written; saved as the **coverage file**
(`docs/formats/coverage.md`). The marks are those read and write counts,
given only by a debug target that reports its accesses.
_Avoid_: code coverage (it counts data cells too)

**Machine state**:
The full state of a machine in an internal form, written by the
harness's `state-save <file>` and continued from with `state-restore
<file>`; refused for another version or machine configuration. It is
neither a preset nor a medium.
_Avoid_: snapshot, state file (a preset is no machine state)

**ASM overlay**:
Hand-assembled TI-59 CPU code that the debugger loads into an extra ROM
area beyond the real ROM and runs there.

**Debug panel**:
The view of a machine's state inside a frontend. The library's debug
panel is labelled INSPECTOR (Qt6 `InspectorPanel`, the Web's
`ShellInspector`); its texts are **views**, which the product's machine
offers (capability `inspector`). Calc-U-1600's
machines have views, Calc-U-59's debug panel is its own.
_Avoid_: inspector, debug view (as general terms)

**View** (of the INSPECTOR), **Character time**:
A view is one of the texts the INSPECTOR, the library's debug panel,
shows; the harness's `inspect` prints it. A character time is the time one character takes on a serial
port at its set speed: ten bits.

**Heatmap**, **Dump** (in Calc-U-59's debug panel):
The heatmap shows how often each part of the ROM was carried out since
the CPU tab came into view (a window of its own on the execution
counter, apart from the profile and the coverage). A dump lists a part of the
machine's memory into the log.

**DAP**, **Server**, **Client**, **DAP session**, **Configuration**, **Thread**:
The Debug Adapter Protocol; the library's part that answers it
(`library/dap/`, for a product that describes itself in a `DapProduct`);
the debugger that connects; the time from a client's `initialize` to
its disconnect; what the client sends with `attach`; DAP's word for a
debug target.

**Build & Load**, **Clean start**:
Putting a freshly built program into the machine from the debugger;
building the machine anew before that.

**Listing** (of an assembler), **Binding**:
The file an assembler writes with addresses, bytes and source lines;
what ties a listing or a table of symbols to a debug target.

## Settings

**Settings**:
A user's preferences for a product, kept in its **settings file**.
_Avoid_: preferences, defaults, config

**Settings window**:
The Settings of a product with pages: a list of **pages**, each with **boxes** of rows; not modal.
_Avoid_: settings dialog (the one-column dialog of a product without pages)

**Startup model**:
The model a product starts with: a fixed model or the last used one.
_Avoid_: default model (that of a model group)

## Help and website

**Help**, **Shared part**, **Product part**, **Help asset**, **Help tool**:
The help of a product is its user guide. A chapter has a shared part,
written once for the family with nothing of one product, a product
part, or both. The help asset is the file `<Product>-help.zip` a
release carries; the help tool builds and checks it.

**Site folder**, **Pin** (of the site), **Preview**:
A product's site folder is its part of calc-u.org: `/59/` or `/1600/`.
A pin is the site's record of one release file by its address, version
and sha256, or, for the examples, of the release's tag. A preview is a
build of a coming release shown next to the released one.

## Repositories and releases

**Source repository**:
The repository that holds the source of every product and publishes their
releases: tinue/Calc-U.
_Avoid_: monorepo

**Release**:
One published version of one product, with its assets.

**Release tag**:
The tag of one release, with the product as prefix, such as
`calc-u-59-v3.0.0`.
_Avoid_: version tag (for this)

**Research repository**:
A repository of hardware and firmware research, such as `TI-59-Ref`,
`PC-1600-Ref` or `PC-1403-Ref`.

**ROM repository**:
A repository that holds ROM dumps, from which a product fetches them at
build time.
