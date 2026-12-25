# Introduction

Calc-U-1600 emulates thirteen Sharp pocket computers of two families:

- the **PC-1500**, the **PC-1500A** and the **PC-1600**, with their memory
  modules, the CE-150 and CE-1600P plotters with their cassette
  interfaces, the CE-1600F floppy drive and the CE-158 interface;
- the **PC-1403H**, **PC-1403**, **PC-1401**, **PC-1402**, **PC-1421**, **PC-1460**, **PC-1360**,
  **PC-1350**, **PC-1350J** (the Japanese PC-1350) and **PC-1261**, all built around the
  SC61860 processor, with the CE-126P printer and its cassette interface,
  the CE-140F floppy drive and RAM cards.

This help calls the PC-1403H, PC-1403, PC-1401, PC-1402, PC-1421 and PC-1460 together the
**PC-14xx**, and the PC-1360, PC-1350 and PC-1350J the **PC-13xx**; the PC-1261 is in neither. A folder on your computer can be a drive of the PC-1600, the
PC-1403H, the PC-1403, the PC-1460 and the PC-1360, and the serial ports of the PC-1600
and the CE-158 connect to your computer.

Calc-U-1600 runs as a desktop program on macOS, Linux and Windows, and in
the browser ([The browser version](02-getting-started.md#the-browser-version)).
This help describes both; where the browser differs, it says so.

![A PC-1600 with the CE-1600P plotter, after plotting four rectangles](images/01-app-overview.png)

And a PC-1403H with the CE-126P printer, after printing a calendar:

![A PC-1403H with the CE-126P printer, after printing a calendar](images/01-app-overview-pc1403h.png)

The window has three parts:

- **The faceplate** (the keys and the LCD) at the top.
- **The control bar** below it: the model, the memory slots and the
  peripherals.
- **The panels** at the bottom: the INSPECTOR and the printer's paper,
  plus the CE-158's printer output while a CE-158 is plugged in.

What plugs into which computer, first the PC-1500 and PC-1600 family:

```mermaid
flowchart LR
    App["Calc-U-1600"] --> Model{"Model"}
    Model --> P15["PC-1500 / PC-1500A"]
    Model --> P16["PC-1600"]
    P15 --> S["Memory slot<br/>(CE-151, CE-155, CE-161, CE-1638, …)"]
    P15 --> C150["CE-150 plotter"]
    P15 --> C158["CE-158 interface<br/>(serial and printer port)"]
    P16 --> S1["Slot 1 / Slot 2<br/>(CE-1600M, CE-1601M, superRAM r4, …)"]
    P16 --> C16P["CE-1600P plotter"] --> C16F["CE-1600F floppy drive"]
    P16 --> C150
    P16 --> C158
    P16 --> COM["Built-in RS-232C port"]
    P16 --> S3["Drive S3:<br/>(a folder on your computer)"]
    C158 --> Host["Your computer<br/>(serial port file)"]
    COM --> Host
```

And the PC-14xx, the PC-13xx and the PC-1261:

```mermaid
flowchart LR
    App["Calc-U-1600"] --> P01["PC-1401 / PC-1402 / PC-1421"]
    App --> P03["PC-1403H / PC-1403"]
    App --> P46["PC-1460"]
    App --> P60["PC-1360"]
    App --> P50["PC-1350 / PC-1350J"]
    App --> P12["PC-1261"]
    P12 --> C126
    P50 --> Card["One slot<br/>(RAM card, 8 or 16 KB)"]
    P50 --> C126
    P60 --> Cards["Slot 1 / Slot 2<br/>(RAM cards, 2 to 32 KB)"]
    P46 --> Card1["One slot<br/>(RAM card, 2 to 32 KB)"]
    P01 --> C126["CE-126P printer<br/>with cassette interface"]
    P03 --> C126
    P46 --> C126
    P60 --> C126
    P03 --> C140["CE-140F floppy drive<br/>(X: and Y:)"]
    P60 --> C140
    P46 --> C140
    P03 --> HD["Host drive<br/>(a folder on your computer)"]
    P60 --> HD
    P46 --> HD
```

## Where to go next

- [Getting started](02-getting-started.md): the faceplate, the keyboard,
  Copy Screen and Paste Text on these models; the window, the control bar
  and the menus are in the family's
  [Getting started](../../../library/help/02-getting-started.md).
- [Memory modules, RAM cards and floppy disks](04-media.md),
  [printers, plotters, drives and the CE-158](05-peripherals.md),
  [presets](06-presets.md).
- [Product topics](09-product-topics.md): loading BASIC and machine-code
  programs, the COM ports, a folder as a drive, and more.
