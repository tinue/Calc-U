# Printers, plotters, drives and the CE-158

Places, attaching and detaching, the paper panel with Copy and Cut are the
family's; the [shared part of this chapter](../../../library/help/05-peripherals-and-paper.md)
describes them. This part covers Calc-U-1600's peripherals: the CE-150
and CE-1600P plotters, the CE-158 interface, the CE-126P printer and the
CE-140F floppy drive.

| Peripheral | Models | What it is |
|---|---|---|
| CE-150 | PC-1500, PC-1500A, PC-1600 | Four-colour pen plotter with a cassette interface |
| CE-1600P | PC-1600 | Four-colour pen plotter with a cassette interface and the CE-1600F floppy drive |
| CE-158 | PC-1500, PC-1500A, PC-1600 | Interface with a serial (RS-232C) and a printer (parallel) port |
| CE-126P | PC-14xx, PC-13xx, PC-1261 | Printer, 24 characters a line, with a cassette interface |
| CE-140F | PC-1403H, PC-1403, PC-1460, PC-1360 | Floppy drive, with the drives X: and Y: |

On the PC-1600 the CE-150 is a plotter only: its cassette interface is
not available there.

The [CE-126P](#the-ce-126p) and the [CE-140F](#the-ce-140f) plug in
without a power cycle; their sections are below. The other three are plugged in and out with the control bar (the CE-150 and CE-158
buttons on the PC-1500 and PC-1500A; the printer picker and the CE-158
button on the PC-1600) or in **Machine ▸ Peripherals** (**More ▸
Peripherals** on mobile, where the bar has none of these controls; a
window too narrow for them leaves them out of the bar as well). One plotter at a
time can be plugged in. The CE-1600P and the CE-158 cannot be used
together: plugging in one while the other is there is refused with a
notice.

![The Peripherals menu with the CE-1600P plugged in](images/03-peripherals-menu.png)

On the real computers the ROM only notices a new peripheral when it
powers on, so plugging in or out goes through a power cycle:

```mermaid
sequenceDiagram
    actor You
    participant App as Calc-U-1600
    participant M as Computer
    You->>App: CE-150 / CE-1600P
    App->>M: power off
    App->>M: plug the plotter in (or out)
    App->>M: power on (at full speed)
    M->>M: the ROM finds the plotter, sets the pen up
    Note over You,M: ready at the prompt, the plotter live
```

## The plotters

The paper panel is always there; it shows the plotter's name while one is
plugged in. Once you take the plotter out, the panel keeps its paper
under its name, dimmed, with Copy and Cut, until another plotter is
plugged in; before any plotter was plugged in it shows empty paper
without a name. Each plotter
keeps its own paper until you cut it or load a preset that plugs it in:
through unplugging, a ROM or module change, a model switch (also from a
PC-1500 to a PC-1600) and a Reset or Cold boot, after which the next plot
goes on below what is drawn. A paper feed without a mark shows as blank
paper. The paper scrolls, and it follows the pen as long as you are at
the bottom. **Copy** and **Cut** are the two icons at the right of the row
below the paper (two sheets, scissors):

![The paper panel with its Copy and Cut buttons](images/03-paper-panel.png)

**Copy** puts the whole plot on the clipboard at its physical size, ready
to paste or print:

![What Copy puts on the clipboard](images/03-paper-copy.png)

**Cut** copies the plot, then tears the paper off, so that the next plot
starts on a clean sheet.

The CE-1600P has its own ROM, New (the default) or Old, which the
CE-1600F floppy disk drive uses too. The control bar and the menus plug
it in with the New ROM; a preset or the harness can name the Old one.
**Machine ▸ CE-1600P ROM** (while it is plugged in) switches to the Old
one and back, keeping the disk in the drive, the same side up, and the
cassette. Unplugging the CE-1600P takes the disk out of the CE-1600F.

The CE-1600P has a cassette recorder, and so has the CE-150 on the
PC-1500 and PC-1500A (not on the PC-1600). While one with a recorder is
plugged in, the
control bar shows the cassette picker and the counter
([Loading a BASIC program](09-basic-programs.md)); unplugging it takes the
cassette out.

## The CE-158

The **CE-158** button or **Machine ▸ Peripherals ▸ CE-158** plugs in the
CE-158 interface, with a power cycle like the plotters. It works on the
PC-1500, the PC-1500A and the PC-1600.

- **Serial port:** the CE-158's port is a serial port file of your
  computer, `calcu1600-ce158.serial`, in the Calc-U folder (desktop only;
  [COM ports](09-com-ports.md) has how to use it and the settings).
- **Printer port:** whatever a program prints on the parallel port
  (`OPN "LPRT"`, then `LPRINT`) appears in the CE-158 panel. **Save…**
  writes it to a file exactly as it was sent; **Clear** starts a new
  sheet.

![The CE-158 panel with printed output](images/07-ce158-printer.png)

In BASIC:

- `OPN "LPRT"` sends `LPRINT` to the printer port, and `OPN` alone
  switches it back.
- `SETDEV PO` sends `LPRINT` and `LLIST` to the serial port instead, and
  `SETDEV KI` makes `INPUT` read from it.
- `OUTSTAT 0` switches the DTR and RTS lines on.

The full command set is in the
[CE-158 reference](https://github.com/tinue/Sharp-BASIC-Ref/blob/main/PC-1500-BASIC-Reference.md#ce-158-serialparallel-interface).

Known gap: on the PC-1600, `SETDEV KI` with `INPUT` doesn't work yet;
`RINKEY$` does.

## The CE-126P

The CE-126P is the printer of the PC-14xx, the PC-13xx and the PC-1261. Its button
is at the left of the paper panel's header, on most systems a printer icon
with a dot that is red while the printer is plugged in; **Machine ▸
Peripherals ▸ CE-126P** plugs it in and out too. It goes in and out while the computer runs, and it works
beside the CE-140F and the host drive.

![The paper panel with the CE-126P plugged in and a printed calendar](images/05-ce126p-paper.png)

- **Printing:** `LPRINT` and `LLIST` print, and with a CE-140F or a host
  drive `LFILES`. `PRINT` never does. On the PC-1401, PC-1402, PC-1421 and PC-1261, `LPRINT`
  works only in a program: typed directly it is ERROR 1.
- **Without the printer** these commands do nothing, and no error shows.
- **FEED**, below the paper, moves the paper on by a line.
- **Marks or text:** a button of the panel switches between the printed
  dots and the text, which you can select. **Copy** and **Cut** work as for
  the plotters.
- **Cassette:** the printer has the jacks of a cassette recorder; the
  cassette controls appear in the control bar
  ([The cassette](09-basic-programs.md#the-cassette-cload-and-csave)).
  Unplugging the printer takes the cassette out.

**File ▸ Examples ▸ Printer** has a year's calendar and, except on the
PC-1460, PC-1360, PC-1350, PC-1350J and PC-1261, the printer's character set.

## The CE-140F

The CE-140F is the floppy drive of the PC-1403H, the PC-1403, the PC-1460 and the
PC-1360; the PC-1401, PC-1402, PC-1421, PC-1350, PC-1350J and PC-1261 have no lines for it. The button
**CE-140F** in the control bar plugs it in while the computer runs, and the
disk controls **X:** and **Y:** appear
([The floppy disks of the CE-140F](04-media.md#the-floppy-disks-of-the-ce-140f)).
With a formatted disk in X:, in RUN mode:

```text
SAVE "X:HELLO"
FILES "X:"
LOAD "X:HELLO"
```

`FILES` shows `HELLO   .BAS`; press ↓ for the next file.

| Command | What it works on |
|---|---|
| `SAVE`, `LOAD`, `MERGE`, `CHAIN` | BASIC programs; `SAVE "X:NAME",A` writes a text file |
| `SAVE M`, `LOAD M` | machine code |
| `OPEN`, `CLOSE`, `PRINT#`, `INPUT#`, `EOF`, `LOF`, `LOC` | data files, with the numbers 2 to 7 |
| `FILES`, `LFILES`, `DSKF` | the list of files, and the free space |
| `COPY`, `KILL`, `NAME`, `SET` | files; `COPY` takes wildcards |
| `INIT` | formats the side that is up |

The [PC-1403 BASIC reference](https://github.com/tinue/Sharp-BASIC-Ref/blob/main/PC-1403-BASIC-Reference.md)
describes each command. The computer shows most errors of the drive as
ERROR 8, whatever went wrong: no disk, an unformatted one, a missing file.
**Machine ▸ Run Log ▸ Info** writes the reason into the INSPECTOR. A disk's
write-protect tab is not emulated.
