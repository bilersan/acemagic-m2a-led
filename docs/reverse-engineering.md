# Reverse-engineering the AceMagic M2A Starship LEDs

## The problem

The vendor ships only a Windows GUI (`CYX_RGB_LED_Tool.exe`). The LEDs are not on
USB-serial (no CH34x chip) or HID, so the usual open-source AceMagic LED tools
don't apply. Disassembly of the Windows tool shows it resolves two functions,
`Out32` and `Inp32`, from `io.dll`. That `io.dll` is the well-known **InpOut32 /
InpOutx64** kernel-backed port-I/O shim. In other words: the tool talks to the
hardware purely through raw x86 I/O port reads and writes.

## The EC access protocol

All traffic goes through the Super-I/O index/data port pair:

- `0x4E` — index
- `0x4F` — data

A small sub-register protocol sits on top:

1. write `0x2E` to the index port, then a **selector** to the data port
2. write `0x2F` to the index port, then the value (or read it back) on the data port

Selectors:

| Selector | Meaning                                       |
|----------|-----------------------------------------------|
| `0x11`   | EC address, high byte                          |
| `0x10`   | EC address, low byte                           |
| `0x12`   | EC data at the selected address (read or write) |

So a single EC write is:

```
out(0x4E, 0x2E); out(0x4F, 0x11); out(0x4E, 0x2F); out(0x4F, addr_hi)
out(0x4E, 0x2E); out(0x4F, 0x10); out(0x4E, 0x2F); out(0x4F, addr_lo)
out(0x4E, 0x2E); out(0x4F, 0x12); out(0x4E, 0x2F); out(0x4F, value)
```

A read is identical but ends with `in(0x4F)` after selecting `0x12`.

### Controller signature

Reading `EC[0x2000]` returns `0x55` and `EC[0x2001]` returns `0x70` (or `0x71`).
The vendor tool checks this before doing anything; `ec_rw probe` reproduces it.

## Capturing the real LED registers safely

Guessing EC addresses on live hardware is dangerous — a bad write can reset the
machine. Instead, capture what the *official* tool does without letting it touch
the hardware:

1. Build a drop-in `io.dll` that exports `Out32`, `Inp32`, `IsInpOutDriverOpen`
   and `IsXP64Bit`, but **only logs** each call instead of performing real I/O.
2. Make the shim mirror the EC state machine so it can decode raw `Out32` calls
   into high-level `EC_WRITE[addr]=value` lines, and answer the signature probe
   (`0x2000 -> 0x55`, `0x2001 -> 0x70`) so the tool passes its self-check and runs
   all the button handlers.
3. Put the shim next to the tool, launch it, and click each button.

The captured log shows the tool only ever writes three EC cells: `0xC4FC` (effect
mode), `0xC422` (on/off), and `0x1060` (startup strobe) — which is the entire
register map documented in the README.

A reference shim is in [`../reverse-engineering/io_shim.c`](../reverse-engineering/io_shim.c).
Cross-compile it for 32-bit Windows (the vendor tool is 32-bit), e.g. on Linux:

```sh
i686-w64-mingw32-gcc -shared -O2 -o io.dll io_shim.c -Wl,--kill-at
```

`-Wl,--kill-at` keeps the exported names clean (`Out32`, not `Out32@8`). Place the
resulting `io.dll` next to the vendor tool, run the tool, click each button, and
read the resulting `cyx_io.log`.

## Mapping effect codes to behaviour

Capturing tells you *which* registers and values the tool uses, but not what each
value looks like. To label them, write each value to `0xC4FC` with `ec_rw` (these
are the real, tool-used registers, so they are safe on this model) and observe:

| `0xC4FC` | Top RGB strip            |
|----------|--------------------------|
| `0x00`   | rainbow                  |
| `0x01`   | off                      |
| `0x02`   | rainbow (similar to 0x00)|
| `0x03`   | breathe / heartbeat      |
| `0x04`   | color fade / transition  |

## Porting to other AceMagic models

The port protocol and the signature are likely shared across models, but the LED
register addresses are not. Repeat the shim capture with your model's vendor tool
to find its addresses, then drive them with `ec_rw` / `ledctl`.

## The ACPI-EC variant (S3A/F3A/CYX-family units)

A second hardware variant in the same CYX vendor-tool family puts the LED
registers in the **ACPI EC** address space instead of the Super-I/O EC RAM —
same effect-value semantics, different interface and register addresses. On
such a unit the SIO map above does **not** apply: the SIO EC RAM 0xC4xx region
holds dynamic sensor data instead, while writes to it are accepted and simply
go nowhere visible.

The interface is the classic ACPI EC transaction on ports `0x62` (data) and
`0x66` (status/command), polling IBF (status bit 0x02) / OBF (status bit 0x01):

- read:  `out(0x66, 0x80)`, `out(0x62, reg)`, wait OBF, `in(0x62)`
- write: `out(0x66, 0x81)`, `out(0x62, reg)`, `out(0x62, val)`

Verified register map (values observed live on an i9-12900H CYX unit; the
protocol notes match [Michi4/acemagic-s3a-rgb](https://github.com/Michi4/acemagic-s3a-rgb),
whose `docs/protocol.md` documents the same map decoded from `LedControl_S3A_F3A.exe`):

| Register | Meaning |
|----------|---------|
| `0xFC`   | RGB strip effect: `0x00` off, `0x01` auto (hidden in the GUI), `0x02` rainbow, `0x03` breathe, `0x04` color-cycle |
| `0x22`   | logo "lamp": bit0 on/off, written as read-modify-write |
| `0xD4`   | read-only status (values 1–3 observed; purpose unconfirmed) |

On Linux the same registers are reachable via the kernel EC debugfs
(`CONFIG_ACPI_EC_DEBUGFS` / `ec_sys`) — but only if the DSDT declares the EC as
a `PNP0C09` device. On the unit verified here the firmware declares none, so
`ec_sys` exposes nothing and user-space must do the raw port I/O itself; that
is what [`acec`](../acec.c) does (writes are restricted to `0xFC` and `0x22`).
