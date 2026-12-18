# JMC OS

Native firmware for the **Bangle.js 2** smartwatch (Nordic nRF52840), built on
Zephyr / the nRF Connect SDK. It replaces Espruino's JavaScript runtime, so
the radio and CPU are driven directly. Styled after
[josiahsmakercave.xyz](https://josiahsmakercave.xyz).

It installs over Bluetooth from an iPhone through the watch's existing
bootloader, and you can always flash Espruino back.
**[How to install →](docs/FLASHING.md)**

![M2 screens, rendered by the firmware's own drawing code](docs/design/m2-screens.png)

## Status

| Milestone | What it does | State |
|---|---|---|
| **M0 Heartbeat** | Boots through Espruino's bootloader and feeds its watchdog. Drives the display, button, buzzer, backlight and battery. Hold-to-reboot recovery. | **Runs on a watch.** Confirmed: install over Bluetooth, display, button, hold-to-reboot, watchdog, battery voltage, 32 kHz crystal, touch-chip sleep. Still to check: charger detection, battery life. |
| **M1 Clock** | Watch face; pairs from iOS Settings with a code check on the watch; gets the time from the iPhone (Current Time Service); reconnects on its own; turns off; records why it restarted; sleeps the parts it doesn't use yet | **Runs on a watch.** Confirmed: Bluetooth starts and advertises, and the iPhone pairs through nRF Connect (after which iOS lists JMC OS under My Devices), the link is encrypted, and the time from the iPhone is right. The first build wasn't listed in iOS Settings; the current one advertises the way Espruino does, which should fix that (see below). Rest of [the check list](docs/FLASHING.md#what-id-like-you-to-check) to do. |
| **M2 Inbox** | iPhone notifications through ANCS (no iOS app needed): a buzz and a card, an inbox, unread count on the face; answer or decline calls and clear notifications with the button; rules on app and category (`app/src/rules.c`) | **Runs on a watch.** Confirmed with an iPhone: notifications arrive and show. Still to check: answering and declining calls, clearing, the rules. |

Known on hardware:

- **Installing:** the first install needs *Packets receipt notification*
  turned on in Nordic's DFU app. See [FLASHING.md](docs/FLASHING.md).
- **Pairing:** an iPhone that was paired with the watch under Espruino has to
  forget it first, because JMC OS uses the same Bluetooth address.
- **Restarting into update mode:** after a soft reset (`NVIC_SystemReset`) the
  2v19 bootloader starts the app at once, without drawing anything or checking
  the button. Seen in slow-motion video: the screen keeps JMC OS's last image,
  the backlight goes off, then JMC OS starts. After a watchdog reset or a CPU
  lockup it shows its screen as usual. Its published source has no path that
  skips the screen, so the cause is unexplained. Hold-to-restart therefore
  goes through the watchdog, as Espruino's does. Builds `744b467`, `5968344`
  and `8d9274d` used a soft reset; to update from those, turn the watch off
  and on.
- **Holding the button on the face:** builds `744b467` and `5968344` decided
  whether the button was down from how many milliseconds it had been held. The
  first check after a press usually reads 0 ms, so on the face, which sleeps
  until the next minute, the hold went unseen until the 6 s backstop restarted
  the watch. Fixed: the main loop now asks the button itself.
- **Being listed in iOS Settings:** soliciting the 128-bit ANCS UUID, as
  Nordic's ANCS sample does, was not enough for iOS to list the watch. JMC OS
  now solicits the Current Time Service's 16-bit UUID (0x1805) instead, the
  change Espruino made in 2022 (commit `74493abb`: it "is enough to cause the
  device to show up in a scan on iOS's Bluetooth settings page", checked on
  iOS 13.7 and 15.1.1). The ANCS solicitation moved to the scan response.
- **Reset reason:** bootloaders before 2v26 clear the chip's reset reason
  before handing over. So JMC OS records its own restart causes in GPREGRET2,
  which survives soft resets, CPU lockups and waking from off, but not a
  watchdog reset ([Nordic DevZone](https://devzone.nordicsemi.com/f/nordic-q-a/54465/is-gpregret-preserved-after-watchdog-reset)).
  That's why JMC OS reboots with a soft reset and keeps the watchdog as a
  last resort.
- **Not yet tested:** whether pairings in the three internal-flash storage
  pages survive an update. Nordic's SDK 15 DFU code reserves three pages
  below the bootloader for app data, so they should.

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
  renders the screens to `docs/design/m2-screens.png`. It fails if any screen
  draws text into the outermost two pixels. Needs a C compiler and Pillow.
- `host/test_caltime.c` checks the calendar code against dates from Python's
  `datetime`. The build command is at the top of the file.
- `west build ... -- -DCONFIG_JMC_CLOCK_24H=y` builds a 24-hour clock face.
- `python3 tools/mkfonts.py` regenerates `app/src/ui/fonts.c` from `fonts/`.

## Layout

```
app/                 the firmware (Zephyr application)
  src/early_init.c   first code after the bootloader: feed its watchdog, guarded DC/DC on, restart cause
  src/wdog.c         feeds the watchdog while the main loop keeps its check-ins; hold-to-reboot backstop
  src/power.c        turn off (System OFF), soft restart with a cause, SPI flash and accelerometer sleep
  src/ble.c          advertising, pairing with a code check, bonds, time from the iPhone
  src/clock.c        wall-clock time on top of the crystal-driven uptime counter
  src/store.c        settings in the storage partition; clears Espruino's old pairing pages
  src/lcd.c          JDI LPM013M126 memory-LCD driver (176x176, 8 colours)
  src/hw.c           button, buzzer, backlight, battery, charger, touch sleep
  src/ui/            1-bit fonts, 3-bit framebuffer drawing, calendar maths, screens
boards/espruino/bangle_js2/   board definition: pins, flash map that keeps Espruino's bootloader
tools/               DFU packager and checker, screen preview, font rasteriser
host/                builds the UI code for your computer: screen previews, calendar test
docs/                install guide, plan, design renders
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
mockups the M1 clock and pairing screens and the M2 notification screens
follow.

## Credits and licences

- Hardware details (pins, display protocol, battery curve, bootloader
  behaviour) come from reading [Espruino](https://github.com/espruino/Espruino)'s
  source (MPL-2.0). Espruino's bootloader stays on the watch.
- Built on [Zephyr](https://zephyrproject.org) (Apache-2.0) and the
  [nRF Connect SDK](https://github.com/nrfconnect/sdk-nrf).
- Calendar conversion uses Howard Hinnant's public-domain
  [date algorithms](https://howardhinnant.github.io/date_algorithms.html).
- Fonts, all under the SIL Open Font License 1.1, with licence texts in `fonts/`:
  - [Anton](https://github.com/googlefonts/AntonFont) by the Anton Project Authors
  - [Departure Mono](https://departuremono.com) by Helena Zhang
  - [Inter](https://github.com/rsms/inter) by the Inter Project Authors
- `tools/keys/` holds Espruino's *published* signing key. See
  [tools/keys/README.md](tools/keys/README.md) for why that's fine.

JMC OS itself is under the **Apache License 2.0** (see [LICENSE](LICENSE) and
[NOTICE](NOTICE)). These files are not ours, or are based on others' work, and
keep their own licences:

| Files | Licence |
|---|---|
| `fonts/*.ttf`, `fonts/*.otf` | SIL Open Font License 1.1 (texts in `fonts/`) |
| `app/src/ui/fonts.c` | Generated by `tools/mkfonts.py` from those fonts, so it stays under the OFL 1.1 |
| `tools/keys/espruino_dfu_private_key.pem` | Espruino's published key, from the Espruino repository (MPL-2.0) |
| `tools/debugprobe-kb2040/board_kb2040_config.h`, `board_config.patch` | Based on Raspberry Pi's [debugprobe](https://github.com/raspberrypi/debugprobe): MIT (text in `tools/debugprobe-kb2040/LICENSE.debugprobe`) |
