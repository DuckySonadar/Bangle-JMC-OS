# Debug probe firmware for an Adafruit KB2040

This builds Raspberry Pi's [debugprobe](https://github.com/raspberrypi/debugprobe)
firmware for an Adafruit KB2040, turning it into a CMSIS-DAP probe. That probe can
install JMC OS on a Bangle.js 2 over SWD: see "Installing over the debug pins
(SWD)" in [docs/FLASHING.md](../../docs/FLASHING.md).

Raspberry Pi publishes builds for the Pico, the Pico 2 and its own Debug Probe,
but not for the KB2040. The KB2040 has the same RP2040 chip, and its D2 and D3 pins
are GPIO2 and GPIO3, the pins the Pico build uses for SWD. The Pico file would
probably run, but building for the KB2040 adds two things:

- **The KB2040's crystal start-up delay.** The Pico SDK's `adafruit_kb2040` board
  file sets `PICO_XOSC_STARTUP_DELAY_MULTIPLIER` to 64. The Pico file starts the
  crystal with the Pico's shorter delay.
- **A pin set-up without things the KB2040 lacks.** See
  [`board_kb2040_config.h`](board_kb2040_config.h):
  - The USB LED is left out, because the KB2040 has no plain LED.
  - The unused target-reset pin is left out. The Pico build puts it on GPIO1,
    which is also the RX pin of the probe's debug UART.

## Wiring to the Bangle.js 2

The watch's charge cable carries SWD on its USB-A plug. Plug it into a USB-A
breakout and wire:

| KB2040 | Breakout | Usual wire colour | Watch contact |
|---|---|---|---|
| GND (any) | GND | black | GND |
| D2 | D+ | green | SWDCLK |
| D3 | D− | white | SWDIO |
| nothing | VBUS | red | 5V |

The colours are the usual ones for USB 2.0 cables, but not every maker follows
them. Go by the breakout's printed labels.

The KB2040 also offers a USB serial bridge, which the watch doesn't use. Its TX is
on D4 and its RX on D5.

## Building

```
tools/debugprobe-kb2040/build.sh [work-directory]
```

You need git, cmake, python3, a host C/C++ compiler and the Arm GNU toolchain
(`arm-none-eabi-gcc` with newlib). The script fetches debugprobe at a fixed commit
and the Pico SDK at tag 2.3.1. It then copies in the KB2040 set-up and applies a
small change to debugprobe's `board_config.h` (`board_config.patch`), so that
`-DPICO_BOARD=adafruit_kb2040` selects that set-up. The result is
`build/debugprobe_on_adafruit_kb2040.uf2` in the work directory.

The SDK builds `picotool` on the way. To check the result:

```
build/_deps/picotool-build/picotool info -a build/debugprobe_on_adafruit_kb2040.uf2
```

It should list pin 2 as `PROBE SWCLK`, pin 3 as `PROBE SWDIO`, `pico_board:
adafruit_kb2040` and `boot2_name: boot2_w25q080`.

So far this has been built and checked on Linux only. On a Mac, Arm's toolchain
comes as the `gcc-arm-embedded` Homebrew cask, but I haven't tried the build there.

## Installing

1. Hold BOOT, the square button, and press RST. Or plug the board in while
   holding BOOT.
2. Copy the `.uf2` to the RPI-RP2 drive that appears. The board restarts as
   "Debugprobe on KB2040 (CMSIS-DAP)".

## Licence

`board_kb2040_config.h` is based on debugprobe's own Pico set-up, and
`board_config.patch` changes one of debugprobe's files. Both stay under
debugprobe's MIT licence, whose text is in [LICENSE.debugprobe](LICENSE.debugprobe).
The rest of this folder is part of JMC OS (Apache 2.0).
