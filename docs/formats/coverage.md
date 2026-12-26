# The coverage file

The text file the debugger writes from its execution counter
(`library/debugger/ExecutionCounter`, `library/debugger/Coverage`): one
line for each cell that an instruction ran at, read or wrote while the
counter counted. The session commands `coverage` and `coverage-save`
([session-protocol.md §11](session-protocol.md#11-debugger)) count and
save it, in the harness `coverage on [marks]|off|save <file>`
([harness.md §5.5](harness.md#55-the-debugger)). Every product writes
the same format.

## 1. The file

- UTF-8 text (ASCII only), lines ending in `\n`.
- The first line is the header: `calcu-coverage 1 <product> <model>`,
  the format's name and its version, then the product's name
  (`Calc-U-1600`) and the model the machine is (`PC-1403H`), `-` where
  there is none. A reader rejects a file whose first line does not start
  with `calcu-coverage 1 `.
- Then one line per cell counted, sorted by target (in the order of
  `targets`), space (in the target's order), bank (no bank first, then
  by number), vertical bank (none first, then by number) and address. A
  cell no instruction ran at, read or wrote has no line.

## 2. A line

Seven fields, separated by one space:

```
<target> <space> <bank> <address> <exec> <read> <write>
```

| Field | Meaning | Written |
|---|---|---|
| `target` | The debug target's name, as `targets` gives it | text |
| `space` | The name of the cell's space | text |
| `bank` | The bank switched in at the cell when it was counted, in the product's numbers (as `profile report`'s `bank=` and the watch log's bank), with its vertical bank where the target gives one | `0x` and at least 2 hex digits; a vertical bank after a `/`, the same way (`0x02/0x05`); a bank and vertical bank the window names, by its name (`3a`); `-` outside a bank window or where the target does not say |
| `address` | The cell | `0x` and hex, the digits of its space |
| `exec` | How often an instruction starting at the cell was carried out (in the target's code space) | decimal |
| `read` | How often an instruction read the cell | decimal; `0` without marks |
| `write` | How often an instruction wrote the cell | decimal; `0` without marks |

- Numbers are written as the harness writes them
  ([harness.md §5.5](harness.md#55-the-debugger), output padding):
  `0xff01` in a space of 65536 cells, `0x5` in one of 16.
- A banked cell is a line per bank it was counted in: `0x4262` in bank
  `0x0a` and in bank `0x0b` are two cells, and so are `0x4000` in the
  PC-1600's banks `3a` and `3b` (one bank number, two memories).
- Reads and writes are the accesses a watch sees: fetching an instruction
  is none. They are counted only with marks (`coverage on marks`) and
  only on a target that reports its accesses (`targets`: `offers …
  access-marks`); each access counts once.

Example (the PC-1403H's cold boot and ALL RESET with marks, cut):

```
calcu-coverage 1 Calc-U-1600 PC-1403H
SC61860 memory - 0x0000 1 0 0
SC61860 memory - 0x0002 1 0 0
SC61860 memory - 0xff01 0 5 2
SC61860 memory - 0xff02 0 5 2
SC61860 memory 0x0a 0x4262 1 0 0
SC61860 iram - 0x02 0 74604 63345
```

## 3. What each product gives

| Product | exec | bank | read and write |
|---|---|---|---|
| Calc-U-1600, SC61860 models | memory | the ROM bank inside 4000–7FFF, by the value that selects it, `0x08` (each model's: [the help's table](../../products/calc-u-1600/help/07-debugger.md#the-sc61860-models)) | memory and iram, every access |
| Calc-U-1600, the others | each target's code space | the SC7852: the page's bank of port 31H, `0x00`–`0x07` (pages A and D `0x00`–`0x01`); page B's bank 3 `3a` or `3b`; page C's banks 2 and 3 with Slot 2's vertical bank (port 28H), `0x02/0x05`. The LH5803: `-` | — (no marks) |
| Calc-U-59 | `rom` of TMC0501 | `-` | — (no marks) |

## 4. The counter and where it goes

- The profile and the coverage are views on one counter. Counting starts
  afresh (the counts cleared) when the first of the two is turned on; the
  second turned on joins it and keeps what is counted. Turning one off
  leaves the other counting; with both off the counts stay until the next
  start, so `coverage-save` after `coverage off` saves them.
- A new machine with the same targets and spaces (a preset, a model of
  the same layout) keeps the counts; another layout clears them. Reset and
  Cold boot keep them.
- `coverage-save` writes what the counter holds as one of the
  debugger's output files ([session-protocol.md §11](session-protocol.md#11-debugger):
  the trace folder, in the harness the output folder of the run; on the
  Web `keep-file` of kind `coverage`, media type `text/plain`, at once).
  A file larger than the size limit is not written.
