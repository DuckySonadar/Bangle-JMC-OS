# JMC OS plan

## Goals for the first pass
1. Keep time, synced from the iPhone, whose clock is network-synced.
2. Look like josiahsmakercave.xyz: black background, Anton display type, mono
   kickers, four accents, whitespace instead of rules.
3. Pair with an iPhone from iOS Settings, with no iOS app.
4. Receive iPhone notifications, and answer or decline them from the watch.

## Decisions
| Question | Decision |
|---|---|
| "Send" to the phone | ANCS actions: answer / decline (positive / negative), chosen by hand or by rules on app and category. No companion app for now. |
| Orange | Solid red, no dithering. |
| Espruino app ecosystem | Fine to leave. You can always flash back. |
| Name | JMC OS |
| Clock | 12-hour with AM/PM by default. 24-hour stays a build option (`CONFIG_JMC_CLOCK_24H`). |

## Stack
- **Zephyr RTOS via the nRF Connect SDK (v3.4.3)**, in C.
  - Nordic's BLE controller, plus the NCS ANCS client (notifications), CTS
    client (time) and, later, AMS client (media).
- **Espruino's bootloader stays** as the safety net. See below.
- UI: an immediate-mode renderer drawing into a 3-bit framebuffer, with fonts
  pre-rendered to 1-bit at fixed sizes. LVGL is the fallback if the UI outgrows it.

## Flashing and recovery
- The bootloader is Nordic's SDK15 secure DFU with Espruino's published
  signing key, so we sign our own DFU zips (`tools/mkdfu.py`).
- Install from the iPhone with Nordic's DFU app. See [FLASHING.md](FLASHING.md).
- **Recovery:** the bootloader checks the button every time it starts. Hold it
  through a restart and release while the bar fills to enter update mode.
- **Flash map:**

  | Address | Contents |
  |---|---|
  | `0x00000` | MBR + S140 v6 SoftDevice. Left in place: the bootloader boots through it. |
  | `0x26000` | JMC OS (824 KB available) |
  | `0xF4000` | 3 storage pages: settings and bonds (Zephyr NVS). The SDK 15 DFU code reserves these 3 pages below the bootloader for app data, so updates should leave them alone. Espruino kept its bonds here in FDS format; M1 erases those once. |
  | `0xF7000` | Bootloader (to `0xFDFFF`), MBR parameters (`0xFE000`) and bootloader settings (`0xFF000`). Never written. |

  Builds up to d063d3a put the storage pages at `0xF5000`–`0xF7FFF`, which
  overlaps the bootloader's first page. Their first start erased it, leaving
  the bootloader unable to start. See "Repairing the bootloader" in
  [FLASHING.md](FLASHING.md).

- **Watchdog:** the bootloader starts a 5 s hardware watchdog before jumping
  to the app (Espruino `targets/nrf5x_dfu/dfu_main.c`), and it can't be
  stopped. JMC OS feeds it from its first instructions, and keeps feeding it
  while the main loop meets the check-in deadline it sets itself each pass.
- **Restarts:** after a hang or a fault JMC OS restarts with a soft reset and
  writes the reason to GPREGRET2 first (`app/src/restart.h`); a watchdog reset
  would clear that register. On hardware, the 2v19 bootloader starts the app
  straight after a soft reset, without its screen or the update-mode check.
  So holding the button 5 s restarts through the watchdog instead (the feeder
  stops feeding once the hold passes 1.5 s), as Espruino's own hold-to-reboot
  does, and the bootloader shows its bar.

## iPhone integration
| Want | How | iOS app needed? |
|---|---|---|
| Pair / reconnect | Solicit the Current Time Service (16-bit 0x1805; the 128-bit ANCS UUID alone didn't get the watch listed); pair from Settings → Bluetooth; LE Secure Connections; bonds kept in flash | No |
| Time | Read the iPhone's Current Time Service on connect; subscribe for DST and time-zone changes | No (*) |
| Receive notifications | ANCS: app, category, title, subtitle, message, date | No |
| Answer / decline | ANCS Perform Notification Action: the positive/negative action iOS offers for that notification | No |
| Text replies, "find my phone", alerts *on* the iPhone | Not possible over ANCS | Yes |
| Music control | AMS, an easy later addition | No |

(*) iOS exposing CTS comes from developer reports (Espruino's iOS
integration relies on it), not from Apple's documentation. M1 is the test.
Fallbacks: GPS time, or a companion app.

## Milestones (each is a DFU zip to flash and report back on)
- **M0 Heartbeat.** Boots through the bootloader and feeds the watchdog.
  Long-press reboot. Drivers for the display, backlight, button, buzzer and
  battery. Proves the install/recover loop. *Runs on a watch.*
- **M1 Clock.** Timekeeping, watch face, pairing and bonding, CTS sync,
  auto-reconnect, power off, restart causes, DC/DC behind Espruino's lockup
  guard, unused parts asleep. *Built; awaiting a hardware test.*
- **M2 Inbox.** ANCS notifications with a buzz, a notification card, an inbox
  list, and answer/decline. Rules decide per app and category: always ask,
  auto-decline, or just show. Button only (touch stays asleep): one press or
  two. The rules are a table in `app/src/rules.c`. *Runs on a watch;
  notifications confirmed with an iPhone.*
- **M3 Uplink (optional).** A companion iOS app, if "send" ever needs to mean
  more than ANCS actions.
