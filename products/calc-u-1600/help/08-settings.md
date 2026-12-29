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

- **Startup model:** the model used last, or always the default model of one
  group (`[startup] model`). The line below says which model that is now.
- **Volume:** how loud the buzzer plays, 0 (off) to 100; you hear a change at
  once (`[sound] volume`, default 50).

**Models**

Models with the same ROM share a row. Where there is nothing to choose, the
row shows text; on a phone it leaves it out.

![The Models page of the Settings window](images/08-settings-models.png)

- **Default model:** the model that stands for its row: the one the model
  picker starts with a click, and the startup model of its group
  ([Default models](#default-models)).
- **ROM:** the ROM the default model starts with ([ROMs](#roms)). It is
  disabled while the default model has only one, as the PC-1500A; the
  PC-1500's comes back with the PC-1500.
- **Startup preset:** what the models of the row start with
  ([Startup presets](#startup-presets)). **Missing: <file>** marks one whose
  file is gone; the line at the foot says so on every page, and the model
  starts without a preset.

**Folders** (desktop)

- **Calc-U folder:** where everything the app writes for you goes
  (`[storage] save-folder`, by default `~/Calc-U-1600`). **Change…** chooses
  another folder; the files in the old one stay there. **Open in Finder**
  (Windows: **Open in Explorer**, Linux: **Open folder**) shows it. If the app
  cannot write to the folder, the line below the path says so, and nothing is
  saved until you connect the disk or choose another folder.
- The app makes one folder in it for each kind of file: `Memory modules`,
  `RAM cards`, `Floppies`, `Cassettes` ([Media](04-media.md)), `Screenshots`
  and `Traces`. A folder `Devices` that you make there holds your own
  [devices](09-devices.md). The serial port files ([COM ports](09-com-ports.md)) lie
  directly in the Calc-U folder.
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

`[preset] <model>` of the family has one key per group of models here, named
after its first model:

<!-- generated: models (tools/gen_models.py) -->

- `[preset] PC-1261`: for the PC-1261; empty: none.
- `[preset] PC-1350`: for the PC-1350 and PC-1350J; empty: none.
- `[preset] PC-1360`: for the PC-1360; empty: none.
- `[preset] PC-1401`: for the PC-1401 and PC-1402; empty: none.
- `[preset] PC-1403`: for the PC-1403 and PC-1403H; empty: none.
- `[preset] PC-1421`: for the PC-1421; empty: none.
- `[preset] PC-1460`: for the PC-1460; empty: none.
- `[preset] PC-1475`: for the PC-1475; empty: none.
- `[preset] PC-1500`: for the PC-1500, PC-1500A, PC-1500D and PC-1501; empty: none.
- `[preset] PC-1600`: for the PC-1600; empty: none.

<!-- end generated -->

The first start sets each to its bundled startup preset: the CE-150 and a
CE-163F on the PC-1500, PC-1500A, PC-1500D and PC-1501, the CE-1600P with its floppy and a
CE-1600M and a CE-1601M (a RAM disk) on the PC-1600, a 32 KB RAM card on the
PC-1360, the PC-1460 and the PC-1475. The PC-1403 and PC-1403H start with their memory cleared; the
PC-1261, PC-1350, PC-1350J, PC-1401, PC-1402 and PC-1421 have none. The PC-1500
row has a second bundled preset, **CE-150 + CE-157**, for typing katakana on
the PC-1500D and PC-1501.

A startup preset is applied at each start and each switch to one of its
models ([Presets](06-presets.md)). One with `family:` works for every model of
its row. One with `model:` works only for that model: **Choose…** takes it
when it names the default model, and a switch to the other model builds that
model bare, with a notice.

Calc-U-1600 1.0.0 had one startup preset for the PC-1500 and one for the
PC-1500A. The first start of this release keeps the one of the model you
started with, else the PC-1500A's. If they were different files of your own,
the app log names the one that was dropped.

## Default models

`[default-model]` says which model stands for its group; empty is the
one named below. In the window: **Models ▸ Default model**.

- `[default-model] PC-1350`: `PC-1350` or `PC-1350J`; empty: the PC-1350.
- `[default-model] PC-1401`: `PC-1401` or `PC-1402`; empty: the PC-1402.
- `[default-model] PC-1403`: `PC-1403` or `PC-1403H`; empty: the PC-1403H.
- `[default-model] PC-1500`: `PC-1500`, `PC-1500A`, `PC-1500D` or `PC-1501`; empty: the PC-1500A.

`[startup] model` names a group by its first model, as `PC-1500` for the
PC-1500, PC-1500A, PC-1500D and PC-1501; the default model of that group starts.

## ROMs

`[rom]` says with which ROM a model starts, at each start and each switch to
it. In the window: **Models ▸ ROM**.

- `[rom] PC-1500`: `A01`, `A03` or `A04`; empty: A04.
- `[rom] PC-1600`: `New` or `Old`; empty: New.
- `[rom] PC-1360`: `5` or `2`; empty: 5.
- `[rom] PC-1350`: `1` or `0`; empty: 1.
- `[rom] PC-1350J`: `1` or `0`; empty: 1.

A startup preset that names a ROM (`model: PC-1500:A03`) keeps its own. A
preset you load yourself doesn't follow the setting: with `model:` and no ROM
it runs with A04 or New, with `family:` it keeps the ROM that runs. If the
files of the ROM you set are missing, the model starts with its default ROM
and a notice says why.

## Folders

`[folders] <kind>` of the family has five kinds here. Each is where a file
dialog starts: the folder last used (written by the app), or a fixed folder
given as `fixed:<folder>`. On the page the first reads **Last used**, the
second, set with **Choose…**, **Fixed**; ↺ goes back to the folder last used.

| Key | On the Folders page | Where it applies |
|---|---|---|
| `[folders] presets` | Presets | **File ▸ Load Preset…** |
| `[folders] programs` | Programs | **File ▸ Load Program…** |
| `[folders] host-drive-1600` | Host drive ▸ PC-1600 | **File ▸ Host Drive…** on the PC-1600 |
| `[folders] host-drive-1500` | Host drive ▸ PC-1500 | **File ▸ Host Drive…** on the PC-1500, PC-1500A, PC-1500D and PC-1501 |
| `[folders] host-drive-1403` | Host drive ▸ PC-1403 | **File ▸ Host Drive…** on the SC61860 models with a disk drive port |

The host drive's folder is also the one a [device](09-devices.md) gets when you
plug it in without choosing a folder. For the PC-1500 models it is `Host drive` in
the Calc-U folder until you choose one.

The host drive has three folders because these models can't read each other's
program files: the headers differ.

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
