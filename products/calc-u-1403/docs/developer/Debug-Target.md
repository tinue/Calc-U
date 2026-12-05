# Calc-U-1403 debug target

Every model offers one debug target, `SC61860`
(`core/Debug/Sc61860Debugging`), to the library's debugger: the harness's
`break`, `watch`, `watch-log`, `peek`, `poke`, `registers`, `set-register`, `pause`,
`step`, `resume`, `profile` and `coverage` (`docs/formats/harness.md` §5.5).

| Part | What it is |
|---|---|
| Registers | `A B I J X Y K L M N` (internal RAM 02, 03, 00, 01, 04-05, 06-07, 08-0B), `P Q R` (7 bits), `DP`, `PC` (16 bits), `C`, `Z` (1 bit); values before the next instruction, all writable |
| Space `memory` (index 0) | 65536 cells as the CPU addresses them: 0000-1FFF the mask ROM, on the PC-1403H and PC-1403 4000-7FFF the ROM bank switched in, the board's map elsewhere (PC-1403-Ref PC-140x/PC-1403-Memory-Map.md, PC-1401-Memory-Map.md). Code space |
| Bank window | PC-1403H and PC-1403 only (the PC-1401 and PC-1402 have no ROM banks, so neither a window nor a qualifier): 4000-7FFF, banks 08 to 0B, numbered by the value latched at 3C00 (`bank=0x0a` is the bank of latch 0A, as the trace's bank byte) |
| Space `iram` (index 1) | the 96 cells of internal RAM, 00-5F |
| Qualifier `bank` | `0x08`, `0x09`, `0x0a`, `0x0b`: the bank latched at 3C00, written as `peek`'s `bank=`, `profile report`, the watch log and the coverage write it. A breakpoint with a bank holds only inside 4000-7FFF |
| Offers | watches, access marks; no history, no decoding, no step over or out |

- A `peek` has no effect; with `bank=` it reads that bank's 4000-7FFF and
  leaves the latch alone. The harness reads `bank=` as any number
  (`bank=0x0a`, `bank=&0A`, `bank=10`); a bare `0A` is no number. A
  breakpoint's qualifier is text: `break SC61860 0x4262 bank=0x0a`.
- The bank of an instruction in 4000-7FFF, the latch value when it ran, goes
  with its count: `profile report` lists `SC61860 0x4262 bank=0x0a …`. The
  mask ROM and RAM have no bank. 0000-1FFF shows the mask ROM, as the code sees it
  (a read through DP gives the high address byte instead).
- A `poke` is the CPU's write: into 3C00 it switches the bank. The ROMs and
  the addresses the board decodes to nothing refuse it.
- A watch sees every read and write an instruction makes of internal RAM and
  of memory (through DP, BA for DATA, the PC for MVMP and LDPC); fetching the
  instruction is none. One hit per cell and kind per instruction, with the
  value first read or last written, the instruction's address and its bank
  (as the profile's); the machine stops after the instruction. A watch of
  mode `log` (`watch … log`) gives these hits to the watch log
  (`docs/formats/watch-log.md`) and the run goes on.
- The exec counts of the profile and the coverage come from the machine
  itself (`setExecutionSink`: `Sc61860Machine::advance` gives each
  instruction with its address and bank), without the observer, so
  `coverage on` without marks costs little.
- The coverage's marks (`coverage on marks`) see the same accesses, each
  one counted (not once per instruction), a cell in 4000-7FFF by the bank
  switched in at the access; the coverage file (`docs/formats/coverage.md`)
  gives them beside the exec counts. Watches and marks run together: the
  CPU reports its accesses while either wants them.
- A watch hit carries the machine's ticks when its instruction started
  (`WatchHit::cycle`), the cycle the trace stamps the instruction with:
  the watch log's first field.
- A breakpoint stops before the instruction, also before the first one
  after a key wakes the CPU from a halt.
