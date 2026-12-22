# ROM-Dev runs of the SC61860 models

A ROM-Dev pass (PC-1403-ROM-Dev, its open-paths ledger in PC-1403-Ref
`PC-140x/PC-140x-ROM-Disassembly.md`) runs a scenario on the PC-1403H
(or the PC-1403, `model PC-1403`) headless and folds what the ROM did into its `.ann` files. Calc-U's part
is the run and its three outputs; the folding is PC-1403-ROM-Dev's.

## The run

The harness `calcu` in its one-shot form (`docs/formats/harness.md` §1),
with the debugger's commands (§5.5) on the debug target `SC61860`
([Debug-Target.md](Debug-Target.md)):

```
calcu --product c1600 --output-folder <dir> \
    model PC-1403H then trace <t> then coverage on marks \
    then watch-log <w> then watch SC61860 memory <address> <count> read|write|both log \
    then cold-boot then wait then expect '<text>' then key <key> … then wait \
    then trace off then coverage save <c> then watch-log off
```

- `--output-folder` is where the three files go. Without it they go to
  the save folder, which is removed at the end of the run unless
  `--save-folder` names one.
- `model` comes first: a new machine ends the trace and the watch log.
- `wait` without a duration runs until the machine is idle (waiting for a
  key); `expect` checks the display (`docs/formats/preset.md`) and, refused,
  ends the run with exit status 1, so a scenario that went astray is not
  read as a pass. `key` presses keys by their IDs, `type` types a line and
  ENTER.
- Emulated time passes only by commands, unpaced: two runs with the same
  commands give the same files, but for the trace's start time.
- The ROMs are those of `roms/` (`roms/fetch_roms.sh`); the build names
  that folder to the harness. The example and `sc61860/tools/read_trace.py`
  are run from `products/calc-u-1600`.

## The outputs

| File | Command | Format | What it holds |
|---|---|---|---|
| trace | `trace <file>` … `trace off` | [Trace-Format.md](Trace-Format.md) (binary) | every instruction: cycle before it, PC, bank latch, opcode bytes, registers after it |
| coverage | `coverage on marks` … `coverage save <file>` | `docs/formats/coverage.md` (text) | per cell and bank: how often an instruction ran there, how often one read and wrote it |
| watch log | `watch-log <file>` … `watch-log off`, with `watch … log` | `docs/formats/watch-log.md` (text) | per access to a watched cell: the cycle the instruction started at (its trace record's), its PC and bank, the cell, r/w, the value |

**Banks** are the board's latch values at 3C00, 08 to 0B, the bank
switched in at 4000–7FFF. Each output gives the bank only inside that
window; ROM-Dev's images `PC1403-BANK08` … `PC1403-BANK0B` are those
banks, `PC1403-INTROM` the mask ROM at 0000–1FFF.

## Reading them

`sc61860/tools/read_trace.py` reads all three, each with plain lines, `--json`
(one record per line) and `--check` (parse only: exit 1 on a wrong header
or version or a malformed line, 77 when the file is missing):

```
python3 -I sc61860/tools/read_trace.py <trace>
python3 -I sc61860/tools/read_trace.py --coverage <coverage>
python3 -I sc61860/tools/read_trace.py --coverage --summary <coverage>
python3 -I sc61860/tools/read_trace.py --watch-log <watch log>
```

- Plain lines write an address in 4000–7FFF as `BB:PPPP` (bank 0A,
  address 41FD: `0A:41FD`) and pad the others to line up, in upper-case
  hex, so the three outputs and the listings' `; 41FD 19` comments can be
  compared by eye and by `grep`.
- `--summary` gives the executed ranges per ROM image, as the ledger
  names them (`PC1403-BANK0A 4262-42A0`): the cells with an exec count,
  merged into runs while the next instruction starts at most 4 bytes
  (the longest instruction) after the last. A run ends at the start of
  its last instruction; a gap of 1 to 3 bytes inside a run may not have
  run. Addresses outside the ROMs are named by their space.
- The trace and the watch log give the same cycle: the one the
  instruction started at.

## The example

`examples/pc1403/rom-dev/all-reset.sh <dir>` (CALCU names the harness program):
the cold boot to MEMORY ALL CLEAR O.K.?, ENTER (ALL RESET), the prompt
`0.`; a trace, the coverage with marks and a log watch on the BASIC
pointers FF01–FF04 (BAS_START, BAS_END; PC-1403-Ref
`PC-140x/PC-140x-System-RAM.md`). It writes `all-reset.trace`,
`all-reset.cov` and `all-reset.watch`. The CTest `CalcU1600Sc61860RomDevRun`
runs it and reads the files back.

```
      100473 0A:41CA  SC61860 memory FF01 w 00
      101844 0A:41FD  SC61860 memory FF01 w 30
      101844 0A:41FD  SC61860 memory FF02 w 80
      102096 0A:45AA  SC61860 memory FF03 w 31
```

## Limits

- A watch sees nothing while an operation runs (a preset loads, a file
  is loaded; `docs/formats/session-protocol.md` §11): a scenario drives
  the machine with harness commands (`key`, `type`, `wait`), not with a
  preset, whose steps also have no `coverage` or `watch`.
- A log watch's hits are lost while no watch log runs: start the watch
  log before the scenario's keys.
- Each file keeps the trace's size limit (`[trace] max-file-size-mb`,
  50 MB by default; `--settings <file>` sets another): a trace takes 31
  bytes per instruction, about 1.6 million instructions in 50 MB. A
  trace or watch log at the limit ends; a coverage file over it is not
  written.
- The trace and the watch log end with a new machine (`model`, a preset).
