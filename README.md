# JMC OS

Native firmware for the **Bangle.js 2** smartwatch (Nordic nRF52840), built on
Zephyr / the nRF Connect SDK. It replaces Espruino's JavaScript runtime, so
the radio and CPU are driven directly. Styled after
[josiahsmakercave.xyz](https://josiahsmakercave.xyz).

It installs over Bluetooth from an iPhone through the watch's existing
bootloader, and you can always flash Espruino back.
**[How to install →](docs/FLASHING.md)**

![M0 screens, rendered by the firmware's own drawing code](docs/design/m0-screens.png)

## Status

| Milestone | What it does | State |
|---|---|---|
| **M0 Heartbeat** | Boots through Espruino's bootloader and feeds its watchdog. Drives the display, button, buzzer, backlight and battery. Hold-to-reboot recovery. | **Runs on a watch.** Confirmed: install over Bluetooth, display, button, hold-to-reboot, watchdog, battery voltage, 32 kHz crystal, touch-chip sleep. Still to check: charger detection, battery life. |
| M1 Clock | Watch face; pairs from iOS Settings; gets the time from the iPhone (Current Time Service); reconnects on its own | Next |
| M2 Inbox | iPhone notifications through ANCS (no iOS app needed); answer or decline from the watch, by hand or by rules on app and category | Planned |

Known on hardware:

- **Installing:** the first install needs *Packets receipt notification*
  turned on in Nordic's DFU app. See [FLASHING.md](docs/FLASHING.md).
- **RESET line:** on bootloaders before 2v26 it always reads *Power on*,
  because the bootloader clears the reset reason before handing over.
- **Not yet tested:** whether the three internal-flash storage pages survive
  an update. Nothing uses them until M1.

## Building

You need the usual Zephyr host tools (CMake, Ninja, Python 3, a device-tree
compiler) and **Zephyr SDK 1.0.1** with the `arm-zephyr-eabi` toolchain. See
Zephyr's *Getting Started* guide. Then:

```sh
mkdir jmc && cd jmc
git clone <this repository> jmc-os
python3 -m venv .venv && . .venv/bin/activate
pip install west
west init -l jmc-os
west update          # fetches only the parts of NCS v3.4.3 that JMC OS uses
pip install -r zephyr/scripts/requirements.txt -r nrf/scripts/requirements.txt \
            -r jmc-os/tools/requirements.txt

west build -b bangle_js2 jmc-os/app -d build
python3 jmc-os/tools/mkdfu.py build/app/zephyr/zephyr.hex -o jmc-os.zip
python3 jmc-os/tools/check_dfu.py jmc-os.zip
```

If `ZEPHYR_BASE` is set in your shell from another workspace, unset it first.
Otherwise west uses that workspace.

The build ID shown on the watch is the git commit (`git describe`), with
`-dirty` added if there are uncommitted changes. `mkdfu.py` is reproducible,
so the same build always gives the same zip.

Other tools:

- `python3 tools/preview.py` compiles the UI code for your computer and
  renders the screens to `docs/design/m0-screens.png`. Needs a C compiler and
  Pillow.
- `python3 tools/mkfonts.py` regenerates `app/src/ui/fonts.c` from `fonts/`.

## Layout

```
app/                 the firmware (Zephyr application)
  src/early_init.c   first code after the bootloader: feed its watchdog, record reset reason
  src/wdog.c         feeds the watchdog; hold-to-reboot escape hatch
  src/lcd.c          JDI LPM013M126 memory-LCD driver (176x176, 8 colours)
  src/hw.c           button, buzzer, backlight, battery, charger, touch sleep
  src/ui/            1-bit fonts, 3-bit framebuffer drawing, screens
boards/espruino/bangle_js2/   board definition: pins, flash map that keeps Espruino's bootloader
tools/               DFU packager and checker, screen preview, font rasteriser
host/                builds the UI code for your computer, for previews
docs/                install guide, design renders
```

## Design

The panel has 8 colours: black, white and six primaries. The site's palette
maps onto them like this:

| Site | Watch |
|---|---|
| orange `#F54D27` | red (solid, no dithering) |
| yellow `#F5E427` | yellow |
| mint `#25E8BB` | cyan |
| purple `#B038D1` | magenta |
| text on black | white on black |

Type: **Anton** for display numerals and headings (the site's Impact
fallback), **Departure Mono** for kickers and labels, **Inter Bold** for body
text. All are pre-rendered to 1-bit bitmaps at their final pixel size.
[`docs/design/m1-m2-mockups.png`](docs/design/m1-m2-mockups.png) shows the
planned clock, pairing and notification screens.

## Credits and licences

- Hardware details (pins, display protocol, battery curve, bootloader
  behaviour) come from reading [Espruino](https://github.com/espruino/Espruino)'s
  source (MPL-2.0). Espruino's bootloader stays on the watch.
- Built on [Zephyr](https://zephyrproject.org) (Apache-2.0) and the
  [nRF Connect SDK](https://github.com/nrfconnect/sdk-nrf).
- Fonts, all under the SIL Open Font License 1.1, with licence texts in `fonts/`:
  - [Anton](https://github.com/googlefonts/AntonFont) by the Anton Project Authors
  - [Departure Mono](https://departuremono.com) by Helena Zhang
  - [Inter](https://github.com/rsms/inter) by the Inter Project Authors
- `tools/keys/` holds Espruino's *published* signing key. See
  [tools/keys/README.md](tools/keys/README.md) for why that's fine.

JMC OS itself is under the **MIT License** (see [LICENSE](LICENSE)). These
files are not ours and keep their own licences:

| Files | Licence |
|---|---|
| `fonts/*.ttf`, `fonts/*.otf` | SIL Open Font License 1.1 (texts in `fonts/`) |
| `app/src/ui/fonts.c` | Generated by `tools/mkfonts.py` from those fonts, so it stays under the OFL 1.1 |
| `tools/keys/espruino_dfu_private_key.pem` | Espruino's published key, from the Espruino repository (MPL-2.0) |
