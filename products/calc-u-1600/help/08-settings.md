# Settings of Calc-U-1600

The settings file, where it lies, and the keys every product of the family
has are described in [Settings](../../../library/help/08-settings.md). This
page lists what Calc-U-1600 adds: its file's name, the names it gives the
family's keys, and its own keys.

Calc-U-1600's settings file is `Calc-U-1600.ini`. **File ▸ Settings…**
opens the Settings window; a change applies at once.

![The Settings window](images/09-settings.png)

## The Settings window

The window has a list of pages at the left. It opens on the page you used
last, and the calculator stays usable while it is open. **Close** or Esc
closes it.

A setting you changed has a **↺** button at its right. Click it to go back
to the default; its tooltip says what that is. A number applies on Enter or
when you leave its field. The line at the foot says so if your changes can't
be saved.

**General**

- **Startup model:** the model to start with: the one used last, or always
  the same one (`[startup] model`). The line below says which model that is
  now.
- **Volume:** how loud the buzzer plays, 0 (off) to 100; you hear a change at
  once (`[sound] volume`, default 50).

**Models**

- **Startup presets:** one per model, see
  [Startup presets](#startup-presets) below.

**Folders** (desktop)

- **Save folder** and **Cassettes:** where your saved modules, disks and
  cassettes go ([Media](04-media.md)).
- **Traces:** where traces go (`[trace] folder`).
- **Serial ports:** where the serial port files go (`[serial] link-folder`;
  not on Windows).
- **Where file dialogs start:** see [Folders](#folders).

**Developer** (desktop)

- **Serial ports:** the path of each open port, with **Copy path**, or why it
  is closed ([COM ports](09-com-ports.md)). Not on Windows.
- **Debug server for VS Code:** **Let VS Code connect**, the port, the
  status, and **Disconnect** ([Debugger](07-debugger.md)).
- **Largest trace file:** in MB (`[trace] max-file-size-mb`).
- **App log keeps:** how much the app log keeps
  ([The app log](../../../library/help/08-settings.md#the-app-log)).

In the browser the window has the pages General and Models. General also has
the app log level and a note that your modules, disks and cassettes are kept
in the browser's storage for the page. On a phone held upright you see the
list first, then the page; **‹ Settings** goes back.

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
given as `fixed:<folder>`. On the page the first reads **Last used**, the
second, set with **Choose…**, **Fixed**; ↺ goes back to the folder last used.

| Key | On the Folders page | Where it applies |
|---|---|---|
| `[folders] presets` | Presets | **File ▸ Load Preset…** |
| `[folders] programs` | Programs | **File ▸ Load Program…** |
| `[folders] host-drive` | Host drive | **File ▸ Host Drive…** (the folder last mounted by default); one key for every model |

## Debug server

- `[debug] dap-enabled`: the debug server for VS Code (DAP, on 127.0.0.1
  only): `true` or `false`; `false` by default. In the window: **Developer ▸
  Let VS Code connect**.
- `[debug] dap-port`: the port of the debug server, 1024 to 65535; any other
  value counts as missing, and the port is 32168. In the window:
  **Developer ▸ Port**, which can't be changed while VS Code is connected.

Starting Calc-U-1600 with `--dap <port>` turns the server on for that run only
and leaves both keys as they are ([Debugger](07-debugger.md#one-time-installation)).

## Window

`[window] <key>` of the family has these keys here, all written by the
app:

- `[window] x`, `[window] y`: the window's left and top edge.
- `[window] width`, `[window] height`: the window's size; 900 by 700
  by default.
- `[window] settings-section`: the page the Settings window opens on.

The windows come back at their last normal size and place, never
maximised or full screen.
