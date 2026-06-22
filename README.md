# AceMagic M2A Starship — Linux LED Control

Userspace control of the RGB light strip and the bottom "logo projector" light on
the **AceMagic M2A Starship** mini PC, from Linux — no Windows tool required.

The vendor only ships a Windows GUI (`CYX_RGB_LED_Tool.exe`). These LEDs are **not**
on USB-serial or HID, so the usual open-source AceMagic LED utilities don't apply.
They are driven by the **Embedded Controller (EC)** through the Super-I/O index/data
ports `0x4E`/`0x4F`. This repo provides:

- **`ec_rw`** — a tiny C tool to probe / read / dump / write EC registers.
- **`ledctl`** — a friendly wrapper that exposes the LED functions.

> ⚠️ **Raw hardware access.** Both tools poke x86 I/O ports and must run as root
> (`ioperm`). Writing *undocumented* EC addresses can hang or power-cycle the
> machine. Only the registers documented below are verified safe on this model.
> Use at your own risk.

## Quick start

```sh
make
sudo ./ec_rw probe          # verify you are talking to the right controller
sudo ./ledctl status
sudo ./ledctl rgb breathe
sudo ./ledctl logo off
```

`ec_rw probe` should print:

```
EC[0x2000]=0x55 EC[0x2001]=0x70 (expect 0x55, 0x70/0x71)
*** SIGNATURE MATCH - protocol verified ***
```

If you do **not** get a signature match, your unit's firmware/EC differs — do not
write any registers blindly. See "Other models" below.

## Register map (verified)

The box has two **independent** lights:

| Register     | Light                          | Values |
|--------------|--------------------------------|--------|
| `EC[0xC4FC]` | Top RGB strip — effect mode    | `0x00` rainbow · `0x01` off · `0x02` rainbow · `0x03` breathe/heartbeat · `0x04` color fade |
| `EC[0xC422]` | Bottom white "logo" projector  | `0x01` on · `0x00` off |
| `EC[0x1060]` | Startup init strobe (`0x80`)   | written once by the vendor tool at launch; does not latch and is not needed at runtime |

Notes:

- The RGB effect applies **immediately** when you write `0xC4FC` — there is no
  separate commit step.
- The two lights are fully independent.
- This firmware exposes **preset effects only — there is no arbitrary RGB color
  register.** You can pick an effect, not a specific colour.
- The bottom light is a *gobo* (stencil) projector. On OEM/white-label units the
  logo film is often missing or blank, so you may only see a plain white spot.
  That is optical/mechanical and cannot be changed in software (this tool only
  switches that light on and off).

## `ledctl` usage

```
sudo ledctl rgb {rainbow|breathe|fade|off}   # top RGB strip effect
sudo ledctl logo {on|off}                    # bottom projector
sudo ledctl status                           # read current registers
sudo ledctl raw <reg-hex> <val-hex>          # escape hatch, e.g. raw 0xC4FC 0x02
```

## Install

```sh
make
sudo make install          # installs ec_rw and ledctl into /usr/local/bin
```

## Running without a password (optional)

To let a non-root service drive the LEDs (for example, tying effects to system
state), add a sudoers rule (adjust the user and paths):

```
# /etc/sudoers.d/ledctl
youruser ALL=(root) NOPASSWD: /usr/local/bin/ledctl, /usr/local/bin/ec_rw
```

Only do this if you understand that it grants raw EC access.

## How this was reverse-engineered

See [docs/reverse-engineering.md](docs/reverse-engineering.md). Short version: the
Windows tool resolves `Out32`/`Inp32` from `io.dll` (InpOut32). Replacing `io.dll`
with a **log-only shim** — one that records every port access instead of performing
it, and answers the controller signature probe — reveals the exact EC writes each
button makes, with no risky guessing on live hardware. A reference shim is in
[`reverse-engineering/io_shim.c`](reverse-engineering/io_shim.c).

## Other models

Developed and verified on the AceMagic M2A Starship (i9-12900H variant). Other
AceMagic models very likely use the **same EC access protocol** but **different
LED register addresses** — re-run the shim capture (see the doc) with your model's
vendor tool to find them, then drive them with `ec_rw` / `ledctl`. Always confirm
`ec_rw probe` first.

## License

MIT — see [LICENSE](LICENSE).
