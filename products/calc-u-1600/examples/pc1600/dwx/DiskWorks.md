# DiskWorks

A file manager for the RAM disks `S1:` and `S2:`, the drive `S3:`, the floppy drives `X:` and `Y:` and the serial
interface `COM1:`.

The top line is the current file. Its size stands behind the name, and a `!` in place of the dot means that it is
write-protected. Marked files are shown inverted. The bottom line is the menu, with the source drive, whose files you
see, and the target drive, to which files are copied.

## Keys in the list

| Key | Action |
|---|---|
| `↓` `↑` | next, previous file |
| `←` `→` | first, last file |
| `SHIFT` and a letter | next file that begins with this letter |
| `ENTER` | starts the program after a question (`Y`), or opens the directory |
| `SPACE` | marks the file, or removes the mark |
| `RCL` | inverts the marks of all files |
| `⇕` | removes all marks |
| `F1` to `F6` | the function above the key |
| `DEF` | shows the other level of the menu |
| `KBII` | swaps source and target; with two panels, changes the panel |
| `BS` | shows both drives side by side, or one list again |
| `SML` | sorts by name, or in the order of the drive; reads the drive again |
| `CTRL` | hides or shows the menu |
| `MODE` | ends DiskWorks; in a question, an input or the viewer it cancels |

After `MODE`, `CALL &D000` starts DiskWorks again, as long as no other program has used its memory.

## The menu

The functions work on the marked files. If none is marked, they take the current file or ask for a name.

| First level | Action |
|---|---|
| `F1` `INF` | free space, number of files (marked ones in brackets), file mask, date and batteries |
| `F2` `CPY` | copies to the target drive; a single file can get a new name |
| `F3` `KIL` | deletes files |
| `F4` `MSK` | shows only the files that fit a mask, such as `*.BAS`; an empty mask shows all |
| `F5`, `F6` | chooses the source, the target: `F2` `COM1:`, `F3` `X:`, `F4` `Y:`, `F5` `S3:`, `F6` `S2:`, `KBII` `S1:` |

| Second level | Action |
|---|---|
| `F1` `INF` | as on the first level |
| `F2` `NAM` | renames files |
| `F3` `PRO` | switches the write protection on or off |
| `F4` `VIE` | shows the file as text or in hexadecimal |
| `F5` `MSK` | as on the first level |
| `F6` `TCH` | gives the files the present date and time |

- **Copying:** `Overwrite? [Y/N/A]` appears if the file exists: `A` overwrites this one and all others.
- **Deleting:** with marked files, `Confirm each? [Y/N]` appears. `Y` asks for each file, **`N` deletes them all at
  once**. Without marks you confirm the name with `ENTER` and then with `Y`. A wildcard there applies to the whole
  drive, whatever the file mask is.
- **Names:** the input starts with the current name. Type a new one, or edit it with `←`, `→` and `BS`; `CL` deletes
  it. `*` and `?` are wildcards in `MSK`, `KIL` and `NAM`.

## The viewer

| Key | Action |
|---|---|
| `↓` `↑` | one line forward, back |
| `→` `←` | one page forward, back; also `ENTER` and `SPACE` |
| `0`, `1` to `9`, `.` | start, 10 % to 90 %, end of the file |
| `SML` | text or hexadecimal |
| `CTRL` | status line with name, position and percentage |
| `MODE` | back to the list |

## Directories and two panels

The directories of `S3:` stand above the files. `ENTER` on `..` goes one level up. To copy into a directory, press
`KBII`, open it, and press `KBII` again.

With two panels, `»` marks the active one. It is the source and the other one the target.

## Serial interface

`COM1:` runs at 9600 baud, 8 data bits, no parity, 1 stop bit, with RTS/CTS handshake.

- **Sending:** choose `COM1:` as the target, mark the files and press `F2`. `Y` sends each file.
- **Receiving:** choose `COM1:` as the source, press `F2` and enter a name. Start the other side when the first dot
  appears. If a text does not end by itself, `BRK` saves it.

## Macros and settings

DiskWorks reads the file `DWX.CFG` from `S2:` when it starts. It holds at most 512 bytes, and its lines end with CR and
LF.

```
^T \31\BLOAD"S2:TXT~
B \9\\19\*.BAK~Y
^
MENU=5
VIEW=1
```

- The macros stand between two `^`. A line has the key, a blank and the keys to press. The key can't be a small letter.
- `~` is `ENTER`, `\31\` the key with the code 31 (`MODE`), `\@` the drive and name of the current file.
- Here `T` leaves DiskWorks and loads the program `TXT`; `B` deletes all files with the extension `BAK`.
- A macro that works in BASIC has to begin with `\31\`. **Without it, DiskWorks takes the characters as keys, and only
  the reset switch may help.**
- `MENU=5` hides the menu after 5 seconds, `VIEW=1` starts with two panels.

## Messages

Any key goes on after a message.

| Message | Meaning |
|---|---|
| `152 Not found` | at the start: there is no `DWX.CFG` on `S2:`. DiskWorks works without it |
| `155 No device` | the drive is not connected |
| `159 Write protected` | the file or the disk is protected |
| `160 No disk` | there is no disk in the drive |
| `161 Not formatted` | format it in BASIC, with `INIT` |
| `164 Drive full` | the files already copied have lost their marks: insert another disk and copy again |
| `Target = Source` | source and target are the same |
