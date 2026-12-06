# Calc-U-1600 Debugger for VS Code

Debugs machine code on the Calc-U-1600 emulator:
- LH5801 on the PC-1500 / 1500A
- Z80 (SC7852) and LH5803 on the PC-1600

The debug adapter runs inside the emulator, as a DAP server on 127.0.0.1. This extension connects to it and provides:
- **Configurations** that work in any folder, without a `launch.json`: *Debug current file on PC-1600 (zasm)*, *Debug current file on PC-1500A (sdas)* and *Reset and stop*.
- **Builds** with zasm (PC-1600) and sdaslh5801 (PC-1500), including problem matchers. No `tasks.json` is needed.
- **Commands:** *Build & Load* (`Cmd+Alt+L` / `Ctrl+Alt+L`), *Reset & Stop*, *All Reset & Stop* and *Create Debug Project…*; *Create Debug Project Here…* in the Explorer's context menu of a folder.
- **Settings** for the assembler paths, the port, ROM listings added to every session and the published ROM sources.

The user manual is the help's Debugger chapter, `products/calc-u-1600/help/07-debugger.md` in the source repository (https://calc-u.org/1600/).

## Install

From the repository root:

```sh
tools/install_vscode_extension.sh products/calc-u-1600/vscode/calcu1600-debug
```

The script packages the extension as a `.vsix` and installs it with `code --install-extension`. Reload the VS Code window afterwards, and re-run the script whenever the extension changes. Don't copy or symlink this folder into `~/.vscode/extensions`: current VS Code never loads such extensions.

## Settings

| Setting | Default |
|---|---|
| `c1600.port` | `32168`, as in the app's Settings ▸ Debugger |
| `c1600.zasmPath` | `$CALCU_ZASM`, else `zasm` on the PATH |
| `c1600.sdccBinPath` | `$CALCU_SDCC_BIN`, else the PATH |
| `c1600.romListings` | listings added to every session: a path, or `{path, source, cpu, bank, me, pu, pv}` |
| `c1600.romSymbols` | `.SYMBOLS:` tables added to every session: a path, or `{path, cpu, bank, me, pu, pv}` |
| `c1600.romSources` | a folder, or a list of folders, with your clones of PC-1600-ROM and PC-1500-ROM: stepping into the ROM shows its annotated disassembly (`romSources` of the session) |

`bank` is the PC-1600 Z80's page bank, `0` to `7`; page B's (4000–7FFF) bank 3 is one ROM chip with two halves, `"3a"` (P1-B3) and `"3b"` (the hidden P1-B3B), and a plain `3` there is refused.

A step into ROM code that no listing or ROM source covers shows a disassembly made on the fly, so the editor always stays on the instruction the CPU stands on.

## Configuration keys

On top of the app's attach keys (`preset`, `reset`, `stopOnEntry`, `program`, `listings`, `symbols`, `romSources`, `project`, `command`, `boot`; see the manual), the extension understands:

| Key | Meaning |
|---|---|
| `currentFile` | `pc1600` or `pc1500a`: debug the `.asm` in the editor |
| `build` | `{assembler: zasm \| sdas, file}`: assembled before the session and on Build & Load |
| `buildTask` | a task to run instead of `build`, e.g. a Makefile target |
| `port` | the server port, if it isn't `c1600.port` |

If breakpoints can't be set in `.asm` files, set `"debug.allowBreakpointsEverywhere": true`, or install a language extension for LH5801 or Z80 assembly.
