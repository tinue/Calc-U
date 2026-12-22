# The watch log

The text file the debugger writes for the watches of mode `log`
(`library/debugger/WatchLog`): one line for each hit, while the run goes
on. It is started and ended by the session command `watch-log`
([session-protocol.md §11](session-protocol.md#11-debugger)), in the
harness by `watch-log <file>|off` and `watch … log`
([harness.md §5.5](harness.md#55-the-debugger)). Every product writes the
same format; the fields a product's debug target does not give are `-`.

## 1. The file

- UTF-8 text (ASCII only), lines ending in `\n`.
- The first line is the header: `calcu-watch-log 1`, the format's name
  and its version. A reader rejects a file whose first line is another
  one.
- Then one line per hit, in the order the hits came: by instruction, and
  within an instruction in the order of its accesses.
- The file ends with the last whole line. A log that reached the size
  limit has no line past it.

## 2. A line

Eight fields, separated by one space:

```
<cycle> <pc> <bank> <target> <space> <address> r|w <value>
```

| Field | Meaning | Written |
|---|---|---|
| `cycle` | The machine's ticks when the instruction that made the access started, as the trace stamps that instruction (so a line joins its trace record on cycle and pc) | decimal; `-` where the target does not say |
| `pc` | The address of that instruction, in the target's code space | `0x` and hex |
| `bank` | The bank switched in at `pc` when the instruction ran, in the product's numbers (as `profile report`'s `bank=`), with its vertical bank where the target gives one | as the coverage file writes it ([coverage.md §2](coverage.md#2-a-line)): `0x` and at least 2 hex digits, a vertical bank after a `/` (`0x02/0x05`), a bank the window names by its name (`3a`); `-` outside a bank window or where the target does not say |
| `target` | The debug target's name, as `targets` gives it | text |
| `space` | The name of the space accessed | text |
| `address` | The cell accessed | `0x` and hex |
| `r` or `w` | A read or a write | |
| `value` | The value read, or the value written | `0x` and hex; `-` where the target does not say |

- Numbers are written as the harness writes them
  ([harness.md §5.5](harness.md#55-the-debugger), output padding):
  `0xff03` in a space of 65536 cells, `0x5` in one of 16; a value has
  ⌈cell bits / 4⌉ digits.
- A hit is a line once, however many log watches it hits. A cell read
  or written twice by one instruction is one line of each kind where the
  target reports one hit per cell and kind (the PC-1403H: the value first
  read, the value last written).

Example (the PC-1403H's ALL RESET setting the BASIC pointers):

```
calcu-watch-log 1
101844 0x41fd 0x0a SC61860 memory 0xff01 w 0x30
101844 0x41fd 0x0a SC61860 memory 0xff02 w 0x80
102096 0x45aa 0x0a SC61860 memory 0xff03 w 0x31
```

## 3. What each product gives

| Product | cycle | bank | value | hits per instruction |
|---|---|---|---|---|
| Calc-U-1600, SC61860 models | the machine's ticks | the ROM bank inside 4000–7FFF, as in the coverage file | yes | every watched cell, one per kind |
| Calc-U-1600, the others | `-` | the SC7852's as in the coverage file (coverage.md §3); the LH5803: `-` | yes | the first watched access |
| Calc-U-59 | — | — | — | its target offers no watches |

## 4. Where it goes

One of the debugger's output files
([session-protocol.md §11](session-protocol.md#11-debugger)): the trace
folder, in the harness the output folder of the run; on the Web
`keep-file` of kind `watch-log`, media type `text/plain`, when it ends.
It ends with `watch-log off`, with the next `watch-log`, at the size
limit and with a new machine.
