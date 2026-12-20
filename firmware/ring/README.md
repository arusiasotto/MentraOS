# Mentra ring firmware (nRF52805)

Keyfob-compatible controller firmware for the custom **nRF52805-CAAA** ring.
The Mentra App pairs it as **XIAO Keyfob** — same name prefix, UUIDs, and
opcodes as `firmware/keyfob`. No phone driver changes.

SoftDevice: **S112 7.2.0**. The nRF5 SDK is downloaded by `make deps` and is
not stored in git (Nordic license).

## Identity

- BLE name: `Keyfob-<MAC3>`
- GATT service `d4b2c520-…e020`: control write, event notify
- Pair in the Mentra App: **Settings → Pair controller → XIAO Keyfob**

## Buttons (active-low, internal pull-up)

| Pin | Net | Role |
| --- | --- | --- |
| P0.16 / G4 | KEY_C | Primary: tap / double / hold |
| P0.18 / G3 | KEY_U | Swipe up |
| P0.12 / G5 | KEY_D | Swipe down |
| P0.04 / F5 | SNS | Battery, 1 MΩ / 1 MΩ, `Vbat ≈ 2 × Vadc` |

Up/down are arbitrary on a ring. Swap `PIN_BTN_UP` / `PIN_BTN_DOWN` in
`settings.h` if the worn orientation feels inverted.

## Power and pairing

With **`BRINGUP 1`** in `settings.h` (default for now): no `SYSTEMOFF`, no 10 s
power-off — the ring stays awake and keeps advertising so SWD flash and Mentra
scans work. Set `BRINGUP 0` before shipping.

| Action | Buttons | Effect |
| --- | --- | --- |
| Wake from dead / SWD dead | **Power cycle** 5 V off ~2 s, back on | POR reset; firmware boots and advertises |
| Power on (GPIO wake) | Any button after `SYSTEMOFF` | Reset; only when `BRINGUP 0` |
| Power off | Hold center ≥10 s | `SYSTEMOFF` when `BRINGUP 0` |
| Pairing | Boot + hold up+down ≥2 s | Fast advertising (also starts on boot) |
| Idle sleep | No link, 3 min | `SYSTEMOFF` when `IDLE_SLEEP_MS` set and `BRINGUP 0` |

DCDC stays off (`DCC` is NC). LFCLK uses the RC oscillator. There is no RGB;
use RTT for bring-up logs.

`CMD_LED` is acknowledged and ignored. Battery percent uses the same 3.30–4.15 V
curve as the XIAO Keyfob.

## Build

Needs `arm-none-eabi-gcc` (PlatformIO's `toolchain-gccarmnoneeabi` is the
default path) and `probe-rs`.

```bash
cd firmware/ring
make deps
make
```

## Flash (Pico debugprobe)

SWD: Pico GP2 → SWCLK, GP3 → SWDIO, 3V3 → VDD_3V0, GND → GND.
First image is SoftDevice + app over SWD (no UART bootloader).

```bash
make flash      # erase, S112, app
make flash-app  # app only, SoftDevice already present
make flash-wake # power-cycle instructions + retry download ~40 s
make rtt        # probe-rs attach, RTT logs
```

If the ring was in `SYSTEMOFF` or SWD shows **NoAcknowledge**, **power-cycle**
the 5 V supply (not just probe USB), then run **`make flash-wake`** immediately.
After flash, **unplug SWDIO/SWCLK** before scanning on the phone — SWD can deafen
the radio.

Chip name: `nRF52805_xxAA`.

## Bring-up tests

```bash
make flash-cpu-test   # no SoftDevice: RTT "cpu test ok" / crystal check
make flash-adv-test   # no SoftDevice: MentraRing BLE advert for nRF Connect
make flash-sd-jump    # S112 + asm marker: did SoftDevice reach the app?
make flash-sd-boot    # S112 + C main after RAM/stack fix
make flash-sd-adv     # S112 MentraRing advert (hex, not ELF)
./scripts/probe-state.sh
make rtt              # after either test, pass the matching ELF if needed
```

`make flash-adv-test` then:

```bash
~/.local/bin/probe-rs attach --chip nRF52805_xxAA build/adv_test.elf
```

Scan with nRF Connect for **MentraRing**.
