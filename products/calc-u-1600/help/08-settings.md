# Settings of Calc-U-1600

The settings file, where it lies, and the keys every product of the family
has are described in [Settings](../../../library/help/08-settings.md). This
page lists what Calc-U-1600 adds: its file's name, the names it gives the
family's keys, and its own keys.

Calc-U-1600's settings file is `Calc-U-1600.ini`. **File ▸ Settings…**
opens the settings dialog; a change applies at once.

![The Settings dialog](images/09-settings.png)

## The dialog

- **General ▸ Startup model:** the model to start with: the one used last,
  or always the same one (`[startup] model`).
- **Sound ▸ Volume:** how loud the buzzer plays, 0 (off) to 100; you hear a
  change at once (`[sound] volume`, default 50).
- **Startup presets:** one per model, see
  [Startup presets](#startup-presets) below.
- **Storage ▸ Save folder** and **Cassettes:** where your saved modules, disks
  and cassettes go ([Media](04-media.md)).
- **Folders:** where the file dialogs start, see [Folders](#folders).
- **Tracing:** the trace folder and the size limit of a trace (the
  family's keys).
- **Serial ports ▸ Link folder:** where the serial port files go, with
  their current paths while the ports are open
  ([COM ports](09-com-ports.md)). Not on Windows.
- **Debugger:** the debug server for VS Code, its port, its status, and
  **Disconnect** ([Debugger](07-debugger.md)).
- **App log ▸ App log level:** how much the app log keeps
  ([The app log](../../../library/help/08-settings.md#the-app-log)).

The Web frontend shows the startup model, the startup presets, the
volume, the app log level and, under Storage, a note that it keeps your modules, disks and cassettes in the
browser's storage for the page.

## Startup presets

`[preset] <model>` of the family has one key per model here:

- `[preset] PC-1500`: the startup preset of the PC-1500; empty: none.
- `[preset] PC-1500A`: the startup preset of the PC-1500A; empty: none.
- `[preset] PC-1600`: the startup preset of the PC-1600; empty: none.
- `[preset] PC-1403H`: the startup preset of the PC-1403H; empty: none.
- `[preset] PC-1403`: the startup preset of the PC-1403; empty: none.
- `[preset] PC-1401`: the startup preset of the PC-1401; empty: none.
- `[preset] PC-1402`: the startup preset of the PC-1402; empty: none.
- `[preset] PC-1360`: the startup preset of the PC-1360; empty: none.

The first start sets each to the model's bundled startup preset: the
CE-150 and a CE-163F on the PC-1500 and PC-1500A, the CE-1600P with its
floppy and a CE-1600M and a CE-1601M (a RAM disk) on the PC-1600, a
32 KB RAM card on the PC-1360. The PC-1403H and PC-1403 start with their
memory cleared; the PC-1401 and PC-1402 have none.

A startup preset is applied at each start and each switch to its model
([Presets](06-presets.md)).

## Default models and ROMs

These settings are in the settings file only: quit the app and edit it.

Models with the same ROM form a group. `[default-model]` says which model
stands for its group; empty is the most powerful one.

- `[default-model] PC-1401`: `PC-1401` or `PC-1402`; empty: the PC-1402.
- `[default-model] PC-1403`: `PC-1403` or `PC-1403H`; empty: the PC-1403H.
- `[default-model] PC-1500`: `PC-1500` or `PC-1500A`; empty: the PC-1500A.

`[rom]` says with which ROM a model starts, at each start and each switch to
it:

- `[rom] PC-1500`: `A01`, `A03` or `A04`; empty: A04.
- `[rom] PC-1600`: `New` or `Old`; empty: New.

A startup preset that names a ROM (`model: PC-1500:A03`) keeps its own. A
preset you load yourself doesn't follow the setting: without a ROM it runs
with A04 or New. If the files of the ROM you set are missing, the model
starts with its default ROM and a notice says why.

## Folders

`[folders] <kind>` of the family has three kinds here. Each is where a file
dialog starts: the folder last used (written by the app), or a fixed folder
given as `fixed:<folder>`.

| Key | Dialog label | Where it applies |
|---|---|---|
| `[folders] presets` | Presets folder | **File ▸ Load Preset…** |
| `[folders] programs` | Programs folder | **File ▸ Load Program…** |
| `[folders] host-drive` | Host drive folder | **File ▸ Host Drive…** (the folder last mounted by default); one key for every model |

## Debug server

- `[debug] dap-enabled`: the debug server for VS Code (DAP, on 127.0.0.1
  only): `true` or `false`; `false` by default. In the dialog: **Debugger ▸
  Debug server (DAP)**.
- `[debug] dap-port`: the port of the debug server, 1024 to 65535; any other
  value counts as missing, and the port is 32168. In the dialog:
  **Debugger ▸ Port**.

Starting Calc-U-1600 with `--dap <port>` turns the server on for that run only
and leaves both keys as they are ([Debugger](07-debugger.md#one-time-installation)).

## Window

`[window] <key>` of the family has these keys here, all written by the
app:

- `[window] x`, `[window] y`: the window's left and top edge.
- `[window] width`, `[window] height`: the window's size; 900 by 700
  by default.

The windows come back at their last normal size and place, never
maximised or full screen.
