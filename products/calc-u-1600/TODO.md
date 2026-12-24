# TODO

The living backlog: known bugs, unbuilt features, and pre-release
obligations.

## Known issues

- **A watch sees only the first watched access of an instruction.** The
  library's `WatchSet` latches one hit per step, so further hits of the same
  instruction are not in the watch log, and a stop watch hit after a log
  watch hit in the same instruction does not pause. The library's watch hit
  also carries no cycles from the PC-1500/1600 yet.

- **Debugger: no breakpoints in a program at 8000-BFFF.** Such a program
  (extension memory S0, e.g. a CE-161 in slot 1) loads and runs, but the
  Debug Console says "<n> listing lines don't match the loaded bytes -- is
  the listing from this build?", every breakpoint is refused ("No code at or
  after this line in a loaded listing") and no source line shows. Seen with
  the Calc-U-SDK's `pc1600-program` template moved to `.org 0x80C5`.
  `SourceMap::verify` (called by `bindListing`, `core/Debug/ProgramLoader.cpp`)
  seems to read page C while the ROM has another bank in there. Naming the
  bank in the launch configuration avoids it (`"program": {"bank": 0}`),
  which the SDK's extension does for C programs only. Fix: take the bank from
  the load plan, or compare with the memory the loader wrote.

- **PC-1600 BASIC runs ~0.4-0.65% fast vs a real unit (MODE 0); cause open.**
  Measured from audio recordings (BEEP markers, ms precision; the recorder
  reads 0.22% slow, calibrated from the F-register whistle):

  | Program | Real | Emulator |
  |---|---|---|
  | A: `FOR I=1 TO 2000:NEXT I` | 6.275 s | 6.250 s (−0.39%) |
  | B: 100 scrolling `PRINT`s | 5.894 s | 5.869 s (−0.43%) |
  | C: A with sub-CPU interrupt masked (`OUT 53,&1F`) | 6.230 s | 6.190 s (−0.64%) |
  | D: A with all interrupts masked (`OUT 53,0`) | 6.011 s | 5.974 s (−0.62%) |
  | dampflok.bas, whistle 1→9 | 65.281 s | 65.229 s (−0.08%) |

  So a program with LH5803 calls, machine code and sound is within 0.1%,
  while the pure `FOR/NEXT` benchmarks A-D are not. C and D still carry
  ~70 T (~19 µs) per `FOR/NEXT` pass, i.e. a fixed cost per statement/pass
  rather than a percentage, with no sub-CPU involvement. A−C is 60 ms
  against the real 45 ms: the fitted sub-CPU response time is too long
  (see the timing-model item under "Code cleanup").

  **Ruled out**, all with interrupts off, emulator matching real within
  ±0.1–0.2%:
  - Opcode fetches from RAM and from every ROM bank the interpreter uses
    (page A, page B banks 0/3, page C bank 6).
  - Data and operand reads from all those ROM banks; RAM reads and writes
    at C000/DFxx/F5xx/FAxx.
  - `IN` from 18H/31H/59H; `OUT` to 31H/3DH (bank switching).
  - `EX (SP),HL`, CALL/RET, PUSH/POP; IX-indexed, `CB`, `ED`, `DD CB`
    instructions; `LDIR`, `RLD`/`RRD`, `DAA`, `ADC`/`SBC`, 16-bit adds,
    `EX`/`EXX`, `LD (nn)`, `INC`/`DEC (HL)`, ALU ops, JP/JR/RET cc.
  - An extra or unmodelled interrupt source: a NOP loop with EI and mask
    00H matches, and with the normal mask it matches too. The 64 Hz and
    0.5 s handler costs match (real A−D 264 ms vs 261 ms).
  - How the program got into memory (typed vs binary-loaded: identical).
  - The other bundled ROM set: "old" is a further 0.65% faster.
  - Work-area state the emulator never produces (F127H `ON TIME$` flag,
    F1CFH/F1D0H BASIC-interrupt check, F88DH/F88EH TRON): the ROM shows
    benchmark A takes the same path on both.

  Next: copy the FOR/NEXT arithmetic routine into RAM and time it there.

  MODE 1 (LH-5803) still needs a measurement with today's host pacing.
- **An empty slot in ME0 reads as a constant FFH; real hardware returns
  the last byte on the data bus. To decide.** ME1 already returns the last
  bus byte (`LH5803SharedMemory::readME1`). ME0 doesn't: PC-1600 MODE 0,
  CE-163F in Slot 2: `XPEEK&C5` returns 37 on a real unit and 255 in the
  emulator. In MODE 0 the Z-80 hands over with Port 31H = 06H (page C =
  bank 0, the empty Slot 1) and `P_MAPPRG` leaves it there, so the mapping
  is right. The LH5803's PEEK reads with `lda (u)` (rom1500 D997), opcode
  25H = 37: the floating bus still holds the opcode just fetched. Decide
  whether ME0 follows ME1 (last data-bus byte per CPU/bus, on both
  machines?) or keeps FFH. A change would reach every open-bus read, e.g.
  the RAM-sizing probes and the empty-slot checks in the tests.

## PC-1600 LH-5803 / SC-7852 interface

Background: Ref/CPU/PC-1600-LH5803.md §2a and §6.1,
docs/developer/PC1600-Core-Limitations.md (LH5803 section).

- **9400H trap decode (LHNMIO, SC-7852 pin 92).** Modelled as the opcode
  fetch at exactly 9400H with PU = PV = 1. The Service Manual says
  "94\*\*H"; open whether it is that one address or the step from 93FFH
  into 9400H, and whether port 30H b0 gates it. Hardware test in MODE 1
  without a CE-158: an LH-5803 routine `SPU`, `SPV`, jump to 9400H vs.
  9401H; again with `RPU`; again with port 30H b0 cleared. A marker byte
  written by C440H's path shows whether the NMI ran. Port 30H itself isn't
  modelled (writes are dropped), so a gate there can't take effect yet.
- **NMI edge vs. level.** The TRM (pin 15) reads like a level input; the
  core takes one NMI per request (edge) and the SC-7852 holds the request
  in a latch until the handler acknowledges at port 36H. A literal level
  input would re-enter the handler before that acknowledge (`ANI` at
  C491H), so the level must be gated somewhere; confirm where.
- **Trap path timing.** In the emulator the per-byte display mirror is
  free, so the trapped scroll (handler + full `LCD1500_ALL` redraw, ~28k
  LH-5803 cycles) runs about one character behind the untrapped one in a
  TERMINAL session. The real cost of the mirror, and what port 30H b0
  really switches (port 30H isn't modelled), are unknown.
- **LH-5803 maskable interrupt not driven.** The IF/MSK registers exist
  (ME1 F00BH/F00AH reach the SC-7852's ports 1BH/1AH), but nothing drives
  the LH-5803's MI input from them, from the SC-7852's LHMIO (pin 91) or
  from the PC-1500 peripheral IRQ (pin 80, "interrupt to the CPU (Z-80,
  LH-5803)"), and the LH5801 core has no FFF8H vector entry. Nothing found
  so far needs them; the CE-158 ROM polls its UART.
- **Port 34H (P_LHMSK2) not modelled.** rom1500 writes it through ME1
  A034H, but writes are dropped and reads give FFH, like 30H. Model it
  together with the LH-5803 MI path.
- **ME1 wait states** (LHWAIT: `**0*H` and 8000H–FFFFH of ME1) not
  modelled. IOE: the reference gives "`**00H–**0FH` or `8000H–0FFFH`";
  `PC1600BusDrive` reads the second range as 8000H–FFFFH (a likely typo
  in the reference) and asserts IOE for both. The ME1 card decode
  (`LH5803SharedMemory::readME1`/`writeME1`) offers the cards only
  8000H–FFFFH, so ME1 `**00H–**0FH` below 8000H never reaches them
  although IOE is asserted.
- **IN0–IN7 bit order.** The F.P.C. diagram (TRM p.264) puts the LH-5803's
  IN lines on the KIN net, but the photo doesn't resolve which IN goes to
  which KIN; INn = KINn is assumed. The TERMINAL menu's F4 decodes right,
  which fits, but one key is weak evidence. Check on the diagram or with a
  key test in MODE 1 (`INKEY$`-style ML via `ITA`).

## PC-1600 serial port

- **RS-232C / SIO connector mux.** PRIME (the PRIM select) is tracked in
  `TC8576F::rs232Selected()`; both connectors still share the one
  `SerialLink`, whose file is `calcu1600-rs232c.serial`. Split: SIO gets
  its own `calcu1600-sio.serial`, carrying data only while PRIME selects
  SIO; `calcu1600-rs232c.serial` then carries RS-232C only.
- Capture the exact on-wire `SAVE"COM1:"` framing from a real ROM trace
  (`c1600 serial rs232c capture`, with `trace`), and do one live
  round-trip against Sharp-Data-Exchange over the PTY
  (`c1600 serial rs232c link`).
- Follow-on: a localhost-socket transport (`SocketSerialLink`) so
  `OUTSTAT 0-3` and buffer-full RTS become effective end-to-end, for
  serial-only tooling to bridge via `socat`.

## PC-1600 loading

- **`CLOAD` with a CE-150 in MODE 1 and no cassette** is not seen as a wait for a tape (`idle-state`: `waits: no`; `yes` with the CE-1600P), so a preset may wait until its timeout.
  `PC1600Machine::noteTapeWait` knows only the CE-1600P's loader; note the CE-150 ROM's wait on the LH5803 as the PC-1500 does.
- **The open questions of the load/save matrix**
  ([Ref/Storage/PC-1600-Load-Save-Matrix.md](https://github.com/tinue/PC-1600-Ref/blob/main/Storage/PC-1600-Load-Save-Matrix.md) §6), to be discussed:
  `INPUT#-1` in MODE 1 through the CE-1600P (the ROM allows it,
  the TRM doesn't); `SAVE`/`LOAD "CAS:"` in MODE 1; CE-150/CE-158
  `PRINT#`/`INPUT#` in MODE 0.
- **CE-158 on the PC-1600 (MODE 1): `SETDEV KI` + `INPUT` reads the
  keyboard, not the CE-158's UART** (`SETDEV PO` and `RINKEY$` work,
  `ce158_tests.cpp`). Trace where the PC-1600's `INPUT` picks its device
  (native KI flag F14EH b0 vs. the CE-158's own hook), then check on the
  real unit.
- **Fast loader limit for CE-158 BASIC in MODE 1.** The ROM's `CLOAD`
  takes up to MEM + 1 (the end mark lands one byte past the user area, as
  on the PC-1500); the loader stops at MEM − 2, the native `LOAD` limit,
  so it refuses MEM − 1 and MEM. Decide whether a CE-158 file in MODE 1
  gets `CLOAD`'s limit.

## The SC61860 models (PC-1403H, PC-1403, PC-1401, PC-1402, PC-1360, PC-1421, PC-1261, PC-1460, PC-1350)

Paths are relative to `sc61860/`.

- **A PC-1403 WAV as a program file** (Load Program…, `program:`): libsharpdx decodes PC-1403 tapes now (`sde_wav_decode` gives the `.tap`); `ProgramFile` still classes a WAV as Other.
- **`c1600 save-basic` of a merged program** writes the blocks' lines as one listing; line numbers may repeat.
- **CLOAD vs the loader** (reported, not decided): CLOAD of an ID 70 file onto a protected program clears only FF14 b5 and leaves FF09–FF10, the loader zeroes them; CLOAD sets FF13 b2, the loader does not.
- **Headerless code without `address:`** was refused at run time, not read time (not re-checked).
- **`tests/program_loader_tests.cpp`, `modeKey`**: the comment says "from RUN after the boot", but the machine is in CAL there.
- **A file alone** is classified with the PC-1403's BASIC.
- **`eject: floppy-y`** is refused ("takes floppy or cassette."): the check (`library/media/PresetMedia.cpp`) knows the model's media places only, Y: is the CE-140F's. Accept the peripherals' places too.
- **`sync-clock:`** is accepted and does nothing, as the machine has no clock, and the log says it was set: refuse it as Calc-U-59 does (`PresetRules1403.cpp`, `applies`), best before a 1.0.
- **PC-1421: no faceplate in the apps**: `build_svg.py`'s 1421 top row is wrong; the other symbols' bits need the display photo.
- **PC-1421: no financial keywords**: libsharpdx has the dialect since 1.3.0 (`SDE_DEVICE_PC1421`); `kPc1421Basic` (`core/Program/ProgramMemory.hpp`) still uses the PC-1401's and refuses them.
- **PC-1421: clock 256 000 cycles/s** is from Wikipedia only; check against a real 1421's BEEP.
- **PC-1261, PC-1460: no BASIC listings**: libsharpdx has their dialects since 1.3.0 (`SDE_DEVICE_PC1261`, `SDE_DEVICE_PC1460`); give `kPc1261Basic` and `kPc1460Basic` (`core/Program/ProgramMemory.hpp`) their `device`.
- **PC-1261, PC-1460: `.machine`**: cuasm 1.2.0 has the names (`pc1261`, `pc1460`); check that a source with them loads here, and say so in the documents.
- **PC-1460: clock 256 000 cycles/s** is taken from the PC-1403; check against a real one's BEEP. Its 15-pin serial port has no peer.
- **PC-1261: not in the apps**: `sc61860/faceplate/build_svg_1261.py` draws its faceplate, its pictures are not generated yet (`build.sh`); the apps lack a dot grid of two lines of cells (`shell::DotGrid`, `faceplate::DotGrid`), a faceplate switch of four positions (`shell::FaceplateSwitch` has two) and its table in `keys.py`.
- **PC-1460: no faceplate in the apps**.
- **PC-1261, PC-1460: no INSPECTOR views**.
- **PC-1261, the slide switch on its faceplate**: each mouse click moves it one position, OFF, RUN, PRO, RSV and back the same way; only the click switches the machine on and off. Tab and Shift+Tab (`KeyboardMap1403`) are MODE and SHIFT MODE, which do nothing at OFF.
- **PC-1350: not in the apps**: its faceplates are drawn (`pc1350.webp`, `pc1350jp.webp`); missing are its table in `keys.py`, the switch overlay and segments' art, INSPECTOR views, and how the apps choose the Japanese model (`Pc140xMachine::kExportLink`, a switch of the harness).
- **PC-1475: not emulated**: `sc61860/faceplate/build_svg_1475.py` draws its faceplate, its pictures are not generated yet (`build.sh`); missing are the machine in the core, and in the apps a dot grid of two lines of cells (as for the PC-1261) and its table in `keys.py`.
- **PC-1350: ROM version 0**: `fetch_roms.sh` fetches its BASIC ROM (`PC1350V0-BASIC.bin`) and the debugger places it, but no model runs it (as the PC-1360's version 2).
- **PC-1350: not wired**: a program module or extension ROM at 8000 (FO b0, 77FF b7), the 15-pin serial port.
- **PC-1360: ROM version 2**: `fetch_roms.sh` fetches its banks (`PC1360V2-BANKn.bin`) and the debugger places them, but no model runs it: a ROM version choice (preset, Machine menu) is missing.
- **PC-1360 debugger**: the step-through regions (`Sc61860Debugging::passThrough`) know the PC-1403's and PC-1460's ROM addresses, none of the PC-1360's.
- **PC-1360: the serial port** (PORT U b1-b3) is not wired.
- **INSPECTOR, step 3**: variables (A–Z/A$–Z$, the array chain, M, the last answer); the FOR/GOSUB stacks as line numbers (and the line of FF65); a named internal-RAM view.
- **Internal RAM has no memory reference in VS Code** (no Hex Editor); only typed (`#[a]`).
- **No machine-state capability**: no state save; the POWER switch position is not kept.
- **Two counters in lockstep**: `Sc61860Machine::ticks_` and `Sc61860Board::clock_`; choose one now that the 11-pin port exists. A state save must restore both.
- **The wake after POWER ON** (BRK assumed).
- **Pasted text at MEMORY ALL CLEAR** waits while BUSY.
- **Keys right after ENTER** there: a 60 ms press is dropped up to ~190 ms after ENTER's release, while `idle-state` says "takes keys" from ~175 ms (`isKeyReady` counts a key-scan call as ready).
- **A fast double click on POWER** sends the old position twice.
- **A preset reading the display** shortens the next frame's duty window.
- **One raw frame** after state-restore.
- **The WAIT0 level** depends a little on the frame rate.
- **One exponent** cannot be both linear above 10 % and cleared within 0.5 s (the user's call).
- **Faceplates**: the model → layout group mapping is repeated (`build.sh`, `keys.py`, `kFaceplates`, `layoutFor`, the tests); `build_svg.py --segments` still says "segments"; `build_svg_1600.py:60` names a non-existent `kP16BackgroundRgb`.
- **Per-step costs**: `Sc61860Buzzer` divides while a tone sounds; per-step `xin(0)`/tap work in `Sc61860Board::elapse`; `Board1403` steps every device on each ACK poll.
- **Tests**: `CalcU1600Sc61860TraceReader` overlaps `CalcU1600Sc61860RomDevRun`; one app-session fixture could serve `dap_tests` (`Fixture`) and `app_layer_tests` (`Rig`).
- **Watches** (unverified): log watches stop the advance per hit; `Sc61860::Reported` may count read marks twice in ADN/SBN/ANMA….
- **Copy Screen** is disabled: the size of their displays in mm is not known (PC-1403-Ref has none).

## Expansion connectors

Each plug is numbered by its real contacts: 40-pin cards decode `PinState`,
60-pin cards decode `SystemBusPins` (`Contact60`). There is one `SystemBus`
per machine; on the PC-1600 both CPUs drive it (`PC1600BusDrive`).

- **PC-1600 slot pin 2 (PVIN) reads low; a real unit ties it to VCC on
  both slots (measured).** `MemorySlotConnector` leaves it deasserted. No
  bundled card decodes it, so nothing breaks today; drive it high in the
  slot pin state.

- **40-pin connector: model DME0 and ME1 cycles instead of the shortcut
  (low priority, research-enabling).** No real module is known to use ME1;
  the point is a hardware-faithful bus, so a hypothetical or modern module
  that ignores DME0 behaves as the real one would.
  - **Hardware** (TRM chip-select circuit): the mainboard's Y0 (0000-3FFF)
    and Y2 (8000-BFFF) come from the TC40H139F half that is *not*
    ME-qualified, so they also assert on ME1 cycles. The S strobes come
    from the '138 with G1 = ME0, so they never assert in ME1. The 40-pin
    plug has no ME1 contact; its only ME signal is pin 6 = DME0 (ME0 with
    WAIT timing, treat as ME0). A Y0/Y2 module is ME0-only if it gates on
    DME0, and answers in ME1 too if it doesn't. Known modules: CE-151 (S
    strobes only); CE-155/CE-159 (Y0 chip gates on DME0); CE-161
    (on-module TC40H138FP with G1 = DME0, G2A = Y0, A/B/C = AD11-13; G2B =
    power-up lock, see docs/developer/CE-161-Program-Module.md); CE-163F
    (measured: ME0 only). Unknown: CE-1638, CE-502B.
  - **Why it works today:** `PC1500Memory::readME1` / `writeME1` /
    `debugPeekME1` offer ME1 cycles to the 60-pin `SystemBus` only, never to
    the 40-pin `ExpansionConnector`. That equals "every 40-pin module gates
    on DME0", which is true for every module whose circuit is known.
  - **Where it fails:** a 40-pin module that ignores DME0 (a raw-Y0 design,
    a modern module, possibly the CE-1638 / CE-502B) would answer in ME1 on
    real hardware but stays silent here. And no card can express a DME0
    condition today: neither connector drives pin 6
    (`PC1500SignalDecode::basePinState`, `MemorySlotConnector::decode` /
    `remapPins` / `readInBank` / `writeInBank`), and `resolveSignalPin` has
    no name for it.
  - **Plan:**
    1. PC-1500: `basePinState` gets an ME0/ME1 flag. Set pin 6 (DME0) on
       ME0 cycles. On ME1 cycles assert Y0/Y2 as usual, assert no S strobe,
       leave pin 6 low (`ExpansionConnector::decode`).
    2. `readME1` / `writeME1` / `debugPeekME1`: after the 60-pin bus, offer
       the cycle to `m_expansionConnector` before falling back to open bus
       (FFH).
    3. `resolveSignalPin`: `DME0` -> 6 for the PC-1500 / PC-1500A
       terminologies; `MREQ` -> 6 for both PC-1600 slots.
    4. PC-1600: `MemorySlotConnector` drives pin 6 (MREQ) on every slot
       memory cycle: `decode()`, `remapPins()`, the bank-addressed host
       accesses. Not on the Port 28H `ioWrite` (an I/O cycle). **Required:**
       a PC-1500-terminology card that checks DME0 sees contact 6, which in a
       PC-1600 slot carries MREQ; without step 4 the CE-155 / CE-161 /
       CE-163F would vanish from the PC-1600 slots. LH5803 ME1 cycles never
       reach the slots (they are IORQ), so nothing else changes there.
    5. Card files: add `- signal: DME0` to the Y0 terms of `ce155`
       (Y0 chip only; its S-strobe chips need nothing), `ce161`, `ce163f`.
       Leave `ce1638` / `ce502b` without it until their circuits are known,
       and note that in the files.
    6. Tests: PC-1500 + CE-161/CE-155: `PEEK#` in its window reads FFH;
       a test card without a DME0 term answers in ME1; PC-1600 Slot 1 +
       CE-155 still loads its full 8 KB; the CE-150 / CE-158 demos
       unchanged.
  - **Open assumption:** "asserted" on contact 6 means a memory cycle on both
    machines (DME0 / MREQ). The CE-155 working in a PC-1600 Slot 1 supports
    it; the polarity of the slot's MREQ contact isn't recorded in the
    research.

- **Connector signals not emulated (besides DME0/MREQ and PVIN above
  and the hardware questions below).** Source: Ref/Expansion/PC-1500-Connectors.md
  §2.1, §2.2 and Ref/Expansion/PC-1600-Connectors.md §4.0-4.3. Power, ground, NC and the unused PB0/PB1/PC7 are
  left out; RD/WR, R/W and OD are implicit in the read/write calls. None
  of these is used by a bundled card or by the firmware paths we run, so
  nothing breaks today; each would matter for a card that uses it.
  - **INHIBIT / INH** (PC-1500 40-pin 15 and 60-pin 25; PC-1600 60-pin 25,
    both slots 15). No card can drive it and neither machine asks for it:
    the internal ROMs always answer. On the PC-1500 a card pulling it low
    suppresses the system ROM. On the PC-1600 INH suppresses the internal
    ROMs CS001/CS123 (a module overriding internal memory, e.g. a CE-1620M
    EPROM), and its polarity is
    reversed (TRM §7.2.2: INH *high* inhibits; it is the ROM's active-low OE,
    tied low by default; not reconciled with a second source). **Plan:** a
    card capability that drives the pin (a level per card, OR'd on the
    chain, without RTTI), asked by `PC1500Memory::resolve()` for the system
    ROM and by `PC1600Memory::resolveConst()` for the CS001/CS123 ROMs
    (which pages/banks those are needs the research), then a test card. **Before fixing:** settle the polarity and
    which ROM banks INH covers.
  - **Interrupt request lines.** PC-1500 60-pin 30 (INT, to the LH5801);
    PC-1600 60-pin 9 (INT1̄ = SC7852 pin 82, "interrupts from PC-1600
    peripherals", IM2 cause 1) and 30 (IRQ). No card can raise one.
    Today the firmware polls: the CE-158's interrupt-ID register reads 80H
    ("none"), and the CE-1600P's key-interrupt enables (port 81H) aren't
    modelled. **Plan:** an interrupt-source capability
    (level per card, OR'd on the chain); PC1500Machine feeds it to the
    LH5801's INT, PC1600Machine to the SC7852 interrupt logic as cause 1
    (PC-1600 INT is a level). Needs a card that uses it (CE-158 receive
    interrupt, CE-1600P paper-feed key) to be worth it.
  - **WAIT lines.** PC-1500 60-pin 26 (WEX, external WAIT) and 28 (W1, WAIT
    condition input); PC-1600 60-pin 28 (WAIT). A card can't stretch a
    cycle; every card access takes the CPU's normal cycle. Only affects
    timing (a slow peripheral, cycle-exact measurements). On the PC-1500,
    WEX together with S6 also forwards a peripheral's interrupt to the I/O
    port (Memory/PC-1500-Address-Decoding.md, S6 · WEX); not modelled either.
  - **PC-1600 RSTE** (60-pin 13): an external reset line, direction and
    use not documented in the research. Not modelled.
  - **BFO / φOS** (60-pin 50/51, both machines): the VCC-on output and the
    CPU-phase clock. Cards are clocked from emulated time instead
    (`advanceCassette()`, the cards' own T-state counters), and attach /
    detach happen only with the machine off. Matters only for a card that
    counts φOS or watches BFO. Related, PC-1500: BF0 (reset by OFF) gates
    the whole chip-select tree; while it is reset no select asserts. The
    emulator makes no bus accesses while off, so it is moot today.

**Hardware questions (the drive leaves these contacts inactive):**
- **Does the CE-1600P's I/O decode see LH5803 ME1 cycles?** While ELH̄ is
  asserted, IORQ carries the LH5803's ME1, so an access such as ME1 D070H
  puts 70H on A0-A7. The SC7852-side cards ignore every ELH̄ cycle. The
  Service Manual documents that for the ROM select CSNO; for IO7N and
  80H-83H it is assumed. This decides whether a CE-158 (registers at ME1
  D000-D3FF, interrupt ID at DE00-DFFF) and a CE-1600P can share the
  bus. **Before fixing:** probe IO7N (CE-1600P gate array pin 42) on a
  real unit while a MODE 1 program does `PEEK#` at an ME1 address with low
  byte 70H.
- DME0 (56) on Z-80 cycles, M1 (10) on memory cycles, PT/PU/PVOUT on I/O
  cycles: not documented. A logic probe on the 60-pin plug while stepping
  Port 31H through the page-1 banks would also confirm the PT/PU/PVOUT
  bank decode (Ref/Expansion/PC-1600-Expansion-Bus.md §1).
- The PU drive handover between the SC7852 and the LH5803 (one shared line)
  is not measured.

## Cassette

- **PC-1600 MODE 1: `CLOAD` of PC-1500 tapes through the CE-1600P.** The
  reader (`CM1500BIT`, bank 5 62BDH) writes F (17H) = 01H, resets the
  divider (14H) on each input edge and times the bit against MSK 1AH b7.
  On the PC-1500 that bit is CL1, wired to the G-register serial clock
  (CL0). But no PC-1600 ROM bank writes G (19H), and Baum's Appendix 6
  names 1AH b7 "RD". **Before fixing:** find what drives 1AH b7 on the
  SC-7852. Candidate: the FX clock (F = 01H, phi/128 = 2539 Hz), which
  would make the timer one PC-1500 "1" half cycle. Real-unit check: a short
  machine-code loop doing `OUT (17H),01H`, `OUT (14H),A`, then counting
  `IN A,(1AH)` b7 toggles for a fixed number of loops, with and without
  F = 00H. Today `PC1600Memory` runs the block as a PC-1500's
  (`LH5811Serial`: 14H divider reset, 19H G, and 1AH b7 reads CL0), so
  with G never written b7 stays low and `CLOAD` waits for ever.
- **Real-hardware cross-check:** `CLOAD` an emulator `CSAVE` WAV on the
  real units (PC-1500 + CE-150, PC-1600 + CE-1600P).

## Announcement

Calc-U-1600 barely shows up when people (or AI assistants) search for a
PC-1500 or PC-1600 emulator: search engines rank by inbound links, and
almost nothing links here yet. 1.0.0 came out on 2026-12-08, and its page
is https://calc-u.org/1600/.

**Groundwork** (needs indexing time)

- [ ] Set the site as the homepage field of the repository `tinue/Calc-U`.
- [ ] Register the site with Google Search Console and Bing Webmaster Tools
  (Bing feeds several AI assistants).
- [ ] Social preview image (repo Settings ▸ Social preview).

**Then**

- [ ] Announcement post with screenshots: HP Museum forum ("Not HP
  calculators"), VCFed forums, r/retrocomputing, r/emulation,
  r/calculators; Show HN.
- [ ] Emulator lists: Emulation General Wiki, "awesome emulators" lists on
  GitHub.
- [ ] Wikipedia Sharp PC-1500 / PC-1600 articles: propose on the talk page
  (conflict-of-interest rules), don't add it yourself.
- [ ] Ask Sharp fan/collector sites with emulator link pages to add it.
- [ ] Package managers: Homebrew cask, Flathub or AUR, winget.
- [ ] Short YouTube demo (e.g. PC-1600 plotting on the CE-1600P), linked
  from the posts.

## Web client

See docs/developer/App-Layer.md and Web-Client.md.

- **Web documentation**: a user-guide section for the web (README has a
  short one) and a parity table (Calc-U-59 style).
- **Check on a real iPad**: touch, two-finger SHIFT + key, install from
  Safari, persistence after closing the app, audio.

## Feature ideas

- **More models:** ROMs at hand, not emulated yet: PC-1250/1251/1255;
  PC-1245; PC-1253; PC-1350; PC-1425; PC-1450; PC-1475; PC-2500.

- **The ROM version of a run in the test driver** (OLD/NEW, A01-A04),
  chosen by version rather than by path, for the external tester's suite.

- **PC-1500 RAM disk on a CE-1638 / CE-163F card**, software only (a
  driver loaded once over the CE-158).

- **LCD text: the kana set.** No font that the parser reads has katakana
  yet, so they come out unparsed. On the PC-1500 they come from the second
  character set at (KATACHAR) when KATAFLAGS enables it (`CHAR_2_ADDR_4`,
  EE5AH). On the PC-1600 they appear in PC-1500 mode (LH5803 ROM
  `KANA_LCD` C700H for 80H–D8H, `KANA_LCD_D9` C6BDH for D9H–E5H). Copy
  Screen's mapping is ready: `jisX0201Kana()` in
  `core/Display/LcdCharsets.hpp` (A1H–DFH → U+FF61–FF9F). Check first
  whether PC-1600 MODE 1 text parses at all: `PC1600LcdText` reads only
  bank 6's 6x8 font, and no test covers PC-1500-mode text.

- **Sub-CPU F-pin tones: key click, `ALARM$` beep, wake-up beep, hour
  signal** (deferred until measured). The sub-CPU's F output drives the
  buzzer for SBEEP (IOCS 01H, key click with `KEY` click on), the 1 s
  `ALARM$` beep, the wake-up beep (SWPON bit 2) and the hour signal (SWPON
  bit 3). No source gives frequency, length or waveform. Record each on
  the real unit with the calibrated iPhone recorder (as for the BEEP
  measurements): key click; `ALARM$` a minute ahead; `WAKE$(0)` a minute
  ahead after `POWER OFF`; the hour signal if SWPON bit 3 can be set from
  BASIC. Then drive `PiezoSampler` from a modelled F output
  (`PC1600SubCpu`, `PC1600Memory::updateBuzzerLine()`).
- **Sub-CPU commands still unnamed** (IOCS 0CH–0FH, 1BH, 1FH, 26H, what
  1CH/1DH mean, the LH-5803's DCH): see [Ref/CPU/PC-1600-SubCPU-LU57813P.md](https://github.com/tinue/PC-1600-Ref/blob/main/CPU/PC-1600-SubCPU-LU57813P.md) §8.
  Known from the ROM: 1EH is the port-mode select (F12CH b0 analog input,
  b1 external keyboard; `ON ADIN`, `KEYSTAT`), 16H/17H are the external
  keyboard, 1CH/1DH come from `SINIT`. The rest have no caller in the
  system ROMs, so only real-unit tests can name them.

- CE-158 together with the CE-1600P. The real CE-1600P has its own
  connector at the back (like the CE-150), so both can be attached at
  once; today `PC1600Machine::attachCE1600P`/`attachCE158` detach each
  other and the preset parser rejects the pair. Both sit on the one
  60-pin `SystemBus`. Blocked on the IO7N question in "Expansion
  connectors".
- Allow viewing a memory module's or diskette's binary file contents in the
  INSPECTOR, without having to save them out first. Disk Areas / Dump ▾
  already show where a RAM disk sits, its boot sector and its raw bytes;
  what is missing is the directory and the files. For memory modules this
  means the disk part (the RAM-disk filesystem), not the RAM-extension
  part. For a floppy side, the vendored libsharpdx has
  `sde_disk_list` / `sde_disk_get`, which decode the directory and files
  (BASIC as a listing) from the in-memory image; only the CE-140F uses them
  (`FloppySideVolume`), the INSPECTOR doesn't.
  libsharpdx has no RAM-disk API, so modules need a decoder of their own.
- **Debugger: manual checks in VS Code** (the automated side passes:
  CalcU1600CoreTests, `tools/run_tests.sh calc-u-1600` at the repository root, `tools/dap_smoke.py`). With a current
  app build: the disassembly view (current instruction, instruction
  breakpoints); the *Banks* scope under *Registers*; a ROM configuration
  stops with reason `entry`; dynamic configurations are listed and F5
  works without `launch.json`; the build-task problem matchers resolve
  absolute paths; *Create Debug Project…* in a real folder, including the
  `launch.json` merge; Restart after an edit; the RENUM template
  (breakpoint in `RENFIX`, `boot: debug` stops in `INIT`).
- **Step through bank switching**: a `DebugTarget::passThrough` for the
  1600 as the 1403 has (the RST 18H bank jump at 0A92H and others; ranges
  from the PC-1600/PC-1500 listings); then Step Into (Verbose) applies.
- **BASIC-level debugger** (line breakpoints, step by statement,
  variables). Not started. First the ROM research (statement boundary,
  current line, variable/stack layout per interpreter, each confirmed by a
  probe), then a layer on the existing `DebugTarget`, one thin slice
  first.
- **Create Debug Project…: templates for slot-module ROMs** (PC-1500
  module, PC-1600 S1/S2): a placeholder `.module.yaml`, a preset with
  `slot-N: { file: … }`/`slot-N-rom:` and a hello-world `.asm`. Needs the correct
  module header per machine first (help/07-debugger.md, "ROM modules in a
  memory slot").
- **PC-1600 auto power-off control.** No Settings toggle to suppress APO
  (the ROM's `KEYWK3` F07BH bit), and no OFF/ON control beyond the
  faceplate keys.
- **Pick up outside changes to an inserted floppy: a `dirty` key**
  *(adds a key to the floppy format)*. Today an `sde put` while
  the disk is in the drive is overwritten at the next autosave; the rule
  is "eject first" (`docs/formats/media.md` §2.3 at the repository root).
  Idea: a new optional top-level key `dirty` (boolean) in `.floppy.yaml`.
  A tool that writes the image (sde) sets `dirty: true`. The emulator
  checks the inserted disk's file periodically; when it finds
  `dirty: true` it unloads the floppy, writes the file back without the
  key, and loads it again. Rules:
  - **Written only when dirty.** `dirty: true` or no key at all; a clean
    file never carries `dirty: false`. The reader accepts `false` as clean.
  - **`format-version`** is 3 today; whether an added key needs a new one
    is to decide.
  - **Conflicts: the emulator wins.** If the emulator has its own writes
    to the disk that aren't saved yet when it finds `dirty: true`, it
    doesn't reload: its autosave writes the image as usual (without the
    key), and the outside change is lost.
  - **Templates can't be dirty.** `dirty` together with `template: true`
    is a parse error.
  Work:
  - Format: `dirty` in `parseFloppyFile`'s key list (`library/media/Floppy`; with
    the template check) and `formatFloppyFile`, the canonical key order
    and the key table in `docs/formats/media.md` §2.1.
  - Emulator: a cheap periodic check of the inserted disk (mtime first,
    then the header only, not the 1 MB of sector hex) and the
    unload/clear/reload of the floppy place (`core/Machine/SharpMediaPlaces`,
    the library's `DiskPlace`, with its media part), skipped while an
    autosave is pending.
  - Sharp-Data-Exchange (separate repo): `sde put`/`del` set `dirty: true`
    (and refuse a template), and libsharpdx's reader accepts the key.

## Documentation and checks

- **`pc1600-module-class`** is checked when a module file is read (`core/Connector/MemoryCardDefinition.hpp`) and used by nothing after it: check it against the module header bytes (`docs/formats/modules.md`), or drop the field. With `initial-content` it also takes any word: check it against the known classes, best before 1.0.
- **Help chapter 10** holds a second copy of the module definition format (`help/10-module-definition-format.md`, `docs/formats/modules.md`): keep one source.
- **Help: an Installing chapter and an FAQ** are missing.
- **Help picture names** carry other chapters' numbers (e.g. `05-name-and-save.png` in chapter 4): name them by their chapter.
- **Test driver names**: `card()`, `cardimage`, `read_card` in Calc-U-SDK's test kit (`python/calcu_testkit/pc1600/`) use a word the glossary avoids; name them by module.
- **Test driver `app_save_folder()`** (Calc-U-SDK `python/calcu_testkit/session.py`) differs from `library/settings/Paths` for `~` alone, an empty `APPDATA`/`XDG_CONFIG_HOME` and Windows without `APPDATA`.
- **`c1600/apply` (edit and continue)** has no test in this repository; cuasm assembles LH5801/Z80 now, so it can be tested.
- **`harness_page_b_banks_3a_3b`** (`tests/harness_tests.cpp:282`) samples the idle PC and checks 3b only if it happens to stop there; a deterministic one needs ROM code at 4000 of known behaviour.
- **F055H/F05BH**: PC-1600-Ref `Storage/PC-1600-Filesystem.md:406` calls them the RAM-disk size; the INSPECTOR reads them as the RAM outside the disk, and FORMAT caps the disk at 8 × the first bank; unverified in the ROM.
- **`roms/CE-502B.module.yaml`**: other checkouts keep the file under its earlier name until `fetch_roms.sh` runs there again.

## Code cleanup backlog

Refactors and internal costs, not user-facing bugs. Take them when the
area is next touched; entries marked *(behaviour/timing)* change what the
emulator does and need a deliberate check. Entries with a **Before
fixing** step need that analysis first. A fix that only moves the cost
somewhere else doesn't count.

- **Host drive: small leftovers in `HostDirectoryDrive.hpp`.** A wildcard
  `doRename` calls `findOne()` (a folder listing) per matching file; check
  collisions against one name set instead. `doCreate` lists files, then
  directories: one pass could collect both. `doWrite` stats the file again
  after writing to decide on `resize_file`; the size before the write
  already tells.
- **PC-1600 LCD / sub-CPU timing model** *(behaviour/timing)*.
  `PC1600Display::kBusyClocks = 4` and the sub-CPU's response
  (`PC1600SubCpu::kResponseMicros = 1632` plus the CPC's DSTB delay)
  were both fitted to real-unit benchmarks while the BASIC-speed residual
  is still open (see the "PC-1600 BASIC runs ~0.4-0.65% fast" known
  issue), so each may partly compensate for it.

  **LCD half.** The HD61102 datasheet (Hitachi *LCD Controller/Driver LSI
  Data Book* U74, 1989, printed pp. 261–290; local copy
  `PC-1600/Hitachi_HD61102_1989.pdf`, HD61203 alongside) bounds the busy
  time at **1/fCLK ≤ T_BUSY ≤ 3/fCLK**, where fCLK is the φ1/φ2
  frequency. From the Service Manual's key circuit diagram (printed p. 43):
  CK0 (CN1-40) drives the HD61203's CR pin with R and C open (external
  clock), and M/S = VCC (master), FS = GND, DS1 = GND, DS2 = VCC (1/64
  duty). The HD61203 datasheet gives fosc = 215 kHz at FS = GND and
  fosc = 2 × fφ, so fCLK = 108.3 kHz and the bound is 9.2–27.7 µs. The fit
  (busy until the 4th CK0 edge = 3–4 CK0 periods = 13.8–18.5 µs, ~2 φ
  cycles) is inside it.

  Datasheet behaviour left out because it moves the fit. The scroll/copy
  routine (bank 6 `8A2C`/`8A66`) reads 4 bytes and writes 4 per column, so
  apply these only together with the re-fit, against the scrolling-PRINT
  benchmark:
  - Busy after data *reads* as well. The ROM busy-waits before every read
    (`8AA2`), which is consistent with this.
  - Busy phase-locked to φ: end on the 2nd φ edge (2–4 CK0 periods)
    instead of the 4th CK0 edge.
  - Instructions and data writes ignored while busy (only Status Read is
    accepted). The ROM always polls, so only user ML that doesn't would
    notice.

  **Sub-CPU half.** The response time comes from the 0.5 s ISR's commands
  (A2H, A8H, A3H) but is applied to every sub-CPU command (clock, IOCS,
  the power-off byte). Its value fits an ISR that does its full work every
  other tick; the ISR does it every tick, and A−C comes out at 60 ms
  against the real 45 ms, so the per-command time is too long. Of
  the total, 27.7 µs is the CPC's own DSTB delay (modelled from PR2/PR7);
  the sub-CPU's share is `PC1600SubCpu::kResponseMicros`. First find the
  BASIC-speed residual (the known issue), then re-fit once against
  A−C = 45 ms; consider a per-command response time. Verify with the
  scrolling-PRINT benchmark.
- **The debugger may parse the project preset twice per session action.**
  Attach, restart and Build & Load may parse the preset in
  `effectiveConfig` (`library/dap/DapConfig`) and again in the library's
  `load-preset`, each time re-reading every `program: file:`. One parse
  per clean start is deliberate, two isn't. Check whether it still happens
  before fixing.
- **PC-1600 module window base: follow the ROM's probe, not the image
  size.** `PC1600ProgramPlacement.cpp` (`windowContent`/`windowBase`) and
  `pc1600SlotGeometry` (`PC1600MachineCodeLoader.cpp`) take the base as
  &C000 minus the card image's (bank) size. The ROM's module map (rom3b
  67B2-6892) instead takes the first of 8000H / A000H / B000H in Slot 1,
  8000H / A000H in Slot 2, where `MEMORYCHK` finds RAM, and always runs the
  area to BFFFH. Both give the same base for every real and bundled
  module (4 KB B000H, 8 KB A000H, 16/32 KB 8000H); they would differ only
  for a module that never existed (e.g. 12 KB at 9000H: ROM A000H, loader
  9000H). Odd banks (2nd half of a 32 KB module) are mapped at 8000H only
  (`SMAPPAIR` 6898H). Low priority, no behaviour change for existing cards.
  Fix: probe the three bases through the slot pins like the ROM
  (`pc1600LoadState`'s `bankRamPages` already scans what the pins answer)
  and drop `SlotGeometry::imageSize`/`bankSize`; the
  `windowContent(g) < 0x1000` check becomes "no RAM at any base".
- **The PC-1600 loaders route page C / page D themselves.**
  `PC1600BasicLoader.cpp` (`writeAt`) and `PC1600MachineCodeLoader.cpp`
  each pick slot bus vs. `debugWriteInternalRam(addr - 0xC000)` (the
  BASIC loader per placement segment, the machine-code loader also
  splitting at &BFFF for the run-on); `MachineCodeFile.cpp` (`windowEnd =
  min(end, kPc1600S0Base)`) does the same arithmetic for planning. Fix: one
  `PC1600Memory::busWrite(bank, addr, data, n)` that resolves each address
  as the CPU would with page C = `bank` and page D = bank 0, so the
  boundary lives in one place (and a later page-D or SLOT1MAP change
  touches one spot).
