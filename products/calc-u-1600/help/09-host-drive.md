# A folder as a drive

**File ▸ Host Drive…** makes a folder on your computer a drive of the
PC-1600 and of the [SC61860 models with a disk drive port](09-models.md#the-sc61860-models),
and the place where `CSAVE` and `CLOAD` of the PC-1500 models keep their files.
The [PC-1500 models](#on-the-pc-1500-models) and the
[SC61860 models](#on-the-sc61860-models) have their own sections; the rest of this
page is about the PC-1600, where the drive is `S3:`. It is also `Y:` when no CE-1600P or CE-1600F is attached.
BASIC uses it like a RAM-disk drive, and the files are ordinary files in the
folder, stored byte for byte. The menu item is not in the browser.

In short:
- **Commands:** `LOAD`, `SAVE`, `BLOAD`, `BSAVE`, `OPEN`, `FILES`, `KILL`,
  `NAME`, `COPY`, `SET` and `DSKF` work on it.
- **Names:** only 8.3 names the PC-1600 accepts are shown, in capitals.
  Longer names stay hidden and are never touched.
- **Subfolders:** as on a MEP USB drive, `CDIR "GAMES"` changes the current
  folder (`CDIR ".."` goes up, `CDIR "/"` to the top; `\` works like `/`) and `LDIR` lists the
  subfolders. All file commands work in the current folder. Switching the
  calculator off returns to the top.
- **MEP programs:** tools written for the MEP module, such as FILEX, work on
  `S3:`.
- **Dates:** the PC-1600 shows each file's month, day and time. Your
  computer keeps the full date.
- **Refused:** `INIT "S3:"`, so a format can never wipe the folder.
- **In a preset:** `host-drive: { folder: <folder> }` mounts a folder
  ([Preset sections](10-preset-sections.md)).

The host drive is a Calc-U-1600 peripheral with no Sharp original. It is
modelled on the MEP rev3 module, a USB drive for the PC-1600's 60-pin
connector. To software it looks like a MEP rev3 USB drive: the same device
names, subdirectories through `CDIR` / `LDIR`, and the MEP's fixed entries,
so MEP programs such as FILEX work on it. The MEP is credited in
[THIRD-PARTY-NOTICES.md](https://github.com/tinue/Calc-U/blob/main/products/calc-u-1600/THIRD-PARTY-NOTICES.md#acknowledgments).

## What works

| BASIC | Notes |
|---|---|
| `LOAD` / `SAVE` / `BLOAD` / `BSAVE` | Files are stored byte for byte, exactly as the PC-1600 writes them: tokenized BASIC, `SAVE ,A` text, BSAVE headers |
| `OPEN` … `FOR INPUT` / `OUTPUT` / `APPEND`, `INPUT#`, `PRINT#`, `CLOSE` | Set `MAXFILES` first, as for every device |
| `FILES` / `LFILES` | Only 8.3 names, see below |
| `KILL`, `NAME`, `COPY`, `SET "…","P"` / `"I"` / `" "` | Wildcards work as on the RAM disk: every matching file, protected ones skipped (error 159) |
| `DSKF("S3:")` | The host volume's free space, capped at 2 147 450 880 bytes, the most DSKF can compute |
| `INIT "S3:"` | Refused: a format must never wipe a host folder |
| `CDIR "path"` | Changes the current directory and shows the prompt, e.g. `S3:/DEV/ASM>`, `S3:>` at the top. `/` (or `\`) starts at the top folder, `..` goes up, `.` stays. A folder that isn't there, or `..` at the top, is error 152 and the directory stays. A prompt longer than 26 characters shows `...` and the end of the path |
| `LDIR` | Lists the subdirectories of the current directory, in the FILES format |

Nothing is converted on the way. A text file written on the computer needs
CR LF line ends to read line by line with `INPUT#`. Put text files and
BASIC listings into the folder with
[sde](https://github.com/tinue/Sharp-Data-Exchange), which writes them as the
PC-1600 does: `sde convert <file> -d pc1600 host:<folder>:`.

## Which host files are visible

The PC-1600 sees regular files whose name fits 8.3 and uses only the
characters its file-name parser accepts:
letters, digits and ``` `@#$%^&()-_{}' ```.

- Names are shown upper-case: `prog.bas` is `PROG.BAS`.
- Long names, extra dots, spaces, non-ASCII names and dotfiles are not shown
  and are never touched.
- Subdirectories follow the same name rule. FILES lists only the files of the
  current directory; `LDIR` lists its subdirectories. Symbolic links to
  folders are left out, so the drive never leaves the mounted folder.
- On a case-sensitive file system, two files that fold to the same name show
  as one. The exact upper-case spelling wins, otherwise the first in sort
  order.
- New files are created upper-case. Writing to an existing file keeps its
  host spelling.

## Attributes and dates

- **P** (protected) is the host file's owner-write permission. SET "P"
  clears it, and SET " " sets it again.
- **I** (invisible) is the macOS hidden flag (`chflags hidden`). On other
  systems it is never set.
- **Directory dates** are the host modification time in local time, the
  year included, as on the MEP. FILES shows only mm/dd hh:mm.
- **On the host side** the file keeps its real time stamp. The OS writes it
  on every change, from the computer's clock.

## Mounting a folder

- **Host Drive…** plugs the drive in with a power
  cycle, as attaching any peripheral does, because the ROM only finds
  modules at power-on; the memory is kept. The dialog starts in
  **File ▸ Settings… ▸ Folders ▸ Host drive ▸ PC-1600**: the folder last
  mounted by default, or a fixed folder. The PC-1500 models and the SC61860
  models have [folders of their own](08-settings.md#folders).
- **Host Drive… again** while a folder is mounted swaps the folder, as
  another stick would be: the machine goes on, and the drive works in the
  new folder from then on.
- **File ▸ Unmount "<folder>"** unplugs the drive, with a power cycle.
- The mount survives a change of ROM variant but not a model switch, and is
  not kept across starts.
- **Preset:** `host-drive: { folder: <folder> }` mounts a folder before the
  preset's cold boot. The path is relative to the preset, or starts with
  `~/`. The window then shows the drive as **File ▸ Unmount "<folder>"**
  (the example `pc1600/dwx/DiskWorks.pc1600`). A preset whose folder does not
  exist is refused before the machine is touched.
- **Without a window:** the harness's `host-drive <folder>|off`.
- **A [device](09-devices.md) that takes a folder** works in the same folder
  as `S3:`. Plugged in without `S3:`, it gets the folder you chose last.

## Compared with a real MEP rev3

| Area | MEP rev3 | S3 |
|---|---|---|
| Subdirectories, CDIR / LDIR, the MEP's fixed ROM entries | Yes | Yes |
| Current directory after power-on | Top folder | Top folder |
| APPEND, DSKF, SET, GET LENGTH | ERROR 158 | Supported |
| Files open at once | One for reading, one for writing | As many as MAXFILES |
| Names | 8.3 recommended | Only 8.3 names are visible |
| INIT | Not handled | Refused |

How the drive is built (driver ROM, I/O protocol, FILE functions) is in
[PC1600-Host-Drive-Internals.md](https://github.com/tinue/Calc-U/blob/main/products/calc-u-1600/docs/developer/PC1600-Host-Drive-Internals.md).

## On the PC-1500 models

On the PC-1500, PC-1500A, PC-1500D and PC-1501 the folder comes with a module, **Host drive**. It
goes into the module slot, adds 16 KB of RAM and turns `CSAVE` and `CLOAD`
from the cassette to the folder.

1. Leave the module slot empty, then choose **File ▸ Host Drive…** and a
   folder. The module goes into the slot, with a power cycle.
2. Type a program in PRO mode, then `CSAVE "HELLO"`. The file `HELLO.BAS` appears
   in the folder.
3. Type `NEW`, then `CLOAD "HELLO"`. The program is back.

| Command | Does |
|---|---|
| `CSAVE "NAME"` | Saves the BASIC program. A file of that name is replaced |
| `CLOAD "NAME"` | Loads a BASIC program; typed only, not in a program |
| `CSAVE M "NAME";start,end` | Saves memory; with `,entry` at the end `CLOAD M` starts the code there |
| `CLOAD M "NAME"` | Loads it to the address it was saved from; with `;address` to that address, without starting it |
| `HDIR` or `HDIR "SUB"` | Lists the folder or a subfolder, one entry at a time with its size, `/` for a folder. ↓ or ENTER shows the next, ↑ the one before; ENTER on the last, CL or BREAK ends |

- **Names** can have up to 80 characters. `/` separates subfolders, which
  must exist: `CSAVE "GAMES/TANK"`. Upper and lower case count as the same.
- **Extensions:** a name without one gets `.BAS`, with `CSAVE M` and `CLOAD M`
  `.BIN`; a name with a dot is used as typed. `CSAVE "HELLO"` and
  `CSAVE "HELLO.BAS"` write the same file, and the program's name in it is
  `HELLO`. `CLOAD "HELLO"` looks for `HELLO.BAS`, then for `HELLO`.
- **Files** are the same as those of the Pocket Pi 1500: what one saves, the
  other loads. **File ▸ Load Program…** and
  [Sharp-Data-Exchange](https://github.com/tinue/Sharp-Data-Exchange) do not read
  them, and `CLOAD` does not read files with a CE-158 header.
- **Machine code files** have nothing that tells what they are. `CLOAD M` loads almost
  any file and may start it, so give it only files saved with `CSAVE M` or `SDSAVE M`.
- **Code with a start address** is started as from the cassette, by a jump: it must
  end with `VEJ (E2)`. The Pocket Pi calls it, so there it ends with `RTN`. Code
  for the other one is loaded, but a wrong end crashes the computer or gives an error.
- **Back to the cassette:** `OPN` gives `CSAVE` and `CLOAD` to the CE-150,
  `OPN "HOST"` to the folder again, and `SETDEV CI,CO` to the CE-158's serial
  port. A power cycle or a Reset chooses the folder.
- **Other commands** such as `LPRINT` and `MERGE` still go to the CE-150.
- **Not available:** a command without a name, `CLOAD?`, the second recorder
  (`-1`), the forms `CSAVEa`, `CSAVEr`, `CLOADa` and `CLOADr`, and RESERVE mode.
- **With a module in the slot,** **Host Drive…** never replaces it. A
  [device](09-devices.md) that takes a folder gets the folder. Any other module
  stays as it is, and the folder waits for the next module that takes one.
- **From the module picker:** a module that takes a folder gets the one you chose
  last, without asking. If you never chose one, it is `Host drive` in the
  [Calc-U folder](08-settings.md#folders). A folder that is no longer there is not
  mounted, and a notice says so.
- **Another folder:** choose **Host Drive…** again; the computer goes on.
  **File ▸ Unmount "<folder>"** takes the folder away and leaves the module
  and what is in its RAM; it stays without a folder until you choose one or plug
  it in again. The module picker takes the module out.
- **In a preset:** `host-drive: { folder: <folder> }`. Together with `slot-1:`
  only when that module is a [device](09-devices.md) that takes a folder.

| Error | Meaning |
|---|---|
| 1 | The command is not written as above |
| 22 | The program does not fit into the memory, or the end lies below the start |
| 26 | RESERVE mode, or `CLOAD` of a BASIC program inside a program |
| 61 | `CLOAD`: the file is no BASIC program, or not complete. `CLOAD M`: it is a BASIC program, has a CE-158 header or does not fit into the memory |
| 152 | No such file or folder |
| 157 | The name is not allowed, or leads out of the folder |
| 160 | No folder is chosen |
| 162 | The computer cannot read or write the file |

## On the SC61860 models

Here the folder is a disk of a CE-140F, the floppy drive of these models,
and BASIC's disk commands work on it. The drive is `X:`. With a CE-140F
plugged in as well, the floppy keeps `X:` and the folder is `Y:`, so
`COPY "X:*.*" TO "Y:*.*"` copies a floppy into the folder.

- **Mounting:** **File ▸ Host Drive…**, at any time and without a power
  cycle. **File ▸ Unmount "<folder>"** takes the folder away. In a preset
  the key is `host-drive: { folder: <folder> }`.
- **Commands:** those of the [CE-140F](05-peripherals.md#the-ce-140f).
  `INIT` is refused with ERROR 8, so a format can never wipe the folder.
- **Names:** only names that fit 8.3 are shown, at most 255 of them. New
  files are written in capitals; a file that exists keeps its spelling.
  There are no subfolders.
- **Free space:** `DSKF` gives the space on your computer's disk, at most
  16,777,215 bytes.
- **Text files** need CR LF line ends. Let
  [sde](https://github.com/tinue/Sharp-Data-Exchange) put a listing into
  the folder: `sde convert <file> -d pc1403 host:<folder>:`. Then
  `LOAD "X:NAME.BAS"` reads it.
