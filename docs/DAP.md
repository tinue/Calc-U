# The DAP server

The products' debug server for VS Code (and other clients of the Debug
Adapter Protocol): the hosting, the set-up of a session, the requests and
events, and the syntax of conditions, hit conditions, log messages and
expressions; what each product adds is in [Products](#products). `<p>`
stands for the product's harness name (`c1600`), or an alias of it
that the product takes (`c1403`, [Prefix](#prefix)). The common harness
(replies, JSON, options, exit codes, transports):
[formats/harness.md](formats/harness.md).

## Hosting

The server is the library's `DapPart` (`library/dap/`, namespace
`calcu::dap`), built by the library's parts for a product that describes
itself in a `DapProduct`, in the app session of every native host; the Web
frontend has none. It listens on 127.0.0.1 only and takes one client at a
time.

| Host | How it listens |
|---|---|
| Qt6 app | `[debug] dap-enabled` (default `false`) on `[debug] dap-port` (1024 to 65535, the product's default), or `--dap <port>` for one run (the settings unchanged); the library's `qt6/DapHost` |
| Harness | `calcu --product <p> serve --dap <port>` (`harness/DapServeAddOn`) |

| Case | Result |
|---|---|
| `--dap` with a port outside 1024 to 65535, or not a number | "The DAP port must be from 1024 to 65535."; the server stays off for the run. Qt6: in the app log as a warn line `--dap <port>: <reason>` (also on standard error) and as a notice, the app runs on. Harness: on standard error, exit status 2 |
| The port cannot be opened | Status "Port `<port>` not available: `<why>`"; the harness ends with that text and exit status 2 |
| `--dap` in a harness build without attach (`CALCU_ATTACH`: built only in the macOS and Linux trees with the tests) | "The DAP server is not in this build.", exit status 2 |
| `--dap` without `serve` | "--dap is an option of serve.", exit status 2 |
| A second client | gets one `output` event (category `important`): "`<product name>` already has a debugger attached. Stop that debug session (Shift+F5), or use Disconnect in the app's Settings." and is closed |
| A rebind (settings or run port changed) | drops the connected client; its session ends |

Under the harness, emulated time passes, unpaced, in pieces of 1/60 s
while the DAP session has the machine running; standard input and the
client's messages are taken in the order they arrive. A scenario that
pauses by a breakpoint repeats exactly; one that pauses by hand does not.
`<p>/quit` ends the run with exit status 0.

### Session names

| Name | Kind | Content |
|---|---|---|
| `dap` | state topic | `{status, port, listening, client}`; `status` is "Off", "Listening on 127.0.0.1:`<port>`", "Client connected on 127.0.0.1:`<port>`" or "Port `<port>` not available: `<why>`" |
| `dap-disconnect` | command | ends the DAP session (Disconnect in the Settings); refused "No debugger is attached." without a client |
| `dap-port` | command | `{port}`: the port for this run, no setting changed; refused "The DAP port must be from 1024 to 65535." |

### Prefix

A product may take other prefixes besides its harness name
(`DapProduct::prefixAliases`). Every request `<p>/…` is taken under each of
them. `<p>/hello` comes with the alias the client gives as `adapterID` in
`initialize`, else with the harness name.

### Wire

Messages are JSON with `Content-Length: <n>\r\n\r\n` headers, both ways.
A message that arrives while an operation of the session runs (a preset
load, a menu's load, the server's own set-up) is held; the held messages
are answered in their order when the operation ends.

## Session set-up

`attach` and `launch` are the same request. Each is answered when its
set-up is done; the set-up is one operation of the session, so no
breakpoint or watch pauses it and nothing in it is told as `stopped`.

| Step | Request | What happens |
|---|---|---|
| 1 | `initialize` | The machine is paused between two instructions; the reply carries the capabilities (below); `initialized` and `<p>/hello` follow |
| 2 | `attach` / `launch` | The configuration: the client's keys over the `debug:` block of the preset `project` names (the client's keys win; `program` merged key by key; `listings`, `symbols` and `romSources` added to the block's; `project` is the `preset` unless one is given). Keys the server does not know are passed over |
| 3 | | `boot: debug` with `program` or `command`: refused |
| 4 | | `preset` without `program`: the preset is loaded to its end; with `boot: debug` it only builds the machine, which stands before its first instruction. Neither `preset` nor `program`, with a product's `model` key: a machine of another model is built (its built-in start, as a model switch), standing before its first instruction with `boot: debug`, else run to key readiness |
| 5 | | `reset: reset` / `allReset`: a Reset / Cold boot without the run to key readiness; the machine stands at the reset vector |
| 6 | | `listings` and `symbols` are bound to the CPU `cpu` names (default the first thread) with the product's qualifier keys; a listing whose bytes do not match memory is reported and not used for source, one whose qualifier can never hold for a line's address (`DebugTarget::qualifierRefused`) is told as `important` with the target's reason and not bound (a loaded program's fails its load). Then the ROM sources of `romSources` ([below](#rom-sources-and-documents-made-on-the-fly)), again for every machine the session gets |
| 7 | | With `program`: Build & Load (below). Else a `command` is typed with ENTER once the machine runs |
| 8 | | The machine is paused again; the reply is sent |
| 9 | `configurationDone` | The machine resumes, unless `stopOnEntry`: then it stays paused and `stopped` (reason `entry`) is sent. A program started with `after: call` or `stopOnEntry` runs only from here |

### Build & Load

| Step | Rule |
|---|---|
| Clean start | With `cleanStart` (default `true`): the configuration's `preset` (one with `family:` for the configuration's `model`, else the running model), else (after building the configuration's `model`, where the product has that key) the model's startup preset (refused when it is for another model), else a Cold boot to key readiness. A machine built here without a preset, and a startup preset that names no variant, take the variant of the setting `[rom] <model>`, where the product has it. Told as `output` "Clean start: preset `<path>`" / "Clean start: startup preset `<path>`" / "Clean start: Cold boot (no startup preset for this model)". The memory modules the source of a program with `debugInfo` names (the record's `mem`: `.mem`, `.mem1`, `.mem2`, the first of each list) are plugged in on top, each replacing what the preset puts in that place; without a preset the model's built-in default machine is built with them, told as "Clean start: the built-in `<model>`"; the line then ends ", with the source's .mem `<name>`" (`.mem1`, `.mem2` alike). Modules the model does not take fail the clean start |
| In memory | A `program` with `debugInfo` instead of `bin` (the client's, in the launch configuration or `<p>/load`; a preset's `debug:` block names files): the program and its debug info come in the request, no file is read for them. `debugInfo` is a `calcu-asm-debug` record (version 1, Calc-U-Asm `docs/syntax.md`) as an object, cuasm's or one the client made from another compiler's debug info: the sources may be in any language (the SDK's VS Code extension sends C programs built with SDCC this way). Each output has its bytes in `data` (base64; `file` is not read); its paths (`sources[].path`) are relative to `debugInfoDir` (an absolute folder, the one the record would have been written to). Its one output is written at its `start` by the product's loader, as headerless code at an `address`; the listing and symbols are the record's, as if read from a `.dbg.json` there. Where the record names `machines` (the source's `.machine`) and the machine the clean start gave is none of them, the load fails: "Load failed: `<source>` is for the PC-1500A; this is a PC-1500." `bin`, `listing`, `symbols` and `address` do not go with it |
| Placing | `bin` by the product's machine-code loader (on the CPU `cpu` names among the machine the clean start gave), at `address`, else for code without a header at the lowest address of a listing line with bytes |
| Entry | `entry` (a number or a listing symbol), else the header's start address, else the listing's entry inside the code, else the load address |
| Binding | `listing` and `symbols` are bound over the bytes loaded |
| `after` | `none` (default): nothing. `call`: the starting command (or the configuration's `command`) is typed with ENTER. `stopOnEntry`: the same, after a breakpoint at the entry that is removed when hit and told as `stopped` with reason `entry`. Without a starting command: warning "no BASIC command starts this code; load it, then call it from your own code". A cuasm program whose debug info says it has no `.entry` (the record's `breakpoints` key present, `entry` null) is loaded only, unless the configuration gives `command`: no command is typed, and `output` (important) "No .entry: the debugger does not start it. Start it yourself:" with its `.usage` lines, each indented by two spaces (" (the source gives no .usage)." without one) |
| `.breakpoint` | The debug info's `breakpoints` (cuasm's `.breakpoint`), with every `after`: each a stop that holds once (reason `breakpoint`) and then disappears, on the load's thread with its qualifier; they replace those of the load before. Told as `output` "Stops once at `<addr>` (.breakpoint)" |
| Report | `output` "Loaded `<file>` at `<lo>`-`<hi>`" and, with a command, "; start with `<command>`" |

### Set-up refusals

| Case | Reply message |
|---|---|
| A key with a wrong value | `Bad "<key>": <what>` (`<what>`: "a number from 0 to 1 (&, 0x or $ for hex)", "a number up to &FFFF (&, 0x or $ for hex)", "one of <the key's choices>" (e.g. "one of none, reset, allReset"; the product's attach keys over `library/debugger/AttachKeys.hpp`), "true or false", "a block of settings", "a list of paths or {path, ...} objects", "a list of paths", "a folder or a list of folders", "text", "a path") |
| No `bin` in `program` | `Bad "bin": it is missing` (with neither `bin` nor `debugInfo`) |
| `debugInfo` with `bin`, `listing`, `symbols` or `address` | `Bad "debugInfo": it brings the program and its listing; leave out "<key>"` |
| `debugInfo` that is not such a record | `Bad "debugInfo": <why>` (`<why>` as for a `.dbg.json` that cannot be read, or "an output has no data", "its output is empty or not from 0 to &FFFF", "\"debugInfoDir\" is not an absolute folder", "`<n>` outputs; a program in memory has one") |
| A `model` the product cannot run (no ROMs) | `Bad "model": <why>` |
| An `entry` that is neither | a number: `Bad "entry": an address from 0 to &FFFF, or a symbol of the listing`; a text: `Load failed: "entry": <text> is neither a symbol of the listing nor an address` |
| `boot: debug` with `program` or `command` | `"boot": "debug" runs the boot under the debugger; it takes no "program" or "command"` |
| `project` unreadable | `Project <path>: <why>` |
| A preset that fails | `Preset failed: <why>` |
| The clean start fails | `Clean start failed: <why>` |
| The load fails | `Load failed: <why>`; a product without a loader: `Load failed: <product name> loads no program` |
| Another operation running | `Another operation is running.` |
| The operation stopped before its end (a model switch, a Reset from the menu) | `The operation was stopped.` |
| No machine | `No machine is running` |

## Requests

| Request | Arguments | Reply / effect |
|---|---|---|
| `initialize` | | capabilities; then the event `initialized` |
| `attach`, `launch` | the configuration | set-up (above) |
| `configurationDone` | | resume, or stay paused with `stopOnEntry` |
| `disconnect` | | the session ends: its breakpoints and watches go, a paused machine resumes, the client is closed |
| `restart` | `arguments`: the (edited) configuration, else the last one | the project is read again; set-up steps 2 to 8 with `reset: none` taken as `reset`; then resume, or stay paused with `stopOnEntry` (told as `entry`) |
| `threads` | | one thread per debug target, from 1, named by the target's label; the bus owner's name gets ` [bus]` when there are two |
| `stackTrace` | `threadId`, `startFrame`, `levels` | frame 0 is the live state, frames 1 to 20 the last instructions that CPU ran (where the target keeps a history), newest first (`presentationHint: subtle`; an interrupt as `interrupt at HHHH`). Frame id = thread × 1000 + index; `name` is `HHHH  <instruction>` (the instruction in cuasm syntax, as in `disassemble`); `source`/`line`: frame 0's from a listing, a ROM source, else a document made on the fly (below), so frame 0 has one wherever its code can be read; a history frame's where a listing, ROM source or document covers the address and, for a ROM source or document, its bytes are those of the instruction as it ran |
| `scopes` | `frameId` | one scope `Registers` (`presentationHint: registers`) |
| `variables` | `variablesReference` | the registers (16-bit ones with a `memoryReference`), `Flags` (expandable: one variable per flag bit of the target's status register) and, for frame 0, `Banks` (expandable: the target's memory state) |
| `setVariable` | `variablesReference`, `name`, `value` (an expression) | live frame only: "Only the live frame's registers can be changed"; an unknown name: "Can't set `<name>`" |
| `readMemory` | `memoryReference`, `offset`, `count` (at most 65536) | `address`, `data` (base64); leading unreadable bytes are counted in `unreadableBytes`, not sent |
| `writeMemory` | `memoryReference`, `offset`, `data` (base64) | `bytesWritten`; none written: "Memory at 0xHHHH isn't writable"; then the event `memory` |
| `disassemble` | `memoryReference`, `offset`, `instructionOffset`, `instructionCount` | `instructions`: `address`, `instructionBytes`, `instruction` (cuasm syntax, Calc-U-Asm `docs/syntax.md` §12: as `cuasm disasm` writes it, under the product's CPU names below), `symbol`, `location`, `line` |
| `evaluate` | `expression`, `frameId` (default the bus owner's live frame), `context` | `result`: a value 0 to FFFF as `0xHH (n)` / `0xHHHH (n)` with a `memoryReference`, any other as decimal; an error gives the expression's error text. With `context: repl` a line that starts with a command word is a command ([Debug Console commands](#debug-console-commands)) |
| `continue` | | resume; `allThreadsContinued: true` |
| `pause` | | pause the CPU; `stopped` with reason `pause` |
| `next`, `stepIn`, `stepOut` | `threadId`, `granularity`, `verbose` (`stepIn`) | step over / into / out of the named thread; with a source line and no `granularity: instruction`, until the line changes or code without source is reached. Without `granularity: instruction`, a step that starts outside the target's pass-through code (`DebugTarget::passThrough`: code that only passes control on, such as a ROM's switching between banks) and would end in it goes on, one instruction at a time, until it has left it; `verbose: true` on `stepIn` stops in it (the extensions' *Step Into (Verbose)*) |
| `setBreakpoints` | `source.path` or `source.sourceReference` (a document made on the fly), `breakpoints[]` (`line`, `condition`, `hitCondition`, `logMessage`) | line breakpoints; a line goes to the first line with code at or after it |
| `source` | `sourceReference` (or `source.sourceReference`) | `content` (the document's text), `mimeType: text/x-asm`; an unknown reference: "No source with reference `<n>`" |
| `setFunctionBreakpoints` | `breakpoints[]` (`name`, …) | a listing or symbol-table symbol; on the CPU and bank qualifier of its binding |
| `setInstructionBreakpoints` | `breakpoints[]` (`instructionReference`, `offset`, …) | at an address |
| `dataBreakpointInfo` | `name` (an expression), `variablesReference`, `frameId`, `bytes` | `dataId`, `description` (`0xHHHH (n bytes)`, `#0xHHHH` for the second space), `accessTypes` `read`/`write`/`readWrite`, `canPersist: true`. Without one, `dataId` is null and `description` says why: a variable (`variablesReference` not 0): "Registers can't be watched; use a conditional breakpoint"; not an address: "Not a memory address" |
| `setDataBreakpoints` | `breakpoints[]` (`dataId`, `accessType`, default `write`, `condition`, `hitCondition`) | memory watches; instruction fetches do not trigger them; the machine stops after the instruction that made the access |
| `setExceptionBreakpoints` | | `breakpoints: []` |
| `<p>/load` | a `program` (when it has `bin` or `debugInfo`), else the configuration's | Build & Load; the project is read again. Reply: `start`, `end`, `entry` (memory references), `call` (the starting command). Without a program in the configuration (a ROM project): set-up steps 2 to 8 again, then as at `configurationDone` |
| `<p>/apply` | `debugInfo`, `debugInfoDir`, `changes`, `movedLabels` | edit and continue ([below](#edit-and-continue)). Reply: `start`, `end`, and `pc`, `moved` where they apply |
| `<p>/reset` | `kind` (`allReset`: Cold boot; else Reset), `stop` (default `true`) | Reset or Cold boot without the run to key readiness; stands before the first instruction (`stopped`, reason `entry`), or resumes with `stop: false` |
| `<p>/display-text` | | the display as text (the product's), the object the harness's `display-text` gives with `--json`; needs a machine, not a DAP session |
| `<p>/quit` | | ends the session and the program (the harness's run with exit status 0) |
| any other | | "Unsupported request '`<name>`'" |

`initialize` and `<p>/display-text` need a machine; every other request
but `disconnect`, `source`, `setExceptionBreakpoints` and `<p>/quit` needs
an initialized session on a machine with debug targets. Else: "No machine
is running".

Capabilities in the `initialize` reply: `supportsConfigurationDoneRequest`,
`supportsConditionalBreakpoints`, `supportsHitConditionalBreakpoints`,
`supportsLogPoints`, `supportsFunctionBreakpoints`,
`supportsInstructionBreakpoints`, `supportsDataBreakpoints`,
`supportsDisassembleRequest`, `supportsSteppingGranularity`,
`supportsReadMemoryRequest`, `supportsWriteMemoryRequest`,
`supportsSetVariable`, `supportsEvaluateForHovers`,
`supportsRestartRequest` (all `true`); `supportsValueFormattingOptions`
`false`.

### ROM sources and documents made on the fly

VS Code shows, after a stop, the first stack frame that has a source; the
history's frames are older code. So frame 0 gets one wherever its code
can be read:

| Source | Rule |
|---|---|
| ROM sources | `romSources`: a folder or a list of folders (the extension expands `~` and always adds Calc-U-SDK's `machines/*/disasm/` of the product's machines; a preset's `debug:` block resolves its paths). Every `.asm` file under them (a cuasm source), recursively, whose first 16 lines name an MD5 (`MD5 <32 hex digits>`) is read where that MD5 is the one of a ROM image part the machine as built runs: the files of its model's variant and of each plugged peripheral's variant, placed by the product's `DapProduct::romPlacements` (file, part, CPU, address, bank qualifier). Where `X.dbg.json` (cuasm's debug info, `calcu-asm-debug` version 1) sits beside `X.asm`, names it as its first source with the MD5 of its text, and has one output with the image's MD5 and size, it gives the lines (data lines too; the bytes are the image's, its `X.bin` is never read) and its labels the symbols (constants left out). Else, or when it is stale, the comments do: lines `<code>  ; AAAA  <hex bytes>` (as `cuasm disasm` writes them) give address and bytes (constants and data directives such as `.db`, `.dw`, `.ds` left out), the labels before them the symbols (a local `.name:` as `GLOBAL.name`) (`library/debugger/RomSource`); a `.dbg.json` not used is told as `output` "romSources: `<file>` is not used (`<why>`); the lines come from the comments". A source taken is not told; none is, as `output`: "romSources: no file in `<folders>` is the source of a ROM of this machine"; a folder that cannot be read: `important` |
| Documents made on the fly | where no listing or ROM source covers frame 0's PC: from the nearest known label at most 100H below it (when decoding from there lands on the PC), else from the PC, one instruction per line in cuasm syntax (`<instruction>  ; AAAA  <HEX BYTES>`, labels as `NAME:`; as `cuasm disasm` writes it) up to 48 instructions past the PC, at most 256 lines; it ends early at code a source covers, an unreadable cell, the end of memory, where the bank the target reports (`bankAt`) changes or the PC's qualifier stops holding, and after the first unconditional jump or return from the PC on (`flowAt`: `Jump`, `Return`; what follows need not be code). Addresses in the instructions are named by the labels of the sources whose qualifier holds at that address now (in a bank window, the bank's own name). Where the target reports a bank at the PC, the document holds only while its qualifier (`qualifierNow()`, in the product's spelling) does. Named `<label or HHHH>[ (<qualifier>)].asm`, sent as a `source` with `sourceReference` and `origin` "disassembled by `<product>`", read by the `source` request. A document stays (its reference too) for the session, over reloads and new machines; another is made when the PC is in none |

Both are checked by line: one never goes stale as a whole, and each line
shows only while its bytes are in memory, so the source of a bank that is
not switched in, or of the other ROM revision, shows nowhere. A breakpoint
on such a line holds by address and qualifier, without that check.

### Edit and continue

`<p>/apply` puts an edited program into the machine in place, without a
clean start, and keeps the machine as it is otherwise (RAM, registers,
stack). It replaces the program the session loaded last with `debugInfo`
(at set-up, `<p>/load` or an earlier `<p>/apply`); the session keeps that
program's record. Running or paused, the machine is held between two
instructions while the program goes in, and keeps running or stays paused.

| Argument | Meaning |
|---|---|
| `debugInfo`, `debugInfoDir` | the new program, as in [Build & Load](#build--load) |
| `changes` | the lines the client changed since that program was assembled, per source: `[{path, edits: [{line, deleted, inserted}]}]`; `path` absolute; `line` 1-based in the old text, `deleted` old lines from it replaced by `inserted` new ones; edits in order and apart. A source not named is unchanged in its lines |
| `movedLabels` | `apply` (default) or `refuse`: what to do when labels moved |

| Step | Rule |
|---|---|
| 1. Output | Written by the product's loader as at a load, and refused where a load is (code outside RAM). Memory the old program held and the new one does not keeps its bytes |
| 2. PC | Only when the PC is on a line of the old program (an address inside an old line's bytes): that line (source, line, offset into its bytes) goes through `changes` to its new line, and the PC to the same offset into the new line's bytes. Refused when the line was deleted or replaced by an edit, has no bytes in the new program, or its bytes differ from the old ones (the instruction under the PC changed). A PC elsewhere (BASIC, the ROM) stays |
| 3. Moved labels | The old and the new record's labels (`label`, `local`) compared by name: the first, in the old addresses' order, whose value changed is told as "Labels moved by `<±n>` from `<name>` (`<file>`:`<line>`) on: return addresses on the stack and addresses kept in RAM may be stale." (`output`, `important`) and the program applied; with `movedLabels: refuse`, refused with the same text. A label that is gone counts as moved, told as "Label `<name>` (`<file>`:`<line>`) is gone: …" with the same ending; new labels do not |
| 4. Write | The outputs' bytes are written, the listing and symbols bound again from the new record, the line breakpoints bound again by line as the client set them last (each told as `breakpoint` `changed`), the PC moved. Told as `output` "Applied `<main source>`: `<lo>`-`<hi>`", with "; PC `<old>` → `<new>`" when it moved; then `invalidated` (`areas: ["stacks", "variables"]`) when the machine is paused. Reply: `start`, `end` (memory references, as `<p>/load`), `pc` (the new PC's memory reference) when the PC moved, `moved` (`{name, file, line, by}`, `by` a number or `gone`) when labels moved |

A refusal changes nothing (the old code, PC and bindings stay) and is the
error reply "Not applied: `<why>`":

| `<why>` |
|---|
| "no program was loaded in this session with debugInfo" |
| the loader's refusal, as after `Load failed: ` |
| "the PC's line `<file>`:`<line>` was deleted" / "was changed" / "has no code now" |
| "the instruction under the PC changed (`<file>`:`<line>`)" |
| the moved-labels text, with `movedLabels: refuse` |
| `Bad "debugInfo": …`, `Bad "changes": a list of {path, edits: [{line, deleted, inserted}]}, the edits in order and apart`, `Bad "movedLabels": one of apply, refuse` |

What is not rewritten: return addresses on the stack, and addresses the
program kept in RAM (vectors, hooks, pointers). An edit that moves no
label is always safe.

### Breakpoint replies

Each breakpoint is answered with `id`, `verified`, `line`,
`instructionReference` and, where it applies, a `message`:

| Message | When |
|---|---|
| "No code at or after this line in a loaded listing" | a line breakpoint that binds nowhere |
| "Only while `<qualifier>`" (the product's spelling: `bank 3b`, `pv=1`, …) | a breakpoint tied to a bank qualifier; it is passed while that bank is not switched in. Bound in several banks: each qualifier, parted by "; " |
| "Unknown symbol '`<name>`'" | a function breakpoint on no known symbol |
| "Unknown instruction reference" | an unreadable instruction reference |

### Memory references

A memory reference is a hexadecimal number `0xNNNN…`: the address in its
low 16 bits, the thread above them (bits 16 to 19) when it is not 1, and
`0x100000` added for the target's second space (the space after its code
space). Anything else is refused "Bad memory reference".

## Events

| Event | Body | When |
|---|---|---|
| `initialized` | | after the `initialize` reply |
| `<p>/hello` | `product` (`Calc-U-1600`), `version` (the product's release, `1.0.0`), `dapVersion` ([Protocol version](#protocol-version), `1.1`), `presetFormat` (the preset format it reads, `2`) | right after `initialized`, once per `initialize`; a client tells from it whether the app fits it |
| `stopped` | `reason`, `threadId` (the CPU that caused it), `allThreadsStopped: true`, `hitBreakpointIds` (the client's breakpoints hit) | the machine paused outside the set-up and outside a line step |
| `output` | `category` (`console`, `important`), `output` | load reports, warnings, log messages, condition errors, listing mismatches |
| `breakpoint` | `reason: changed`, `breakpoint` | a breakpoint resolved anew (a listing bound or rebound) |
| `invalidated` | `areas: ["all"]` | the machine was rebuilt (a model switch, a preset): with the `output` "The machine was rebuilt; breakpoints re-applied." |
| `memory` | `memoryReference`, `offset`, `count` | after `writeMemory`, and after each write and undo of `asm` |
| `terminated` | | after Disconnect in the Settings, with the `output` (`important`) "Disconnected from the app (Disconnect in its Settings)." |

There is no `continued` event.

### Stop reasons

| `reason` | Cause |
|---|---|
| `breakpoint` | a line, function or instruction breakpoint |
| `data breakpoint` | a memory watch |
| `step` | a step ended |
| `entry` | the entry breakpoint of `after: stopOnEntry`, `stopOnEntry` at `configurationDone` or `restart`, `<p>/reset` with `stop` |
| `pause` | `pause`, or a pause from elsewhere (Machine ▸ Pause, the harness) |

### Protocol version

`dapVersion` in `<p>/hello` is the version of what this document says: the
requests, the events, the launch configuration and the products' additions
(`kDapVersion`, `library/dap/DapProduct.hpp`). It is `major.minor`, now
`1.1`, the same for all products and independent of their releases and of
the harness protocol's version.

- An addition raises the minor; a breaking change raises the
  major and sets the minor to 0.
- A documented request, event, field or configuration key is
  not removed or renamed for the sake of another product or of tidiness:
  where a new form replaces it, the old one stays as an alias, which makes
  the change an addition. An alias goes only with a major that is raised
  for another reason.
- A client fits when its major is the same and the minor it needs is not
  above the server's. An app whose `<p>/hello` has no `dapVersion` is too
  old. Calc-U-SDK's extension ends the session with an app that does not
  fit.

## Conditions, hit conditions, log messages

| Item | Syntax |
|---|---|
| `condition` | an expression; the breakpoint pauses when it is not 0. One that cannot be worked out pauses and writes "Breakpoint condition '`<text>`': `<error>`" |
| `hitCondition` | `N`, or `==`, `=`, `!=`, `>=`, `<=`, `>`, `<`, `%` followed by `N` (`N` a C integer: decimal, `0x` hexadecimal); compared with the hits counted after the condition passed; `% N` meets every Nth hit. One that cannot be read counts as met |
| `logMessage` | text with `{expression}` parts; each part is written as `0xHH` (0 to FF), `0xHHHH` (above), or decimal when negative; a part that fails is written `{<error>}`. A log message writes its line as `output` and does not pause, on memory breakpoints too |

## Expressions

Used by conditions, log message parts, Watch, hovers, the Debug Console,
`setVariable` and `dataBreakpointInfo`. Integers, 64 bits signed;
comparisons and logic give 0 or 1.

| Element | Syntax |
|---|---|
| Numbers | `42` decimal; `0x7A00`, `$7A00`, `&7A00` hexadecimal |
| Registers | the CPU's names, any case (the target's `readRegisterNamed`; per product below) |
| Flags | the flag name with `f` (the target's status register's flag names) |
| Symbols | the names of the bound listings and symbol tables (after registers and flags) |
| Memory | `[a]` a byte; `w[a]` a word in the CPU's byte order (the target's `bigEndian`); `#[a]` a byte of the second space |
| Operators | unary `!` `~` `-` `+`; `*` `/` `%`; `+` `-`; `<<` `>>`; `<` `<=` `>` `>=`; `==` `!=`; `&`; `^`; `\|`; `&&`; `\|\|`; parentheses; C's precedence |

Errors: "empty expression", "unexpected '`<c>`'", "missing ']'", "missing
')'", "missing hex digits", "unexpected end of expression", "unknown name
'`<name>`'", "memory not available", "memory at `<n>` is not readable",
"division by zero".

## Debug Console commands

In VS Code's Debug Console (`evaluate` with `context: repl`) a line whose
first word is a command word is that command, not an expression (any other
line, and every line in another context, is an expression). The harness has
the same command (`asm`, on the bus owner's CPU; `cpu=` names another; a
block's line is `asm <line>`, `asm .` ends it), on its own records, with the
symbols `symbols` loaded. The engine is `library/debugger/MiniAsm`.

| Command | Effect |
|---|---|
| `asm ADDR insn[; insn…]` | assembles the instructions (one source line each, split at `;` outside quotes) at ADDR and writes them at once; the reply's `result` is a line per instruction, `HHHH  <bytes>  <instruction>`, decoded from the bytes as `disassemble` writes it |
| `asm ADDR` | starts a block ("Assembling at HHHH: a line each, written as entered; an empty line or . ends."): each following console line is one source line, assembled at the block's address and written as entered (printed as above, a label as `HHHH  <name>:`), the address then past its bytes; an empty line or `.` ends it ("End of the block at HHHH."). A line that does not assemble is reported and refused, the lines before it stay, and the block goes on at the same address. While a block runs, every console line belongs to it |
| `asm undo` | writes back the bytes of the latest write that is still recorded ("Undone: HHHH-HHHH (n bytes)"); its listing lines take part again and its labels go. Without a record: "Nothing to undo." |
| `asm undo all` | the same for every record, newest first |

| Item | Rule |
|---|---|
| ADDR | an expression ([Expressions](#expressions): a symbol, `0x…`, a register), and `$pc`, the thread's PC; from 0 to FFFF. Qualifier words `key=value` may stand before or after it: the product's qualifier keys of a listing (Calc-U-1600: `bank=` on the Z-80 and the SC61860, `me=`, `pu=`, `pv=` on the LH580x), as the keys take them (`bank=3a`, `pv=1`). They go on the write (`DebugTarget::writeSelect`: a page bank of the Z-80, `me=1` the LH580x's ME1, `pu=`/`pv=` the PU/PV of the write, the other as the CPU has it now), not into the source; a key the thread's CPU does not have is refused "`<qualifier>` is no qualifier of `<target>`", one that never holds there with the target's reason |
| CPU | the frame's thread's (`frameId`): `sc61860`; on Calc-U-1600 `lh5801` (PC-1500), `z80` (the PC-1600's Z-80) and `lh5803` (its LH5803). `cpu=z80u` assembles the Z-80's undocumented instructions; any other CPU's name is refused "cpu=`<name>` is not the CPU of this thread (`<cpu>`)" |
| Source | in memory, `/repl/asm-N.asm`: `.cpu <cpu>`, every symbol of the session as `NAME = 0xHHHH` (the thread's live listings, ROM sources, symbol tables and earlier blocks' labels, in lookup order, the first of a name; only those without a qualifier, whose qualifier holds at ADDR now, or, with qualifier words, whose qualifier is among them; a name the lines define as a label is left out), `.org ADDR`, the lines. Assembled by cuasm (`cuasm_assemble`, formats `bin`, no debug info); the read serves only that source, so `.include` finds nothing. A name cuasm refuses as a symbol (a register, a reserved word, a name that is no cuasm name) is left out and the source assembled again (at most four times); it is not offered again in the session |
| Refusals (nothing written) | not stopped: "The machine is running; pause it to assemble into memory." (`asm undo`: "The machine is running; pause it to undo."); a line with `.org`: "asm writes at ADDR: leave out .org."; not assembled: cuasm's diagnostics as `output` (`important`) and "Not assembled; nothing written." (in a block with " The block goes on at HHHH."); more than one output file (`.bank`): "The lines make `<n>` files; …"; past FFFF. Before anything is stored, the target tells for each cell, without writing it, what a write would reach (`DebugTarget::cellKind`): memory (RAM, a memory module) is written; ROM or no memory: "HHHH[ (`<qualifier>`)] can't be written (ROM, or no memory there); nothing written."; I/O (a device's register: the PC-1403's display and latches, the LH580x's ME1 (`me=1`), the Z-80's ports, a 60-pin card in the PC-1500's ME0): "HHHH[ (…)] is I/O (a device's register); asm writes no I/O. Nothing written."; a target that cannot tell: "Whether HHHH[ (…)] can be written is not known without writing it; nothing written.". A memory module that still drops a byte has the bytes written so far put back: "HHHH[ (…)] did not take the byte (ROM?); nothing written." `asm undo` writes back under the same check |
| After a write | the event `memory`; the lines of bound listings whose bytes it overlaps (of a binding without a qualifier, or whose qualifier holds at ADDR now, or is among the qualifier words) go stale: lookups and line breakpoints pass them, the rest of the listing stays (a line breakpoint there moves to the next line with code); the breakpoints are resolved again. cuasm's warnings as `output` |
| Labels | the global labels a block's line starts with (`loop:`) are session symbols at the line's address (a binding of its own, with the write's qualifier) until the next launch; `asm undo` of the line takes them back. A one-line `asm` defines none |
| Records | one per write; dropped at a launch, `restart`, `<p>/reset`, `<p>/load` (Build & Load), a new machine, and where `<p>/apply` writes into their range |

## Launch configuration

The keys of a launch configuration and of a project preset's `debug:`
block are the product's (its attach keys). They may differ between the models of
a product, as the `bank` of a listing does; those of the model that the
configuration is for hold: its `preset`'s, else its `model`, else the running
machine's. The number rule and the keys the
VS Code extension adds are in the product's help (below).

## Products

| | Calc-U-1600 |
|---|---|
| Harness name `<p>` | `c1600`; alias `c1403` |
| Default port | 32168 |
| `DapProduct` | `app/SharpDapProduct`, for the SC61860 models over `sc61860/app/DapLoad1403` |
| Help (VS Code, launch configuration, `debug:` block) | [chapter 7](../products/calc-u-1600/help/07-debugger.md#the-debug-block-and-launch-configurations) |
| How the code is built | [Debugger-Internals.md](../products/calc-u-1600/docs/developer/Debugger-Internals.md), for the SC61860 models [Debug-Target.md](../products/calc-u-1600/sc61860/docs/developer/Debug-Target.md) |
| Listings | the debug info `cuasm --debug` writes (`X.dbg.json`, format `calcu-asm-debug` version 1, Calc-U-Asm `docs/syntax.md`): each line with bytes at its file and line, its bytes from the output's plain file (`outputs[].file`) at its load address, or from `data` in a record that came in a request ([In memory](#build--load)), the symbols from 0 to &FFFF; paths relative to the `.dbg.json` (`debugger/CuasmListing`); symbol tables: `.SYMBOLS:` tables (`HHHH name` per line, as `cuasm --sym` writes them) (`debugger/ListingSymbolReaders`) |

The keys a program, listing or symbol table takes go by the model
debugged: the configuration's `model`, else its preset's, else the running
one.

### PC-1500, PC-1500A, PC-1500D, PC-1501, PC-1600

| Item | Rule |
|---|---|
| `model` | any model of the product: the machine the session debugs on when no preset sets one up (set-up step 4, the clean start) |
| Threads | `LH5801` (PC-1500, PC-1500A, PC-1500D, PC-1501); `Z80 (SC7852)` and `LH5803` (PC-1600) |
| `cpu` | `lh5801`, `z80`, `lh5803`, the targets of that name; one the machine does not have: thread 1 |
| Qualifier keys | `bank` (Z80, "bank `<b>`": the page bank `0`–`7` at the address, page B's bank 3 as its ROM halves `3a` (P1-B3, port 3DH bit 2 = 1) and `3b` (P1-B3B, bit 2 = 0); a number or text), `me`, `pu`, `pv` (LH580x, "me`<n>`", "pu=`<n>`", "pv=`<n>`") |
| Refused qualifiers | a `bank` that never holds for the code it binds (`DebugTarget::qualifierRefused`): a plain `3` on page B, "Page B (4000-7FFF) has no plain bank 3: its two ROM halves are bank 3a (P1-B3, port 3DH bit 2 = 1) and bank 3b (P1-B3B, bit 2 = 0); give bank 3a or 3b."; `3a` or `3b` off page B. |
| Second space | the LH580x's ME1 (`#[a]`, `#HHHH`) |
| `slot` in `program` | `Bad "slot": not a key of "program": the loader places code by the machine's MODE, the program area TITLE selects, and the address. Set MODE / TITLE on the calculator first.` |
| ROM sources | Calc-U-SDK `machines/pc1600/disasm/{new,old}/` (Z-80: P0-B0 at 0000 `bank 0`, P1-B0 at 4000 `bank 0`, P1-B3 at 4000 `bank 3a`, P1-B3B at 4000 `bank 3b`, P2-B6 at 8000 `bank 6`; LH5803 C000), `machines/pc1600/disasm/ce1600p/` (4000 `bank 4`, `bank 5`); `machines/pc1500/disasm/a01`, `a03`, `a04` (LH5801 C000), `ce150` (A000 `pv=0`), `ce158` (8000 `pv=1`, LOW `pu=0`, HIGH `pu=1`: the halves of `CE-158.ROM`), on the LH5801 or the PC-1600's LH5803 (`app/SharpDapProduct`) |
| Documents made on the fly | on the Z80 with the page bank at the PC ("`4021 (bank 3a).asm`"); on the LH580x none |
| Instructions | cuasm's `lh5801` (PC-1500), `lh5803` and `z80u` (PC-1600: undocumented Z-80 instructions written as instructions); one instruction as the CPU runs it: the LH580x's even opcodes F8–FE are the undocumented `vej 0xF8` … `vej 0xFE`, a DD or FD before an opcode without an index form, or before ED, is one line with it (`.db 0xDD, 0xC9 ; ret`) |
| Starting command | the program loader's advice: `CALL` (with the plan's bank) for main-CPU code, `XCALL` for the PC-1600's LH5803 |
| Registers | as the CPU manuals write them, looked up in any case. LH5801/LH5803: `A`, `X`, `Y`, `U`, `S`, `P`, `T`, `PU`, `PV`, `TM`, the halves `XL`, `XH`, `YL`, `YH`, `UL`, `UH`. Z80: `AF`, `BC`, `DE`, `HL`, `IX`, `IY`, `SP`, `PC`, `AF'` (or `AF2`), `BC'`, `DE'`, `HL'`, `I`, `R`, `IM`, `IFF1`, `IFF2`, the halves `A`, `F`, `B`, `C`, `D`, `E`, `H`, `L`, `IXH`, `IXL`, `IYH`, `IYL` |
| Flags | in the Variables C, IE, Z, V, H (LH580x) and C, N, PV, H, Z, S (Z80); in expressions <flag>F: LH580x `CF`, `IEF`, `ZF`, `VF`, `HF`; Z80 `CF`, `NF`, `PVF`, `HF`, `ZF`, `SF` |
| Byte order of `w[a]` | LH580x high byte first, Z80 low byte first |

### The SC61860 models

| Item | Rule |
|---|---|
| Threads | `SC61860`, the only one |
| `cpu` | `sc61860` |
| `reset` | `none`, `reset`, `allReset` |
| Qualifier key | `bank` (listings and symbols, not `program`), a number from &00 to &0B, the ROM bank by the value that selects it (each model's: [the help's table](../products/calc-u-1600/help/07-debugger.md#the-sc61860-models)); written "bank 0x0a"; a breakpoint in such a listing is told "Only while bank 0x0a" and holds only while that bank is switched in at 4000–7FFF |
| `program` | `bin`, `listing`, `symbols`, `cpu`, `address`, `entry`, `after`, `cleanStart`, or in memory `debugInfo`, `debugInfoDir` in place of `bin`, `listing`, `symbols`, `address`; `bin` is what the program loader takes as machine code: headerless code, or a `CSAVE M` image (its address from the header) |
| ROM sources | Calc-U-SDK `machines/*/disasm/` (`app/SharpDapProduct`): PC-1403H and PC-1403 (`pc1403/disasm/pc1403h/`) INTROM at 0000, BANK08…0B at 4000 with `bank 0x08`…`0x0b`; PC-1401 and PC-1402 (`pc1401/`), PC-1421 (`pc1421/`), PC-1261 (`pc1261/`, named `PC1260-…`), PC-1350 and PC-1350J (`pc1350/`, both ROM versions) CPU at 0000, BAS at 8000; PC-1460 (`pc1460/`) INTROM at 0000, BANK00…03 at 4000 with `bank 0x00`…`0x03`; PC-1360 (`pc1360/`, both ROM versions) and PC-1475 (`pc1475/`) CPU at 0000, B0…B7 at 4000 with `bank 0x00`…`0x07` |
| Documents made on the fly | in 4000–7FFF of a model with ROM banks with the bank in now ("`5D97 (bank 0x0b).asm`"), elsewhere none |
| Instructions | cuasm's `sc61860` (`lidp 0x3C00`, `ptc 2, 0xE0F0`); a `dtc` right after the `ptc` that counts its table takes the table in (its entries and default: one line, its bytes) |
| Default load address | for headerless code, the lowest address of a listing line with bytes (comment and constant lines carry none) |
| Default entry | the listing's `ENTRY` symbol inside the code, else the load address |
| Starting command | the program loader's advice, `CALL &<entry>` in RUN mode (the code must keep BASIC off it, as the loader says, and return with RTN) |
| Registers | `A`, `B`, `I`, `J`, `X`, `Y`, `K`, `L`, `M`, `N`, `P`, `Q`, `R`, `DP`, `PC`, and the flags as registers `C`, `Z`; in expressions and `setVariable` in any case |
| Second space | the internal RAM, 96 cells (`#[a]`) |
| Byte order of `w[a]` | low byte first |
| Steps | step over counts CALL, CAL and PTC against RTN, so it steps over a far call of the ROM between banks |
| Pass-through code | on the models with ROM banks the ROM's switching between them (`ModelTables.cpp`, from the listings in Calc-U-SDK `machines/`): the CPU ROM's far calls, far jumps and fixed entry table, the `JP 40jj` they build in RAM, and each bank's jump vectors and far-call stubs from 4000 on. PC-1403 and PC-1460: 1D36–1FCF, FF8C–FF8E, 4000–40FF (the first bank, 08 or 00: 4000–420B). PC-1360, both ROM versions: 1283–12DA, 1A04–1A35, 1E80–1F75, FF0D–FF0F. PC-1475: 1380–13D9, 19D3–19E2, 1DFE–1E6E, 1E80–1FDE, FD7D–FD7F. The stubs of these two end at an address of its own in each bank. A step into a far call stops in the routine it calls, a step out of that routine right after the far call; *Step Into (Verbose)* stops at the stub. The models without ROM banks have none |
| History | the instructions run while the target checks (breakpoints, watches, a step), up to 32; none before the first stop |
