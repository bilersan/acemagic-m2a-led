# AceMagic M2A Starship / CYX-family — Linux LED Control

Userspace control of the RGB light strip and the bottom "logo projector" light on
ACEMAGIC mini PCs, from Linux — no Windows tool required.

The vendor only ships a Windows GUI (`CYX_RGB_LED_Tool.exe` family). These LEDs are
**not** on USB-serial or HID, so the usual open-source AceMagic LED utilities don't
apply. They are driven by the **Embedded Controller (EC)** — and this repo now covers
the **two EC access variants** seen across these boxes:

- **`ec_rw`** — Super-I/O EC (`0x4E`/`0x4F`): probe / read / dump / write.
- **`acec`** — ACPI EC (`0x62`/`0x66`): probe / read, restricted mode/lamp writes.
- **`ledctl`** — friendly wrapper that **auto-detects** which backend your box needs.

> ⚠️ **Raw hardware access.** Both tools poke x86 I/O ports and must run as root
> (`ioperm`). Writing *undocumented* EC addresses can hang or power-cycle the
> machine. Only the registers documented below are verified safe on these units.
> Use at your own risk.

## Which variant is my box?

|                          | SIO variant                          | ACPI variant                                |
|--------------------------|--------------------------------------|---------------------------------------------|
| Verified on              | AceMagic M2A Starship (i9-12900H)    | CYX-family unit (i9-12900H), S3A/F3A protocol |
| EC interface             | Super-I/O index/data `0x4E`/`0x4F`   | ACPI EC `0x62`/`0x66` (commands `0x80`/`0x81`) |
| RGB effect register      | `EC[0xC4FC]`                         | `EC[0xFC]`                                   |
| Logo projector           | `EC[0xC422]` (0x01 on / 0x00 off)    | `EC[0x22]` bit0 (read-modify-write)          |
| `sudo ledctl status`     | `backend: sio`                       | `backend: acpi`                              |

`ledctl` auto-detects: it prefers the SIO backend when `EC[0xC4FC]` holds a live
effect value (`0x00`–`0x04`), otherwise the ACPI backend. Force with
`--backend=sio|acpi`. (`acec probe` tells you if the ACPI EC answers; `ec_rw probe`
checks the SIO signature `EC[0x2000]=0x55, EC[0x2001]=0x70/0x71`.)

## Quick start

```sh
make
sudo ./ledctl status
sudo ./ledctl rgb breathe
sudo ./ledctl logo off
```

If you do **not** get a working backend (`ledctl: no responding EC backend found`),
your unit's EC differs — do not write any registers blindly. See "Other models" below.

## Register maps (verified)

### SIO variant — AceMagic M2A Starship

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

### ACPI variant — S3A/F3A/CYX-family

| Register | Light                          | Values |
|----------|--------------------------------|--------|
| `EC[0xFC]`  | Top RGB strip — effect mode | `0x00` off · `0x01` auto (hidden in the vendor GUI) · `0x02` rainbow · `0x03` breathe/heartbeat · `0x04` color-cycle |
| `EC[0x22]`  | Bottom logo "lamp"          | bit0: `1` on · `0` off (read-modify-write) |
| `EC[0xD4]`  | read-only status            | values 1–3 observed; purpose unconfirmed |

Notes:

- Values apply immediately; `0xFC` accepts arbitrary bytes but only `0x00`–`0x04`
  are meaningful (`0x05`–`0x0F` produce no light, per the S3A project's probe).
- Effect-value semantics differ between the variants (e.g. `0x01` is *off* on the
  SIO variant but *auto* on the ACPI variant) — `ledctl` maps names per backend.

## `ledctl` usage

```
sudo ledctl [--backend=sio|acpi|auto] rgb {rainbow|breathe|fade|off|color|auto}
sudo ledctl [--backend=...] logo {on|off}
sudo ledctl [--backend=...] status
sudo ledctl [--backend=sio] raw <reg-hex> <val-hex>   # SIO escape hatch, e.g. raw 0xC4FC 0x02
```

## Install

```sh
make
sudo make install          # installs ec_rw, acec and ledctl into /usr/local/bin
```

## Running without a password (optional)

To let a non-root service drive the LEDs (for example, tying effects to system
state), add a sudoers rule (adjust the user and paths):

```
# /etc/sudoers.d/ledctl
youruser ALL=(root) NOPASSWD: /usr/local/bin/ledctl, /usr/local/bin/ec_rw, /usr/local/bin/acec
```

Only do this if you understand that it grants raw EC access.

## How this was reverse-engineered

See [docs/reverse-engineering.md](docs/reverse-engineering.md). Short version:

- **SIO variant:** the Windows tool resolves `Out32`/`Inp32` from `io.dll`
  (InpOut32). Replacing `io.dll` with a **log-only shim** — one that records every
  port access instead of performing it, and answers the controller signature probe
  — reveals the exact EC writes each button makes, with no risky guessing on live
  hardware. A reference shim is in
  [`reverse-engineering/io_shim.c`](reverse-engineering/io_shim.c).
- **ACPI variant:** the same vendor-tool family drives the LEDs through the ACPI
  EC instead; the register map (`0xFC`/`0x22`/`0xD4`) matches the protocol decoded
  by [Michi4/acemagic-s3a-rgb](https://github.com/Michi4/acemagic-s3a-rgb) and was
  verified live on a CYX-family unit (effect and lamp writes confirmed visually).

## Headless status sync (`examples/mb-status`)

On a headless unit the lights can double as a health indicator. `examples/mb-status`
contains a systemd-timer script that syncs them with system health:

- **healthy:** RGB strip `off`, panel theme `tokyonight`
- **problem:** RGB strip `breathe`, panel theme `ember` (warm/red)

Note: this firmware exposes **preset effects only — there is no arbitrary color
register**, so a single-color "red breathe" is not possible; the strip effect is
the attention signal and the panel theme carries the color.

Everything is configured in `/etc/mb-status.conf`: strip effect per state, panel
theme per state, disk/load thresholds, failed-unit allowlist, critical services,
and extra checks:

```
CUSTOM_CHECKS=(
  "kahya-opet:systemctl is-active --quiet kahya-opet.service"
  "dns-resolver:dig +short one.one.one.one @127.0.0.1 | grep -q ."
)
```

Install on a unit (needs `acec` from this repo and `ht32panelctl` from
[ananthb/ht32-panel](https://github.com/ananthb/ht32-panel) for the front panel):

```sh
sudo examples/mb-status/install.sh
```

Runs every 60 s via `mb-status.timer` and writes the EC only on state changes.
`sudo mb-status test-alarm` / `test-normal` preview the visuals without touching
the state machine.

## Token-fed panel pet (`examples/mb-pet`)

`mb-pet` turns the front panel (Holtek `04d9:fd01`, 320×170 RGB565) into a small
pet that eats LLM tokens. It reads the `tensorfold:prompt_tokens_total`,
`tensorfold:generation_tokens_total` and `tensorfold:requests_running` series from a
Prometheus endpoint and draws directly over USB (python3 + `python3-usb`, no other
dependencies). While it runs it takes the panel over from `ht32-panel.service`; the
health card comes back when the pet stops.

States, highest priority first:

| State | When | Look |
|---|---|---|
| sick | `/var/lib/mb-status/state` is `alarm` (see mb-status above) | red, dizzy eyes, flat mouth, red border |
| excited | tok/s > `EXCITED_TOKPS` or a request is running | cyan, bouncing |
| eating | tok/s > 0 | green, blinking |
| sleep | inside `SLEEP_START`..`SLEEP_END` and no tokens | blue, closed eyes |
| idle | otherwise | dim green |

The bottom bar shows the level (`L1`..`Ln`, from lifetime tokens crossing the
`LEVELS` milestones) with a progress bar to the next milestone, and below it the
tokens eaten today (local date, e.g. `84.2k today`) and the current tok/s.
Lifetime and daily baselines persist in `/var/lib/mb-pet/state.json` and survive
restarts of both the pet and the feeder (counter resets are detected).

`/etc/mb-pet.conf` (optional, `KEY=VALUE`; see `examples/mb-pet/mb-pet.conf`):

| Key | Default | Meaning |
|---|---|---|
| `LEVELS` | `0,500000,2000000,5000000,10000000` | lifetime token milestones → L1..L5 |
| `EXCITED_TOKPS` | `200` | tok/s threshold for excited |
| `POLL_SEC` | `5` | metrics poll interval |
| `FRAME_SEC` | `0.5` | animation frame time (heartbeats continue every ≤1 s) |
| `SLEEP_START` / `SLEEP_END` | `23` / `7` | sleep window, local hours (wraps midnight) |
| `COLOR_NORMAL` / `COLOR_EXCITED` / `COLOR_SLEEP` / `COLOR_SICK` | `0x07E0` / `0x07FF` / `0x003F` / `0xF800` | RGB565 body colors |

**Feeder prerequisite:** the metrics live on another host. `mb-tensorfold.service`
keeps an SSH tunnel from `127.0.0.1:30000` to `127.0.0.1:30000` on `192.168.68.52`,
so root on the unit needs key-based SSH access to that host (edit the unit for a
different host or user). Check with `curl -s http://127.0.0.1:30000/metrics`.
Without the feeder the pet still runs and shows `--/s`.

```sh
sudo examples/mb-pet/install.sh
sudo mb-pet --selftest   # offline logic/layout check, no panel access
```

Panel protocol used (verified on the unit): 4105-byte packets with the report byte
dropped on the wire; region refresh `55 A2 x_lo x_hi y_lo y_hi w h` + big-endian
RGB565 pixels (`w*h ≤ 2048`, full screen = 3×11 tiles); heartbeat `55 A1 F2 h m s`
about once a second, otherwise the panel falls back to its firmware screen.

Easter egg: `examples/mb-pet/mb-panel-smiley` (installed to `/usr/local/bin`) draws a big yellow smiley using the same
protocol and holds it with heartbeats until Ctrl-C/SIGTERM (stop `mb-pet` first:
`sudo systemctl stop mb-pet && sudo mb-panel-smiley`).

## Other models

The vendor-tool family is shared, but **each unit's EC interface and register
addresses can differ** — re-run the shim capture (see the doc) with your model's
vendor tool to find them, then drive them with `ec_rw` / `acec` / `ledctl`. Always
confirm `ledctl status` picks a sane backend first.

## License

MIT — see [LICENSE](LICENSE).
