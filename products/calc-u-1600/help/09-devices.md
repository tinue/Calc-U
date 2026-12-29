# Devices of your own

A device is hardware you program yourself: a module for the 40-pin slot or
a peripheral for the 60-pin connector of a PC-1500 model or the PC-1600, written in C++
and compiled to a shared library. Use one when the hardware does something,
such as switching memory by its own rules, answering commands or reaching
files. For a module that is only memory, write a
[module definition](09-module-definitions.md) instead; for a ROM on the
60-pin connector, use a preset's [`bus-rom:`](10-preset-sections.md#bus-rom).

Devices work in the desktop app and in the harness, not in the browser and
not on the SC61860 models.

**A device is a program.** It runs with all your rights on the computer, and
Calc-U-1600 loads it without asking, also when a preset you downloaded
brings it along. Use only devices and presets from people you trust.

## Build a device

You need a C++20 compiler and one header,
[CalcuDevice.hpp](https://github.com/tinue/Calc-U/blob/main/products/calc-u-1600/device/CalcuDevice.hpp).
This device is a 16 KB RAM module for the PC-1500:

```cpp
#include "CalcuDevice.hpp"

namespace {

class MyRam : public calcu::device::Device {
    std::uint8_t ram_[0x4000]{};

    static bool mine(const Cycle& c) { return c.has(Contact40::Y0) && c.has(Contact40::DME0); }

    bool read(const Cycle& c, std::uint8_t& data) override {
        if (!mine(c)) return false;
        data = ram_[c.address & 0x3FFF];
        return true;
    }
    bool write(const Cycle& c, std::uint8_t data) override {
        if (!mine(c)) return false;
        ram_[c.address & 0x3FFF] = data;
        return true;
    }
};

} // namespace

CALCU_DEVICE(MyRam, {.name = "My RAM", .version = "1.0", .connectors = calcu::device::SlotPC1500})
```

1. Save it as `my-ram.cpp`, with `CalcuDevice.hpp` in the same folder.
2. Compile it. On macOS:

   ```sh
   c++ -std=c++20 -O2 -shared -fPIC -fvisibility=hidden -o my-ram.device.dylib my-ram.cpp
   ```

   On Linux, name the output `my-ram.device.so`. On Windows, use a Visual
   Studio developer prompt:

   ```bat
   cl /std:c++20 /O2 /LD /EHsc /utf-8 my-ram.cpp /Fe:my-ram.device.dll
   ```

3. Make the folder `Devices` in the [Calc-U folder](08-settings.md) and put the library into it.
4. Restart Calc-U-1600, choose the PC-1500 and then **My RAM** in the module
   picker. `MEM` shows 16,384 bytes more than without the module.

The [host drive module](09-host-drive.md#on-the-pc-1500-models) is a device
too, and a larger example:
[its source](https://github.com/tinue/Calc-U/tree/main/products/calc-u-1600/devices/hostdrive-1500)
has a ROM with BASIC commands, a window for them and files.

## Plug a device in

- **From the window:** devices in `Devices` appear at the start. A slot
  device is in the module picker. A device for the 60-pin connector has a
  button with its name, or, when several fit the model, a picker that shows
  **No bus device** until you choose one.
- **In a preset**, by its name or by its file:

  ```yaml
  slot-1: { name: My RAM }
  bus-device: { file: my-card.device }
  ```

  A module that works with a folder gets it from
  `host-drive: { folder: <folder> }` in the same preset.

  Leave the ending `.dylib`, `.so` or `.dll` out, and the preset works on every
  system that has the library beside it.
- **In the harness:** `attach slot-1 file:my-ram.device`, or
  `--devices <folder>` to load a whole folder at the start.

After you compile a device again, restart Calc-U-1600. The running app keeps the
library it has loaded.

## What a device can do

| Function | Called |
|---|---|
| `read`, `write` | for each bus cycle that reaches the plug; return `true` when the device answers |
| `snoop` | for the cycles something else answers (PC-1500 models) |
| `advance` | after each instruction, with the clocks that went by |
| `power` | when the computer is switched on or off, and at a Cold boot |
| `folder` | when you choose a folder with **File ▸ Host Drive…**, and when the device is plugged in and a folder is known |
| `save`, `restore` | for the harness's `state-save` and `state-restore` |

A device asks for `advance`, `snoop` and `folder` with `.wants`. Through
`host()` it writes to the app log, drives INHIBIT to replace the PC-1500's
system ROM and gets a folder for its own files, `Devices/<name> data`.
Interrupts, WAIT and panels in the window are not available. The full rules
are in the
[device specification](https://github.com/tinue/Calc-U/blob/main/docs/formats/device.md).

## When a device does not appear

The app log has one line for each device it could not use, with the reason.

| What you see | What to do |
|---|---|
| macOS says it could not check the library for malware | The file was downloaded. If you trust it, run `xattr -d com.apple.quarantine <file>` and restart the app |
| The device is not in the picker | Check that the name ends in `.device.dylib`, `.device.so` or `.device.dll`, that the file lies directly in `Devices`, and that `.connectors` names your model |
| The system cannot load the library | Compile it for the same processor as the app |
| A peripheral with its name is there already | Give each device a name of its own |
