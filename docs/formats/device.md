# Devices

A **device** is a peripheral of Calc-U-1600 written in C++ and compiled to
a shared library: hardware with logic of its own, for a 40-pin module slot
or the 60-pin system bus. A module that is only memory is a module
definition ([modules.md §1](modules.md#1-module-definition)).

The interface is one header,
`products/calc-u-1600/device/CalcuDevice.hpp`, standard library only. This
file says what both sides hold to; the header names every contact and
constant. The bundled example is
`products/calc-u-1600/devices/hostdrive-1500/`.

Interface version: **1**. Platforms: the desktop app and the harness on
macOS, Windows and Linux. The Web app loads no device. Models: the PC-1500,
PC-1500A, PC-1500D, PC-1501 and PC-1600.

## 1. The file

| Platform | Name |
|---|---|
| macOS | `<name>.device.dylib` |
| Linux | `<name>.device.so` |
| Windows | `<name>.device.dll` |

A device is built for one platform and one processor. It is loaded into
Calc-U's process and runs with all of the user's rights. Calc-U asks
nothing before it loads one, wherever the file lies, also when a preset
names it.

**Where devices are found.** At the start, in this order, each folder's
files by name and without its subfolders:

1. the devices bundled with Calc-U;
2. the folder of the harness's `--devices`;
3. `Devices` in the Calc-U folder.

A preset (`file:`, [preset.md §3.6](preset.md#36-devices-1600)) and the
harness (`attach <place> file:<path>`) load a device from any path. A path
with another platform's suffix, with `.device` alone or with neither is
completed with this platform's suffix. The file then stays in the
catalogue until the program ends. A library is never unloaded, so a device
that is compiled again is used from the next start on.

**What is refused.** Each with the file and the reason: a warning in the
app log for a file of a folder, the command's or the preset's refusal for a
file that was named.

- The system cannot load the library.
- It does not export `calcuDeviceTable`.
- Its interface version is not Calc-U's.
- Its table is shorter than version 1's, or a function in it is missing.
- It has no name or version; or the name starts with `.` or a space, ends
  with a space, or holds one of `/ \ : * ? " < > |` or a line end.
- It fits no connector.
- A peripheral with its name is there already, from another file.

## 2. The boundary

The library exports one C function:

```cpp
extern "C" const calcu::device::DeviceTable* calcuDeviceTable();
```

`DeviceTable` holds its own size, the interface version, the `Info` and
pointers to plain C functions; `HostTable`, handed to `create`, holds
Calc-U's. Nothing else crosses: no `std::` type, no exception, no memory
that the other side frees. Device and Calc-U may so be built by different
compilers and with different settings. A later member goes at the end of a
table and does not change the version; a change to what is there does.

`CALCU_DEVICE(Class, {…})` writes the function and the table for a class
derived from `calcu::device::Device`. An exception that leaves one of the
class's functions ends there: it is logged as an error, and the call counts
as `false`.

## 3. Info

| Member | Meaning |
|---|---|
| `name` | Shown to the user; the name in a preset (`name:`) and in `attach`; unique among all peripherals |
| `version` | The device's own; kept in a machine state |
| `connectors` | Where it can be plugged in, one or more of `SlotPC1500`, `Slot1PC1600`, `Slot2PC1600`, `BusPC1500`, `BusPC1600`. The PC-1500D counts as a PC-1500, the PC-1501 as a PC-1500A |
| `wants` | What it asks for: `Time` (`advance`), `Snoop` (`snoop`), `Folder` (`folder`). A function not asked for is never called |

A slot device goes into the places `slot-1` and `slot-2`, a bus device into
the place `bus-device`, which takes one device.

## 4. Cycles

A device sees the contacts of its plug and never which machine it is in.
`Cycle` holds:

| Member | Meaning |
|---|---|
| `contacts` | Bit *n*: contact *n*. Set means the signal is asserted, whatever its voltage. Address, data and read/write are not in it |
| `address` | The address lines; the port of an I/O cycle |
| `connector` | `40` or `60` |
| `forWrite` | A write cycle |
| `io` | An I/O cycle of the PC-1600 |
| `debug` | A debugger or loader, not the processor |

- **`read`** returns true with the byte when the device drives the data bus,
  else false.
- **`write`** returns true when the write is the device's.
- **`debug` cycles.** A read must have no effect at all: the INSPECTOR and the
  debugger read whole pages at any time. A write stores the byte even where
  the hardware protects it.
- **Internal memory goes first.** On the PC-1500 the device is offered the
  addresses no internal memory answers, and C000–FFFF while it holds
  INHIBIT.
- **`snoop`** gets, on the PC-1500 models only, the processor's memory cycles
  that the device did not answer, with the byte on the bus.
- The 40-pin slot of the PC-1500 gets no ME1 cycles.

## 5. Calls

Every call comes on one thread. `host()` may be used on that thread only,
and not in the constructor of a static object. A device may run threads of
its own.

- **Life.** `create` when the device is plugged in, `destroy` when it is
  unplugged or its machine ends. While a machine is rebuilt two instances can
  exist; only one has power. A device touches files and the like only after
  `power(On)`.
- **`power`:** `On`, `Off` (the plug has no supply) and `Lost` (a cold boot:
  what no battery of the device keeps is gone; `Off` comes before it, `On`
  after it). Plugging in is followed by `On` when the machine is on.
- **`advance(clocks)`:** emulated time went by, after each instruction, and in
  small steps while the processor sleeps or is off. `host().clockHz()` is the
  number of clocks in a second.
- **`folder(path)`:** the folder of File ▸ Host Drive… or `host-drive:`, in
  UTF-8 with `/`; `""` for none. A device that asks for it is the host drive
  of a model without a drive of its own ([§7](#7-the-pc-1500s-host-drive)).
  When it is plugged in without `host-drive:`, it gets the folder of the
  PC-1600's `S3:` if that is mounted, else the one chosen in this session, else,
  in the app, the start folder of the settings; in the harness none.
  In a preset, `slot-1:` with such a device and `host-drive:` go together.
- **`save` / `restore`:** the device's whole state for the harness's
  `state-save`. `save` that returns false has the state refused with the
  device's name. The state of another version of the device is refused.
- **`host().setInhibit(on)`:** contact INHIBIT. While it is set, the system
  ROM of a PC-1500 does not answer. No effect on the PC-1600.
- **`host().dataFolder()`:** `Devices/<name> data` in the Calc-U folder, made
  when it is asked for; `""` when there is no Calc-U folder.
- **`host().log(level, text)`:** a line in the app log, after the device's
  name.

Not in version 1: interrupts, WAIT, INHIBIT and snooping on the PC-1600, and
a panel, paper or keys of its own.

## 6. Building

C++20, one include path, symbols hidden, the class in an unnamed namespace:

```sh
# macOS (Linux: my-card.device.so)
c++ -std=c++20 -O2 -shared -fPIC -fvisibility=hidden -I <folder of the header> \
    -o my-card.device.dylib my-card.cpp
```

```bat
rem Windows, in a Visual Studio developer prompt
cl /std:c++20 /O2 /LD /EHsc /utf-8 /I <folder of the header> my-card.cpp /Fe:my-card.device.dll
```

The released macOS app has the entitlement
`com.apple.security.cs.disable-library-validation`, without which macOS
refuses it every library that is not signed by the app's own team. macOS
still blocks a device that was downloaded, until the user takes the
quarantine flag from it.

## 7. The PC-1500's host drive

The bundled device `Host drive` (`hostdrive-1500`) is a module for the
40-pin slot of the PC-1500 models:

| Addresses | Contents |
|---|---|
| 0000–3FFF | 16 KB RAM, whatever PV is; a cold boot clears it |
| 8000–87FF, PV low | The window in which its ROM asks for files (`hostdrive.asm`) |
| 8800–9FFF, PV low | Its ROM, a keyword module named `HOST` with `CSAVE`, `CLOAD` and `HDIR` |

At each reset the module chooses its own table for the `F0xx` tokens
(`OPN_TBL`, 79D1H), as `OPN "HOST"` does.

Its files are those of the Pocket Pi 1500 (`SDSAVE`, `SDLOAD`), so that both
can work in one folder. Words have the high byte first.

| File | Contents |
|---|---|
| Program | The BASIC lines as they are in memory, then `FF` |
| Machine code | Load address (2 bytes), start address (2 bytes, `0000` for none), then the bytes |

Neither has a mark or a name. `CLOAD` takes only a file that is a program from
end to end: at least one line, each with its number (above 0 and rising), its
length and `0D` as its last byte, then `FF` as the file's last byte. `CLOAD M`
takes every other file, but not one that starts like a CE-158 file (`01`, any
byte, `COM`) or like the Pocket Pi's file for several banks (`FF`, `B`), one
with no byte of code, and one that would end behind FFFFH. Refused files give
ERROR 61.

`CLOAD M` jumps to the start address, as the CE-150 does, with the statement
pointer in Y; the code ends with `VEJ (E2)`. The Pocket Pi calls it, and there
the code ends with `RTN`.

A name is a path below the folder, its parts separated by `/`, found in any
case. A part that is empty, starts with `.`, ends with `.` or a space, or
holds one of `\ : * ? " < > |` is refused, and so is a link that leads out
of the folder. When the last part holds no `.`, `.BAS` is added to it, or
`.BIN` for the `M` forms; `CLOAD` then tries the name as typed if there is no
such file. `HDIR` adds nothing. A file is written beside the old one and then takes its place.
