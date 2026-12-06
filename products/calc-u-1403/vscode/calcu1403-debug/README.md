# Calc-U-1403 Debugger for VS Code

Debugs SC61860 machine code on the Calc-U-1403 emulator: the PC-1403H, PC-1403, PC-1401 and PC-1402.

The debug adapter runs inside the emulator, as a DAP server on 127.0.0.1. This extension connects to it and provides:
- **Configurations** that work in any folder, without a `launch.json`: *Debug current file on PC-1403H (sc61)* and *Reset and stop*.
- **Builds** with sc61, the SC61860 assembler, including a problem matcher. No `tasks.json` is needed. Calc-U-1403 brings no assembler: set `c1403.sc61Path` to yours, or put `sc61` on the `PATH`.
- **Stepping:** *Step Into* goes through the PC-1403's switching between ROM banks: into a far call, it stops in the routine called, and *Step Out* of that routine stops right after the far call. *Step Into (Verbose)* (the toolbar's ⇩ in a circle, `Shift+Alt+F11`) stops in the switching too.
- **Commands:** *Build & Load* (`Cmd+Alt+L` / `Ctrl+Alt+L`), *Reset & Stop*, *All Reset & Stop* and *Create Debug Project…*; *Create Debug Project Here…* in the Explorer's context menu of a folder.
- **Settings** for the assembler, the port, ROM listings added to every session and the published ROM sources.

*Create Debug Project…* writes a PC-1403H program (`main.asm`, loaded at &8030), its project preset `debug.pc1403h` and a launch configuration. The preset moves BASIC's start behind &882F (`POKE &FF01,&30,&88` in RUN mode, then `NEW` in PRO mode), so BASIC leaves &8030–&882F to the code. F5 assembles the program, sets up the machine, loads the code, types its `CALL` and stops at its first line.

## Install

From the repository root:

```sh
tools/install_vscode_extension.sh products/calc-u-1403/vscode/calcu1403-debug
```

The script packages the extension as a `.vsix` and installs it with `code --install-extension`. Reload the VS Code window afterwards, and re-run the script whenever the extension changes. Don't copy or symlink this folder into `~/.vscode/extensions`: current VS Code never loads such extensions.

## Settings

| Setting | Default |
|---|---|
| `c1403.port` | `32140`, as in the app's Settings ▸ Debugger |
| `c1403.sc61Path` | `sc61` on the PATH |
| `c1403.romListings` | listings added to every session: a path, or `{path, source, bank}` (`bank` 08–0B: the PC-1403's ROM bank at 4000–7FFF) |
| `c1403.romSymbols` | symbol tables added to every session: a path, or `{path, bank}` |
| `c1403.romSources` | a folder, or a list of folders, with your clone of PC-1403-ROM: stepping into the PC-1403's ROM shows its annotated disassembly (`romSources` of the session) |

A step into ROM code that no listing or ROM source covers (the PC-1401's, PC-1402's and PC-1421's ROMs have no published source) shows a disassembly made on the fly, so the editor always stays on the instruction the CPU stands on.

## Configuration keys

On top of the app's attach keys (`preset`, `model`, `reset`, `stopOnEntry`, `program`, `listings`, `symbols`, `romSources`, `project`, `command`, `boot`), the extension understands:

| Key | Meaning |
|---|---|
| `currentFile` | `pc1403h`: debug the `.asm` in the editor |
| `build` | `{assembler: sc61, file}`: assembled before the session and on Build & Load; sc61 writes `<file>.bin` and `<file>.lst` beside the source |
| `buildTask` | a task to run instead of `build`, e.g. a Makefile target |
| `port` | the server port, if it isn't `c1403.port` |

sc61 stops at the first error; the Problems view shows it at its line. An error in an `INCLUDE`d file is shown at the `INCLUDE` line.

If breakpoints can't be set in `.asm` files, set `"debug.allowBreakpointsEverywhere": true`, or install a language extension for SC61860 assembly.
