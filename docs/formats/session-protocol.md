# The session protocol

The messages between an app session and its listeners: the frontends,
the harness, and a translating host (the Swift bridge, the Web worker).
It says which kinds of message there are, in which order they come, and
for each library area the topics, commands and requests with the shapes
of their arguments and values.

Terms follow `docs/GLOSSARY.md`. The session is in `library/sessions/`:
`Messages.hpp` (the messages), `AppSession.cpp` (the order),
`LibraryTopics.hpp` (its own names), `HostServices.hpp`. Each area
defines its names in the file the tables name.

Product topics, commands and requests carry the product's prefix and are
not listed here: `c59.*` in `products/calc-u-59/docs/developer/Debug-API.md`,
`c1600.*` in `products/calc-u-1600/docs/developer/App-Layer.md`. Neither
are those of the DAP server (`dap`, `dap-disconnect`, `dap-port`:
[DAP.md](../DAP.md#hosting)) and of the Web worker (`web.start`,
`web.storage`, `web.shell`: [web-embed.md](web-embed.md)).

## 1. Values

Arguments of commands and requests, and what a translating host makes of
a payload, are values (`sessions/Value.hpp`): null, boolean, integer
(64 bits), real, string, bytes, array, object. Objects keep their members
in the order given; the shapes below give them in that order. In a text
form (logs, the harness) bytes are a string `0x` followed by hex pairs.

In the tables, `{a, b?}` is an object with the member `a` and the
optional member `b`; `x | y` is one of two shapes; "—" is no value.

A payload has a **kind** (`display`, `busy`, …; a product's with its
prefix) and a value. A state is sent again only when it is not equal to
the last one sent.

## 2. Messages

| Kind | Fields | To |
|---|---|---|
| State | `topic`, `state` (a payload) | every listener |
| Stream | `topic`, `reset` (the stream started over first), `appended` (payloads in order) | every listener |
| Reply | `call`, `done`, `reason` (when refused), `result` (a payload, or none) | only the listener that sent the command or request |
| Ask | `ask` (its call ID), `service`, `args` | only the first listener that offers the service |
| Sound start | `sampleRate` | the audio sink, or a recorder |
| Sound samples | `mono` (16-bit samples) | the audio sink, or a recorder |
| Sound stop | — | the audio sink |

A listener sends **commands** (`{name, args}`) and **requests**
(`{name, args}`), each with one reply, and **answers** to an ask
(`{given, result, reason}`).

- Call IDs are per session and increasing; commands, requests and asks
  share them.
- A command is carried out at once. Its reply says done, with a result
  where the command gives one, or refused with one English sentence; a
  refused command changes nothing. A command that starts an operation
  replies when the operation ends; one that defers (`key`, `type`,
  `pause`, `step`) replies later, once, and the session is not busy
  meanwhile.
- A request reads and changes nothing; its reply comes in the same flush.
- An unknown name: `Unknown command: <name>.`, `Unknown request: <name>.`

### 2.1 One flush

A flush happens at the end of each host call, each command, each request
and each answer. Its order:

1. the parts' last updates of their topics, and `busy`;
2. sound messages of that host call, and a sound stop when the machine
   changed;
3. the state topics that changed, in the order they were declared;
4. the stream topics with something appended or a reset, in that order;
5. the replies;
6. the asks.

A listener therefore has the new state when the reply arrives. The
declared order is `display`, `busy`, `notices`, `log`, `log-level`, then the topics of
each part in the order of the parts.

### 2.2 A new listener

When a listener starts to listen, what is pending goes first to the
listeners there are. The new one is then sent, at once:

1. the last sent state of every state topic that has one, once;
2. for each stream topic kept since its last reset, one stream message
   with `reset` and everything since that reset. A stream without
   history (`notices`, `paper-copies`) sends nothing.

A listener states the host services it offers when it starts to listen,
and whether it takes the clipboard from a preset step (`clipboardInSteps`,
a write without the user's gesture): Qt and iOS do, the Web never does,
since its browsers write the clipboard only in a gesture.
Every message goes to the sink on the session's thread; whether the sink
acts at once or queues is the sink's. After the session is closed no
message goes out.

## 3. Host services and sound

`sessions/HostServices.hpp`. A service is asked of the first listener
that offers it, with one ask and one answer. When no listener offers it,
nothing is asked.

| Name | Asked by the library with | Answer |
|---|---|---|
| `audio-sink` | (not asked: the listener gets the sound) | — |
| `clipboard-text` | — | — |
| `clipboard-image` | `paper.copy`, `paper.cut {copy: true}`, and the steps `copy-paper` and `cut-paper` where the listener takes it from a step: `{bytes (PNG), text?, name, dotsPerInch}` | `{textOnly?}` |
| `file-picker` | `media.import` without paths: `{accept (suffixes, comma-separated), multiple: true}` | an array of paths |
| `folder-picker` | — | — |
| `keep-file` | `media.export`: `{name, bytes, mediaType}` per file; a trace kept in memory: `{name, bytes, mediaType, kind: "trace"}`; a watch log: `{name, bytes, mediaType: "text/plain", kind: "watch-log"}`; a coverage file: `{name, bytes, mediaType: "text/plain", kind: "coverage"}`; `screenshot` without a folder: `{name, bytes}` | — |
| `open-url` | (answered by the frontends for their own use) | — |
| `haptics` | — | — |

**Sound.**

| Listener | Gets |
|---|---|
| A recorder (states that it records sound) | every sample at every speed; a sound start before the first samples of each machine |
| The audio sink (the first listener that offers `audio-sink` and is no recorder) | the sound of regular speed outside an operation only, scaled by the calculator's volume |

The audio sink is opened (sound start, then 40 ms of silence) at the
first sound that is not silence, and closed (sound stop) after 30 seconds
of silence or when the machine changes. A sample of magnitude 8 or less is
silence.

The volume is the setting `[sound] volume`, 0 to 100, which the settings
part hands to the session when it is attached and at each
`set-setting` of it (`SessionContext::setSoundVolume`); each sample the
sink gets is the machine's multiplied by (volume / 100)², so 50 is a
quarter of the amplitude and 0 is silence (`sessions/SoundVolume.hpp`). A
product without the setting plays at 100. Recorders get the sound as
made.

## 4. Sessions

`sessions/LibraryTopics.hpp`, `sessions/AppSession.cpp`.

| Name | Shape | Arguments | Value |
|---|---|---|---|
| `display` | state | — | `{on, frame, indicators: [{name, on, brightness}], parts: [{name, on}]}`; `parts`: the parts switched on and off on their own (empty: the display is switched as a whole); `frame`: `{kind: "segments", positions: [{lit: [bool], brightness, segmentBrightness: [..]}]}` or `{kind: "dots", width, height, dots (bytes, row-major, 0 or 1: lit at the reading, what a text reader reads), brightness: [real]}` (`brightness` empty: a dot that is 1 at full strength; else per dot, 0 to 1, what a painter draws: a dot lit only for moments is 0 at most readings and still faint; an indicator's `on` and `brightness` are the same pair); a brightness is a real (0 to 1) or null: the duty the core measures since its last reading; for a display whose descriptor gives a glass response (the PC-1403) the session publishes it through the glass instead: per dot and indicator a level that follows the duty, `level += (duty − level)·(1 − e^(−dt/τ))`, dt the emulated time since the last published frame, τ the display's τ_on while the duty is above the level and its τ_off below, given as level^exponent and rounded to 1/256; the first frame of a machine starts at the duty |
| `busy` | state | — | `{operationRuns, speed: "regular" \| "full"}` |
| `notices` | stream, no history | — | `{sentence}`: one English sentence for the user |
| `log` | stream, since reset | — | `{text}` |
| `log-level` | state | — | `{level: "off" \| "info" \| "debug"}` |
| `suspend` | command | — | — |
| `continue` | command | — | — |
| `speed` | command | `{full}` | — |
| `key-down`, `key-up` | command | `{key}` (a key ID) | — |
| `log-level` | command | `{level}`: `off`, `info` or `debug` | — |
| `start` | command | `{model?, preset?}` | — (§14) |
| `ticks` | request | — | `{ticks, seconds}` (seconds a real) |
| `capabilities` | request | — | `{capabilities: [{kind, id, owner}], plugged: {byPlace: [plug], byConnector: [{owner, connector, plugged: [plug]}]}, places: [..]}`; `owner` is `{component}` or `{peripheral, place}`; a plug is `{place, peripheral, variant}`; a place is an array of its steps |
| `topics` | request | — | `{topics: [{name, stream}]}`, every declared topic in declared order |

- `suspend` tells the parts (a part writes what it must keep), then the
  session's host calls do nothing until `continue`. Both are done when
  already so.
- `speed` sets the speed outside an operation; while an operation runs it
  is done and changes nothing.
- `log-level` sets what `log` tells; it starts at `off`. The log says what
  the calculator ran. At `off` it holds what a step gives on purpose
  (`elapsed-time: report`), the library's and the products' events of the
  run (why a preset stopped, a trace ended by a new machine, a medium
  armed and never fed); `info` adds how a preset is carried out (the
  machine and its peripherals, each item as it is done, its end);
  `debug` adds a product's own detail (Calc-U-59: each write to the
  registers and the memory). Another level: `The log level is off, info or debug.`
- The app log (how the app ran: a failure with its cause, what was saved
  or opened) is not a topic. The host hands its sink to the session
  (`AppSessionSetup::appLog`), the parts write to it directly
  (`SessionContext::appLog()`), and the sink writes the lines at its level
  (`[app-log] level`) where the platform keeps logs: a file, standard
  error in the harness, or, from the Web worker, a message
  `{kind: "app-log", level, text}` to the page, which writes the
  browser's console. The session writes an error for a command, a
  request, an operation or a host's answer that throws (`The command
  <name> threw: <what>`, `The operation of the command <name> threw:
  <what>`), and a warn for an operation that fails (`The operation of
  the command <name> failed: <reason>`); the parts write theirs (a
  medium saved, imported or deleted at info; a file left out, a write
  that failed, with the system's reason, at warn).
- `key-down` and `key-up` call the machine at the current tick; an
  unknown key: `Unknown key: <key>.`; arguments without `key`: `The key
  command needs key: <key ID>.`

**Fixed sentences** of the session:

| Sentence | When |
|---|---|
| `Another operation is running.` | a command that starts an operation while one runs |
| `Stopped.` | the reply of an operation that a later command stopped (`model`, `reset`, `cold-boot`) |
| `No machine is running.` | a command or request that needs a machine, without one |
| `The operation failed.` | an operation that failed without a reason; its reason is also a notice |
| `The operation did not finish.` | a session hosted in virtual time whose operation did not end in one go |
| `The command failed.` | a command whose handler failed without a reason |
| `The speed command needs full: true or false.` | `speed` without `full` |
| `The log level is off, info or debug.` | `log-level` with another level |

## 5. Control state

`control/ControlState.hpp`, `control/ControlState.cpp`.

| Name | Shape | Value |
|---|---|---|
| `control-state` | state | the object below |

Its members, in this order:

| Key | Value |
|---|---|
| `models` | `[{id, group?, default?, available, reason?}]`: the models that can run; first those in a model group (`group`, its name; `default`: whether the model is the group's default model), group by group and in a group by number, then the others in catalogue order |
| `model` | the running model's ID |
| `variants` | `[{id, available, reason?}]`: the running model's that can run |
| `variant` | its variant's ID, or null |
| `places` | `[{place, connector, pinOut, available, reason?, empty: {available, reason?}, fitting: [choice]}]`; a choice is `{id, name, plugged, variant?, variants: [{id, available, reason?}], available, reason?}` |
| `mediaPlaces` | `[{id, owner?: {place, peripheral}, kind, passage: "holding" \| "pass-through", sides: [..], insert: {available, reason?}}]` |
| `panels` | `[{kind, owner?: {place, peripheral}, connected?}]`; `paper` is the one panel kind the library knows; its owner is the printer plugged in (`connected: true`), else the one plugged in last while the model has a place it fits (`connected: false`: its paper stays shown, its name dimmed), else none |
| `controls` | `[{place, peripheral, id, form: "key" \| "switch" \| "slide", on, label, shortLabel, positions?, position?}]` |
| `machineControls` | `[{id, form: "key" \| "switch" \| "slide", on, label, shortLabel, positions?, position?}]` |
| `actions` | `[{command, available, reason?}]`, in the order `reset`, `cold-boot`, `load-preset`, `open` |
| `product` | `{<prefixed name>: value, …}`: the product's own entries, unread by the library |

- The lists hold only what can run in the session: a model whose ROM
  files are good and that the host draws (a GUI: one with a faceplate;
  the harness: every model), a variant and a peripheral (and a
  peripheral's variant) whose ROM files are good. A peripheral is listed
  when the variant an attach uses can run. What cannot run is left out,
  not shown unavailable, but for a model of a group whose ROM files are
  missing: it is listed with `available: false`; what is in force (the running model and
  variant, a plugged-in peripheral and its variant) is always listed.
- `reason` is present only where `available` is false: one English
  sentence, the first that applies.
- A place is written as its path with `/` between the steps (`a/jack`).
- A choice's `variant`: the one that runs when it is plugged in, else the
  one an attach uses. Its `available`: not plugged in, its attach (a
  replace when the place is full); plugged in, its detach.
- `controls` lists every control of every plugged-in peripheral, in the
  order of the place walk and each owner's in its descriptor's order;
  `on` is a key down or a switch on. `label` is what every GUI writes on
  the control, `shortLabel` what it writes in a compact row (the paper
  panel's below the chrome's `paperRowCompactWidth`, `shell::paperRowCompact`);
  both are the peripheral descriptor's, filled in: `label` is the ID where
  none is declared, `shortLabel` the label where none is declared.
- A control of the form `slide` is a switch of several positions:
  `positions` names them in their order (`["off", "run", "pro", "rsv"]`),
  `position` is the one it is at. The other forms have neither.
- `machineControls` lists the machine's own controls, those outside its
  keys (the PC-1403's POWER switch, `power`; `on` is ON), as `controls`
  lists a peripheral's: its descriptor's `controls`, with their positions
  now. The PC-1261's slide switch is the slide `slide`, and `power` is its
  position OFF as a switch. Empty for a machine without any. A faceplate that draws one is a
  `switches` entry of the product's faceplate map.

## 6. Typing

`typing/TypingTopics.hpp`, `typing/HostKey.hpp`, `typing/TypingPart.cpp`.

| Name | Shape | Arguments | Value |
|---|---|---|---|
| `host-key-down` | command | `{physical, named, produced, carried, shift, control, alt, command, meta, mac-host, auto-repeat}` | — |
| `host-key-up` | command | `{physical}` | — |
| `host-text` | command | `{text}` | — |
| `screen-key-down` | command | `{key, pointer}` | — |
| `screen-key-up` | command | `{key, pointer}` | — |
| `screen-key-shifted` | command | `{key}` | — |
| `wheel` | command | `{steps}` | — |
| `focus-lost` | command | — | — |
| `paste` | command | `{text}` | — |
| `key` | command, deferred | `{names: [..], hold?}` or `{names: "<names parted by spaces>", hold?}` | — |
| `type` | command, deferred | `{text}` | — |
| `held-keys` | state | — | `{live: [key IDs]}`: the keys live input holds down |
| `typing` | request | — | `{idle, waiting}` |

- `host-key-down`: `physical` is the host's own identity of the key, which
  pairs a key-down with its key-up; `named` is one of `escape`,
  `backspace`, `return`, `enter`, `tab`, `delete`, `up`, `down`, `left`,
  `right`, `f1` to `f6`, `scroll-lock`, `insert`, `home`, `end`,
  `page-up`, `page-down`, or empty; `produced` and `carried` are code
  points (0 for none).
- `host-key-down`, `host-text`, `paste`, `screen-key-down`,
  `screen-key-shifted` and `wheel` are dropped (done, nothing typed) while
  an operation runs.
- `screen-key-shifted` types a key's second function (SHIFT or 2nd, then
  the key); a key without one types nothing. Refused: `Unknown key: <name>.`
- `wheel` presses the key the product's map gives the host's Up (`steps`
  positive) or Down (negative), once per step; a step that comes while a
  press waits is dropped, and a model without such a key types nothing.
- `key` and `type` reply when their last key is up. `key` takes key IDs or
  other spellings; `hold` (a real, seconds of emulated time) holds each
  key exactly that long; refused: `The key command needs one or more key IDs.`,
  `Unknown key: <name>.` `type` exists only in a product that types text;
  refused: `Unknown command: type.` (a model without text typing), `This
  model types no text.`, `No key types the character "<c>".`

## 7. Presets

`presets/PresetsPart.hpp`, `presets/PresetsPart.cpp`.

| Name | Shape | Arguments | Value |
|---|---|---|---|
| `load-preset` | command, operation | `{ref, upload?, buildOnly?}` or `{content, name?, buildOnly?}` | — |
| `run-step` | command | `{verb, value}` | — or `{text}` |
| `wait-idle` | command, operation | — | — |
| `wait-finished` | command, operation | — | — |
| `idle-state` | request | — | `{takesKeys, waits, ended, busy: [..]}` |
| `check-preset` | request | `{ref, upload?}` or `{content, name?}` | `{ok: true}` |
| `preset-list` | request | — | `{entries: [{bundlePath, models: [..], name, description, kind: "startup" \| "example", group, files: [..], shownFor: [..]}], cacheFolder}` (`cacheFolder`: the Web's file cache, else empty) |

- `ref` is a path, or `examples:<path>` for a bundled preset. `content` is
  the preset's text; `name` names it in sentences (else `the preset`).
  `upload`: `ref` is a file chosen together with the files it names (the
  Web), which has no folder of its own.
- `load-preset` reads and checks the whole file first: a read error is
  the refusal and a notice. Its operation builds and carries out the
  preset; with `buildOnly` it only builds. At its end the speed is
  regular.
- `run-step` carries out one step on the running machine. `value` is the
  step's value as text: raw for a raw step, else read as a scalar, flow
  mapping or flow sequence. A step that needs no running machine and is
  over when it took effect is done at once, with `{text}` where it gives
  a line (`elapsed-time report`); the others are an operation. Refused
  while an operation runs, without a machine, or `The machine is paused.`
- `wait-idle` waits until the machine is idle (settled: it waits for the
  user and nothing is busy, for the product's stretch), `wait-finished`
  until its program has ended too, each at most one hour of emulated time;
  on a paused machine: `The machine is paused.`
- `check-preset` reads and checks the whole file, one with `family:` for
  the running model, or for a model of its family while another family
  runs.
- `idle-state` gives the product's answers now: the machine takes keys,
  it waits, it waits and the program has ended, and what is busy (names,
  empty: nothing).
- `shownFor`: the models whose File ▸ Examples has the example (its
  group's `family`, `bundle.md` §2.1); empty: every model.
- `preset-list` without bundled presets: `This product bundles no presets
  of format 2 yet.`; an entry that cannot be read is left out and its
  sentence goes to the app log (warn).

## 8. Peripherals

`peripherals/PeripheralsPart.hpp`.

| Name | Shape | Arguments | Value |
|---|---|---|---|
| `set-control` | command | `{peripheral?, place?, control, on}`, `{peripheral?, place?, control, position}` | — |

The peripheral and control are matched in any case. A switch is set; a
control of the form key is pressed (`on: true`) or let up. A slide takes
`position`: one of its positions, or `step`, one position on from where it
is, turning at its ends, as a click on the faceplate's moves it; a switch
takes `on`, `off` and `step` too. Without a
peripheral (absent or empty) the control is one of the machine's own
(`machineControls`). Refused: `No <peripheral> is plugged in.`, `The
<peripheral> has no controls.`, `The <peripheral> has no control
<control>.`, without a peripheral `The <model> has no control <control>.`;
`The control <control> of the <owner> has no position <position>.`, and
for a slide without one `The control <control> of the <owner> takes a
position: <position>, ….`

## 9. Media

`media/MediaTopics.hpp`, `media/MediaPart.cpp`.

| Name | Shape | Arguments | Value |
|---|---|---|---|
| `media` | state | — | `{kinds: [kind], places: [place]}` |
| `media-activity` | state | — | `{active: [place]}` |
| `tape-counter` | state | — | `{tapeMode, tapeSeconds, tapeLength, tapeFile, tapeEmpty, tapeCounter, tapeTip}` |
| `media.refresh` | command | — | — |
| `media.choose` | command | `{place, entry}` | — |
| `media.eject` | command | `{place}` | — |
| `media.turn` | command | `{place}` | — |
| `media.arm` | command | `{place, entry}` | — |
| `media.feed` | command | `{place, side}` | — |
| `media.name-and-save` | command | `{place, name, protect?, confirmed?}` | — |
| `media.start-new` | command | `{place, template, name, confirmed?}` | — |
| `media.open-file` | command | `{name, place?, path?, bytes?, upload?, confirmed?}` | — |
| `media.import` | command | `{paths?}` | — |
| `media.export` | command | `{kind, name}` | — |
| `media.delete` | command | `{kind, name, confirmed?}` | — |

- `media-activity`: the places (their words, in place order) whose drive
  works now (`MediaPlace::active`): a floppy drive's lamp, a cassette's
  motor. Apart from `media`, so a lamp's blink sends nothing else.
- `tape-counter` (`media/Cassette.hpp`), where the product has the kind
  `cassette`: the cassette's counter. `tapeMode` is `play`, `record` or
  `""` (no cassette); `tapeSeconds` the position, `tapeLength` the length
  (while recording: recorded so far), whole seconds; `tapeFile` the name
  of the tape in; `tapeCounter` the text every GUI shows (`0:00` without
  a cassette, `▶ m:ss` playing, `● m:ss` recording), `tapeTip` its
  tooltip. Sent at most once a second while the tape runs.
- A kind: `{kind, label, suffix, templates: [item], instances: [item]}`;
  an item: `{name, description, fileName, origin, template, inPlace?}`; `origin` is `bundled`, `implicit`, `saved` or `opened`.
- A place: `{place, kind, slot, passThrough, sides: [..], holds?, passing?,
  waits, nameAndSave, askWriteProtect, picker: [entry]}`. `place` is the
  place word. `holds`: `{name, template, unsaved, writeProtected, side?}`.
  `passing`: the side passing through now. `waits`: the machine waits for
  a medium now.
- A picker entry: `{group, id, label, short, canChoose, chosen, tooltip?, hint?}`;
  `group` is `empty`, `bundled-template`, `user-template`, `instance`,
  `module` or `held`; `id` is what `media.choose` and `media.arm` take back;
  `chosen` marks the one entry of what the place holds (the `empty` entry
  while it holds nothing); a medium held that no other entry lists (a file
  opened from where it lies, a tape started under a name before its first
  write) comes last as a `held` entry, never `canChoose`;
  `short` is what a picker shows of the chosen entry where room is short:
  a `module` entry's module ID (`ML`), `—` for `empty`, else `label`.
- `media.eject` is `media.choose` with the empty entry. `media.import`
  without `paths` asks the `file-picker`; refused when nobody offers one
  (`No file picker is offered.`). `media.export` asks `keep-file`, the
  medium's file first; refused when nobody keeps a file (`Nobody keeps a
  file here.`).

**Questions.** A refusal whose reason starts with `asks: ` is a question,
not a refusal: the frontend asks the user the rest of the sentence and, on
yes, sends the same command again with `confirmed: true`. It comes from
`media.name-and-save`, `media.start-new`, `media.open-file`,
`media.delete` and `open` (a medium of that name exists already; a
delete).

## 10. Paper

`paper/PaperTopics.hpp`, `paper/PaperPart.cpp`.

| Name | Shape | Arguments | Value |
|---|---|---|---|
| `papers` | state | — | `[{printer, owner, description}]`, the product's printers in declared order |
| `paper <owner>` | stream, since reset | — | `{continuesStroke, marks: [..], lines: [{text, x, y}], reach: [from, to]}`; a reset says the paper was emptied |
| `paper-copies` | stream, no history | — | `{owner, outcome: "copied" \| "text-only" \| "failed", reason, text}` (text: what the paper panel shows, "Copied to clipboard" or "Copy failed") |
| `paper.copy` | command | `{owner?}` | — |
| `paper.cut` | command | `{owner?, copy}` | — |
| `paper.text` | request | `{owner?}` | `{lines: [..]}` |
| `paper.marks` | request | `{owner?}` | `{lines: [..]}` |
| `paper.picture` | request | `{owner?}` | `{bytes (PNG), dotsPerInch, width, height}` |

- `owner` is the owner's name in any case; without it, the printer that is
  plugged in.
- `description`: `{unit: [numerator, denominator], width, printableLeft,
  printableWidth, form: "dots" \| "pen-strokes", dotDiameter,
  darknessGreys: [..], strokeWidth, pictureDotsPerInch, textLayer}`.
  Coordinates are integers in ten-thousandths of the printer's unit.
- `marks` in the order made: a run of dots is one flat array `[x, y,
  darkness, …]`; a stroke is `{colour: "#rrggbb", path: [x, y, …]}`.
- `paper.copy` asks `clipboard-image`; its outcome comes on `paper-copies`.
  A failed copy is an app log line at warn with the reason (`Copy of the
  <owner>'s paper failed: <reason>`), the text alone one at info.
  `paper.cut` with `copy: true` copies, then cuts whatever the answer;
  with `copy: false` it only cuts, also an empty paper.
- Sentences: `No printer is plugged in.`, `The paper is empty.`, `No
  frontend offers the clipboard.`, `The <owner> has no text layer.`,
  `Unknown printer: <name>. Printers: <owners>.`

## 11. Debugger

`debugger/RunState.hpp`, `debugger/DebuggerPart.cpp`,
`debugger/TraceSession.cpp`, `debugger/WatchLog.cpp`.

| Name | Shape | Arguments | Value |
|---|---|---|---|
| `run-state` | state | — | `{paused, owner, reason, target, hits: [{id, setter}], armed, pauseAtStart}` |
| `trace` | state | — | `{running, file}` |
| `pause` | command, may defer | `{level?}` | the run state |
| `resume` | command | — | the run state |
| `step` | command, may defer | `{level?, count?, target?, kind?: "in" \| "over" \| "out"}` | the run state |
| `pause-on-start` | command | `{level}` or `{level: "off"}` or `{off: true}` | — |
| `pause-at-start` | command | — | — |
| `break` | command | `{setter?, target, address, qualifier?: {<field>: value}}` | `{id}` |
| `break-off` | command | `{setter?, id?}` | — |
| `watch` | command | `{setter?, target, space, address, count, access: "read" \| "write" \| "both", mode?: "stop" \| "log"}` | `{id}` |
| `watch-off` | command | `{setter?, id?}` | — |
| `set-register` | command | `{target, register, value}` | — |
| `poke` | command | `{target, space, address, values: [..], bank?, vbank?}` | — |
| `trace` | command | `{file}` or `{button: true}` or `{off: true}` | — |
| `watch-log` | command | `{file}` or `{off: true}` | — |
| `profile` | command | `{on}` | — |
| `coverage` | command | `{on: true, marks?}` or `{on: false}` | — |
| `coverage-save` | command | `{file}` | — |
| `symbols` | command | `{file, target?, bytes?}` | `{count}` |
| `asm` | command | `{text}` | `{lines: [..], block}` |
| `targets` | request | — | `{targets: [{name, registers: [{name, bits, writable}], spaces: [{name, cellBits, size, writtenView, banked: [{first, count, banks, vbanks, firstBank, named: [{name, bank, vbank}]}]}], codeSpace, offers: {watches, stepOverOut, decode, accessMarks, history, qualifier: [{name, values, now}]}}]}` |
| `registers` | request | `{target?}` | `{target, registers: [{name, bits, value}]}` |
| `peek` | request | `{target, space, address, count?, bank?, vbank?}` | `{target, space, cellBits, cells: [{address, value} \| {address, unreadable: true} \| {address, none: true}]}` |
| `history` | request | `{target?, count?}` | `{target, registers: [names], entries: [{address, registers: [..], text?, symbol?}]}` |
| `disassemble` | request | `{target, address, count?}` | `{target, instructions: [{address, text, cells, symbol?}]}` |
| `breakpoints` | request | `{setter?}` | `{entries: [{id, setter, target, address, qualifier: [..]}]}` |
| `watches` | request | `{setter?}` | `{entries: [{id, setter, target, space (index), address, count, access, mode}]}` |
| `profile-report` | request | `{count?}` | `{entries: [{target, address, count, bank?, bankName?, vbank?, symbol?}], distinct}`: `bankName` the window's name of the bank and vertical bank (`3a`), else `vbank` where the target gives one |
| `inspector-menu` | request | — | `{entries: [{name, title, group: "pill" \| "memory" \| "dump", enabled}]}` |
| `inspector-view` | request | `{view}` | `{view, lines: [..]}` |
| `inspector-text` | stream, no history | — | `{lines: [..], clear}` |

- **Run state.** `owner` is the level that paused (null while running);
  `reason` is `pause`, `step`, `breakpoint`, `watch`, `pause-on-start` or
  `entry`; `target` the current debug target; `hits` the breakpoints or
  watches that stopped it; `armed` the level of a pause-on-start.
- **Pause and step.** `level` defaults to `cpu`, in any case; `count` to
  1, from 1 to 100000. A pause or step that does not land at once defers
  its reply until it lands. A step is refused on a machine that is not
  paused (`The machine is not paused.`); `over` and `out` where the target
  offers no stepping over and out.
- **Setters.** A breakpoint or watch belongs to its setter (`harness`
  without one; `dap`). `break-off` and `watch-off` take the setter's own
  only, all of them without `id`. `breakpoints` and `watches` list all
  setters' without `setter`.
- **Numbers and names.** An address, value, count or bank is an integer,
  or a string in decimal or hex (`0x`, `$`, `&`). An address may be a
  name loaded by `symbols` for that target. `symbols` reads `bytes`, else
  the file.
- **Output files.** The trace, the watch log and the coverage file are
  the debugger's output files, each `<what>` named here as the trace, the
  watch log, the coverage. A name has no folder (no `/` or `\`); the file
  goes into the trace folder, replacing a file of that name. Without a
  trace folder it is kept in memory where a listener offers `keep-file`
  (kind `trace`, `watch-log` or `coverage`) and handed over when it ends;
  otherwise `There is no folder for traces.` (`watch logs.`, `coverage
  files.`). Each keeps the size limit (`[trace] max-file-size-mb`, 50 MB
  when it is 0 or less). One that reaches it ends with the notice `The
  <what> <name> reached the size limit of <n> MB and ended.`; one that a
  new machine ends logs `The <what> <name> ended: a new machine was
  built.` Failed writes, and a file the listener does not keep, are app
  log lines at warn, with the system's reason.
- **Traces.** `{button: true}` uses the product's name for a trace
  started by a button. One trace at a time: a new one ends the running
  one. A trace ends at the size limit or at a new machine.
- **Watch modes.** A watch of mode `stop` (the default) pauses the
  machine after the instruction that hit it (reason `watch`). One of mode
  `log` never pauses: each hit is a line of the watch log
  ([watch-log.md](watch-log.md)), with the value, the instruction's
  address, bank and starting cycle, and the run goes on. A
  hit while no watch log runs is lost. As every watch, a log watch sees
  nothing while an operation runs.
- **The watch log.** `watch-log {file}` starts it, one at a time (a new
  one ends the running one). It ends with `{off: true}`, at the size
  limit or at a new machine.
- **Bank numbers.** A bank window's banks are `firstBank` to `firstBank +
  banks - 1`, the product's own numbers (the PC-1403H's 08 to 0B, its
  latch values); a `bank` of `peek` and `poke` is one of them. A
  window's `named` banks are one bank number that is two or more memories
  (the PC-1600's page B bank 3: `3a`, `3b`): such a bank is given by its
  name (text, any case), which stands for its `bank` and `vbank` (no
  `vbank` beside it), and its number alone is refused with the names. A
  `break` qualifier that can never hold at its address (the target's
  `qualifierRefused`: a plain `3` on the PC-1600's page B) is refused with
  the target's reason.
- `profile {on: true}` starts counting; `profile-report` gives the
  `count` (default 20) most frequent addresses. An address is counted per
  bank: an entry has `bank`, the bank switched in there when it ran, where
  the target says (none outside a bank window). `distinct` counts these
  entries.
- **Coverage.** `coverage {on: true}` counts every instruction carried
  out by its cell; with `marks: true` also every read and write of a cell
  on the targets that offer `accessMarks` (refused with `No debug target
  of the machine reports its accesses for marks.` where none does).
  `coverage-save {file}` writes what is counted as the coverage file
  ([coverage.md](coverage.md)), handed over at once where it is kept in
  memory, refused when larger than the size limit;
  `coverage-save takes a file name without a folder.`
- **`asm`** takes the line after the word `asm` (`text`) and carries it
  out as the Debug Console does ([DAP.md](../DAP.md#debug-console-commands)),
  on the bus owner's CPU and with the names `symbols` loaded; `lines` is
  what the console would show, `block` true while a block runs.
- **The profile and the coverage share one counter.** The first of them
  turned on clears it and starts counting; the second turned on joins it
  and keeps what is counted; counting goes on while either is on. Off
  keeps the counts (`profile-report` and `coverage-save` read them after
  `off`). A new machine with the same targets and spaces keeps them; a
  new machine with another layout (other targets or spaces) clears the
  profile and the coverage alike; Reset and Cold boot keep them. `targets`
  lists `accessMarks` among a target's offers.
- A machine without a debug target refuses the commands and requests
  with `The machine offers no debug target.`, except `trace` (refused by
  the product's recorder instead), `watch-log`, `break-off`, `watch-off`,
  `breakpoints`, `watches` and the INSPECTOR's two requests.
- **The INSPECTOR** (`debugger/Inspector.hpp`): the machine's views as
  text, from its capability `inspector` (the product builds them; the
  library's panels and the harness's `inspect` show them). `inspector-menu`
  lists them in the bar's order: `name` the short name `inspector-view`
  and `inspect` take, `title` the pill's or the entry's text, `group`
  where the panel puts it (`pill` a button of its own, `memory` the
  Memory ▾ menu, `dump` the Dump ▾ menu), `enabled` false for a view that
  does not apply right now; a view the model never has is not listed.
  Without a machine or one without views, the list is empty.
  `inspector-view {view}` gives the view's lines, read without an effect
  on the machine; refused with `The machine has no INSPECTOR.`, or `No
  view <name>. The views: <the names>.` `inspector-text`, in a product with
  a program loader, is text the panel adds to its output (what was loaded
  and how to start it, [opening.md](opening.md#8-loading-a-program) §8);
  with `clear` it empties its output first. The panel adds the lines of
  the stream `log` too; a flush sends `log` after the other streams, so a
  `clear` comes before the lines of the preset that caused it.

## 12. Opening

`opening/OpenRequest.hpp`, `opening/OpenPart.cpp`.

| Name | Shape | Arguments | Value |
|---|---|---|---|
| `open` | command | `{files: [{name, path?, bytes?}], way?, upload?, confirmed?, program?}` | `{as, file, detail}` |
| `open-would-take` | request | `{name, size?}` | `{takes}` |
| `choose-startup-preset` | command | `{model, ref}` or `{model, files: [{name, bytes}]}` (the Web) | — |
| `program-opened` | stream, no history | — | `{name, kind, bytes, path, usage: [..]}` |
| `program-kind` | request | `{bytes, name?}` | `ProgramKindReply` |
| `code-plan` | request | `{bytes, file?, address?, length?, …}` | `CodePlanReply` |
| `load-basic` | command | `{bytes, name, file?}` | — |
| `load-code` | command (op with `run`) | `{bytes, name, file?, address?, length?, run?, wait?, …}` | `CodeLoadedReply` |

- `way` is `drop` (the default), `open-with`, `start`, `dialog` or
  `harness`. Several files come only from a Web file dialog. `upload`:
  the host cannot write the file back. `bytes` missing: the host could not
  read the file. `program`: the file of Load Program…, which refuses a
  preset. A file needs a name or a path.
- The reply (`OpenReply`): `as` is `preset`, `medium` (`detail`: the place
  word, or `imported`), `file-kind` (`detail`: the kind's name) or `kept`.
- While an operation runs or before a machine exists, the file is
  **kept** (reply `as: kept`) and opened after the operation; a second
  one replaces it (the app log says so, at info). A refusal of a kept file, or a
  question, comes as a notice: `<file> was not opened: <reason>`.
- A refusal is the reply `done: false` with its sentence, and the same
  sentence as a notice and an app log line (warn); a question (`asks: `,
  §9) is neither.
- `open-would-take` answers, during a drag, whether a drop of that file
  would be taken.
- The program names exist only in a product with a program loader
  (`opening/ProgramPart.hpp`); their
  arguments, replies and refusals are `opening.md` §8.
- `choose-startup-preset` is the settings row's "Choose…": the preset is
  checked as a start reads it, and only then becomes `[preset] <model>`;
  on the Web its files go into the file cache first, and every file of an
  `open` with `upload` but the preset it opens is kept there too
  (`opening.md` §5, §5a). A preset that does not pass is the refusal and
  the notice `The preset <name> cannot be the startup preset of the
  <model>: <reason>`.

## 13. Shell and settings

`shell/SettingsPart.hpp`, `shell/Inputs.hpp`.

| Name | Shape | Arguments | Value |
|---|---|---|---|
| `settings` | state | — | `{home, notSaved, rows: [{section, key, kind, value, default, choices: [..], min?, max?, inUse, isDefault, emptyMeans?, missing?, problem?}], window: {<key>: text}}` |
| `set-setting` | command | `{section, key, value}` (`value` null: the default) | — |
| `remember-folder` | command | `{kind, folder}` | — |
| `check-folders` | command | — | — |
| `remember-window` | command | `{values: {<key>: value}}` | — |

- `rows`: every declared key but `[window]` and `[startup] last-model`,
  and the keys a frontend shows besides. `kind` is `text`, `path`,
  `boolean`, `integer`, `choice`, `model-or-last`, `model-name` or
  `folder` (a `[folders]` key). `value` and `default` are text;
  `default` is what a reset gives: the key's first value where a new file
  takes those (a model's bundled startup preset), else its default.
  `isDefault` is also true for a key the file lacks. `inUse` of
  `[startup] model` is the model it means now; for a product with model
  groups its value is a group's first model. `emptyMeans`: what an empty
  value stands for (a group's most powerful model, a model's default ROM),
  where that is a value of its own. `missing`: `true` for a startup preset
  whose file, or bundled preset, is not there. `problem`: on
  `[storage] save-folder`, why the folder cannot be used; only for a
  product with folders in it (`ProductDecl::folders`), on the desktop.
- `notSaved`: why this run's changes are not in the settings file, else
  empty.
- `set-setting` is carried out also while an operation runs. A value the
  key does not take is refused with the reason; a file that cannot be
  written gives the notice `The setting holds until you quit; it was not
  saved: <why>.` and the app log line `Settings: [<section>] <key> not
  saved: <why>` (warn), and keeps the value for the run.
- `remember-folder`: the folder a file dialog of that kind was last used
  in.
- `check-folders`: makes the save folder and the product's folders in it
  where they are missing, and updates `problem`. The start and a new save
  folder do it too; the Settings window sends it when it opens or gets the
  focus, as a disk may have come or gone.
- `window`: every declared `[window]` key with its text as the file has
  it; `remember-window` writes some of them (the page's paper window: its
  `paper-own-window`, `paper-x`, `paper-y`, `paper-width`,
  `paper-height`; the page of a Settings window, `settings-section`). A key that is not declared, or a value it does not
  take, refuses the whole command.

**What the shell reads and sends.** The shell's models take these inputs
as values: `control-state`, `busy`, `run-state`, `roms-missing`,
`settings`, `media` (topics) and the reply of `preset-list`. They send
`model`, `variant`, `attach`, `detach`, `reset`, `cold-boot`,
`load-preset`, `resume`, `paste`, `media.import`, `media.choose`,
`screen-key-down`, `screen-key-up`, `screen-key-shifted`, `wheel`, `speed`, `set-setting`, `choose-startup-preset`,
`remember-folder`, `check-folders`, `remember-window`, `dap-disconnect`. A startup preset row of the
settings dialog ends with `choose` ("Choose…"), an entry with no value:
it opens the platform's file chooser and sends `choose-startup-preset`.

## 14. Startup and machine control

`startup/StartupPart.hpp`, `startup/StartupPart.cpp`,
`roms/Lookup.cpp`.

| Name | Shape | Arguments | Value |
|---|---|---|---|
| `start` | command, operation | `{model?, preset?}` | — |
| `model` | command, operation; ends a running one | `{name}` | — |
| `variant` | command, operation | `{name}` | — |
| `attach` | command, operation | `{place, peripheral, variant?}` or `{place, file}` | — |
| `detach` | command, operation | `{place}` | — |
| `reset` | command, operation; ends a running one | — | — |
| `cold-boot` | command, operation; ends a running one | — | — |
| `power-cycle` | command, operation | — | — |
| `mount-host-drive` | command, operation for a plug | `{dir}` | — |
| `roms-missing` | state | — | `{text}` |

- `start` is taken once (`The product has started already.`): it builds
  the startup model (or `model`; an unknown one gives the notice `There
  is no model "<name>"; the startup model is used.`) with its startup
  preset (or `preset`), and runs it to key readiness. With `preset` and no
  `model`, a preset that is not for the startup model starts the default
  model of its family. A startup preset
  that cannot be loaded gives the notice `The startup preset of the
  <model> could not be loaded: <reason>. The <model> starts as its
  built-in default machine.`; one that fails while it runs `The startup
  preset of the <model> stopped: <reason>.`; the app log has either at
  warn, with the preset it names. What can run depends on the product's
  ROM policy (below) and on the host: a GUI runs only the models it has a
  faceplate for, the harness every model. When no model can run, `start` is refused with the
  roms-missing text and the app log has that text at error. When some
  models cannot run, `start` takes the startup model among those that
  can (the first of `[startup] model`, `last-model` and the fallback
  model that can run, else the first model in catalogue order that can;
  the settings are not changed: its machine does not write `[startup]
  last-model`, the next machine does). Every notice of a model that
  cannot run says why, then which model starts: `<why> The <other>
  starts.`, where `<why>` is the refusal of `model` below (`The <model>
  has no faceplate here.`, `The <model> cannot run: <files> is
  missing.`). The same notice names the model of `[startup] model`, a
  `model` named in `start`, or, when the startup model runs, each model
  the host draws that cannot run (`<why> <why> The <model> starts.`).
  With files missing or bad that keep no model the host draws from
  running, the notice is `<files> is missing or bad; every model can
  run.` (`<a> and <b> are …`). With files missing or bad the app log has
  `ROM files missing or bad: <files>; they keep the <models> from
  running. The <model> starts.` (or `; every model can run`) at warn.
- `model` and `variant` take a name in any case; the same one again is
  done at once. Refused: `There is no model "<name>".`, `The <model> has
  no variant "<name>".`, and before any build for a model or variant
  that cannot run: `The <model> has no faceplate here.` for a
  model the host does not draw, else `The <model> cannot run: <file> is
  missing.` (`The <model> (variant <v>) cannot run: <a> and <b> are
  missing.`; `… is missing or bad.` when one of the files is there but
  bad). A preset (also a startup preset) whose model, variant or
  peripheral cannot run is not built: its build is refused with that
  sentence (`The <peripheral> cannot be used: <files> … missing.`).
- `attach`: `file` is the path of a [device](device.md), in place of
  `peripheral`. `place` is a place path with `/`; the same peripheral and
  variant again is done at once; into a full place that takes one, it
  replaces. `detach` of an empty place is done at once.
- `model`, `reset` and `cold-boot` stop a running operation when they
  start their own (its reply: `Stopped.`). `variant`, `attach`, `detach`,
  `power-cycle` and `start` are refused while one runs.
- `mount-host-drive` (`media/HostDrive`, only in a product with a host
  drive): `dir` plugs the host drive in with that folder (an operation, as
  `attach`), or, when it is plugged in, swaps its folder at once (the
  machine goes on); an empty `dir` unplugs it (done at once when none is).
  Every device that works with a folder gets the same one.
  Where the drive is a module in a slot (the PC-1500 models), it is plugged
  in only when no such device is there and the slot is empty; with another
  module in the slot the folder is kept for the next device, and a notice
  says so. There an empty `dir` only takes the folder away.
  Refused: `The <model> has no host drive.`, `A host folder cannot be
  mounted here.` (a host that hands over no folder, the Web), the plug
  check's sentence, the busy sentence. The control state's product
  entries `host-drive` (`{available, reason}`, File ▸ Host Drive…) and
  `host-drive-folder` (`{folder, available, reason, label}`, File ▸
  Unmount "<folder>") follow it.
- Every operation ends at key readiness.

**`roms-missing`** is set only when a file of the full set of ROM files
is missing or bad; the frontends show it while nothing has started, its
lines left-aligned as they are, indents kept. `<product>` is the
product's name (the harness, the GUIs); the text names only the models
the host draws. The product's ROM policy says what can run then. **All
or nothing** (Calc-U-59, Calc-U-1600): no machine is built and `start`
is refused with the text:

```
<product> cannot start: <n> ROM files are missing or bad:          (or: 1 ROM file is missing or bad:)
  <file>: <problem>[ (<detail>)][; needed by <who>[ (variant <v>)], …]
Looked in: <where>
The full set of ROM files is needed; no machine starts without it. In a local build, run the product's roms/fetch_roms.sh to fetch them, then build again.
```

**Per model** (Calc-U-1600): a model, variant or peripheral runs when
every file it needs is good. The text groups who needs which files: the
models the host draws that cannot run (each variant on its own), then
the peripherals short of files; those that need the same files are one
group (`The <a> and the <b> need:`). When no model runs, `start` is
refused with the text:

```
<product> cannot start: no model has all its ROM files.

The <model>[ (variant <v>)] needs:
  <file>  <problem>[ (<detail>)]
  …

The <model> and the <model> need:
  …

Looked in: <where>
In a local build, run the product's roms/fetch_roms.sh
to fetch them, then build again.
```

When some run, the start goes on (above) and the topic holds the same
text with the first line `Some ROM files are missing or bad; the <model>
and the <model> can run.` (`…; every model can run.` when only
peripherals are short of files). A file a product's check names that no
one is known to need is in a last group, `Also missing or bad:`.

| Problem | Text |
|---|---|
| missing | `missing` |
| wrong amount (size, or what the reader yields) | `wrong size` |
| unreadable (the detail: the reader's error, or the system's reason for a file that is there) | `cannot be read` |
| the product's check | `fails its check` |
| the catalogue | `listed twice in different forms` |

## 15. The harness's own

`harness/StatePart.hpp`: `machine-state.save` (command; value: the
state's bytes with their header) and `machine-state.restore {bytes}`
(command). The header and the refusals are in
[harness.md §5.1](harness.md#51-time-keys-display-topics).
