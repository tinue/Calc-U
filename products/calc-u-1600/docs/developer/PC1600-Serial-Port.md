# PC-1600 virtual serial port

The emulated PC-1600's RS-232C port (TC8576F) is backed by a host
pseudo-terminal (macOS and Linux), so any serial application can talk to
it directly — in particular Sharp-Data-Exchange's `sde`. This document is
about the implementation; for using the port, see the help,
[COM ports](../../help/09-com-ports.md).

## How it works

**Transport: host pseudo-terminal.** `posix_openpt`/`grantpt`/`unlockpt`/
`ptsname` give a `/dev/ttysNNN` slave that any serial tool can open
like a real port. A stable `calcu1600-rs232c.serial` symlink is the documented
target, so the per-run `ttysNNN` name never leaks to the user. The
symlink lies directly in the save folder (**Settings ▸ Folders**, the
Calc-U folder), not in a folder of its own: programs know it by its path.

**Lifecycle: always active.** The port exists with the PC-1600 machine —
there is no enable switch, matching the real hardware's built-in port. The
machine's side is the library's serial port kind: `core/Serial/SerialPortCapability`
is the TC8576F's `SerialLink` over `calcu::peripherals::SerialPortQueues`
(component `rs232c`), with no thread and no host. The host side is a host
link: the library's peripherals session part (`calcu::peripherals::PeripheralsPart` in the
library's app session) holds one `calcu::peripherals::HostLinks`, whose
rule gives the RS-232C port `calcu1600-rs232c.serial` and the CE-158
`calcu1600-ce158.serial`; its `PtyHostLink`
(`library/peripherals/PtyHostLink.cpp`) is the
pseudo-terminal. A link lives as long as its port: it is made when a machine
with the port comes and closed, its file removed, when the port goes (a model
switch to a PC-1500, the CE-158 unplugged). A new machine with the same port
(Reset, Cold boot, a preset, the power cycle of an attach) keeps the link and
its file; `HostLinks::pump` moves the bytes before and after
each host call (`PeripheralsPart::beforeCall`, `afterCall`). The UART gets its peer when the port is first
taken, which the session's `HostLinks::machineChanged` does right after a
build, before the cold boot;
until then it runs standalone.

**Fidelity: internal line model + software flow-through.** XON/XOFF and
SHIFT-IN/SHIFT-OUT (`SETCOM"COM1:",…,X,N` / `…,N,S`) are in-band bytes
that pass straight through -- there's no device driver on the host side
to intercept them the way a real UART's flow-control layer would, so
XON/XOFF bytes just become part of the data stream as far as the host
app is concerned. In practice this makes `X` handshake tricky to use;
see "Calculator-side settings" below for the recommended alternative (no
handshake, paced with a delay instead). The RS-232C hardware lines are
modelled inside the TC8576F as the Toshiba data sheet and the ROM describe
them ([Ref/Serial-Parallel/PC-1600-CPC-TC8576.md](https://github.com/tinue/PC-1600-Ref/blob/main/Serial-Parallel/PC-1600-CPC-TC8576.md) §9.5): RTS/DTR
from the serial command register are forwarded via
`SerialLink::setControl()`, and the peer's CS/CD/DR are cached each
`tick()` into the parallel status register, bits 0/1/2. CS reads 0 when on,
CD and DR read 1 (the chip inverts two of the three inputs). The peer's RI
goes to the sub-CPU, which reports it as CI (`ON PHONE`, `WAKE$(1)`). A raw
PTY carries no modem lines, so the host link reports CTS and DSR permanently
asserted (DCD approximates "a program holds the serial port file open"; it stays on
until the machine has taken the last byte).
The chip's own /CTS is tied to GND (Service Manual §9-5), so the peer's CS
never holds the transmitter; it only reaches the ROM, which gates in
software when a `SNDSTAT` value asks it to. The receiver only takes bytes while the
ROM has it enabled (RxEN), which it does when a channel is opened; until
then incoming bytes wait in the PTY.

**Baud pacing.** `TC8576F::tick(tstates)` accumulates SC-7852 T-states
and, once per emulated character time (from the PR7 prescaler and the
PR1:PR0 divisor: at the ROM's prescaler, baud = 76800 / divisor), shifts
one queued TxD byte onto the link and pulls one
RxD byte off it. TxRDY drops only when the 512-byte TX FIFO fills, which
paces the ROM's transmit loop to the wire. `PtyHostLink` adds fd-level
back-pressure on the RX side: its reader thread stops draining the
master once its RX ring passes an 8 KB high-water mark, so a blocking
sender stalls — the PTY stand-in for a real RTS drop. The machine's received
queue takes up to the same 8 KB (`SerialPortQueues::kReceiveLimit`); the
rest waits in the host link.

## Calculator-side settings

How to set up the port and exchange programs with Sharp-Data-Exchange is in
the help, [COM ports](../../help/09-com-ports.md). Why the guide
recommends those settings:

- **No handshake** (`SETCOM …,N,N`), because XON/XOFF bytes pass straight
  through (see *Fidelity* above).
- **`RCVSTAT "COM1:",28`** disables the CTS/CD/DSR handshake checks
  entirely, which is the right choice against the host link: a raw PTY
  carries no real modem lines, so it just reports CTS/DSR
  asserted -- a "must be high" check (`24`, which enables the CTS check)
  passes without testing anything. On real PC-1600 hardware talking to a
  real UART, use `24` (or the matching `SNDSTAT` value) instead, since
  genuine RTS/CTS flow control is meaningful there.
- **`sde --device pc1600emul`** paces the transfer instead of relying on
  XON/XOFF.

## Headless

The harness drives the port without a window: on a PC-1600 (`model PC-1600`, or a preset
such as `examples:pc1600/interfaces/setcom1600.pc1600`),

- `c1600 serial rs232c feed <file> [hold=<n>]` — the file's bytes are what
  the port receives, one in each character time at the speed the program
  set, the first `n` character times silent;
- `c1600 serial rs232c capture <file>` — what the port sends, into a file;
- `c1600 serial rs232c link` — a pseudo-terminal for a live transfer (the
  reply gives its path in the run's save folder); a run with a link does
  not repeat exactly;
- `c1600 serial rs232c report` — the speed, how many bytes fed were taken,
  and everything the port sent, as text.

The CE-158's port is the same with `ce158`; its report adds what was sent
to its printer port.

## Known limitations

See `TODO.md` for the still-open items (the exact on-wire `SAVE"COM1:"`
framing and a socket-transport follow-on) and
`docs/developer/PC1600-Core-Limitations.md` for what isn't modelled (the RS-232C/SIO
connector mux, bit-level line timing).
