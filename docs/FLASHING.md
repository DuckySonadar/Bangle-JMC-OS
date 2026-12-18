# Installing JMC OS on a Bangle.js 2

JMC OS installs over Bluetooth from your iPhone, through the bootloader that's
already on the watch. You don't need cables or a programmer, and you don't
open the watch.

## What changes, and what doesn't

| Part of the watch | What happens to it |
|---|---|
| Bootloader (the "RELEASE BTN FOR DFU" screen) | **Never touched.** It's your way back from anything. |
| Bluetooth SoftDevice (Nordic's radio stack, S140 v6) | Kept. The bootloader needs it. JMC OS uses its own Bluetooth stack. |
| Espruino firmware | Replaced by JMC OS. |
| Espruino's Bluetooth pairings (3 pages of internal flash) | **Erased the first time M1 starts.** JMC OS keeps its own pairings in those pages. |
| Espruino apps, settings and files | Should survive. They live on the separate 8 MB flash chip. JMC OS only reads that chip's ID and puts it to sleep. |

The bootloader only accepts packages signed with Espruino's key. It also
checks the whole image against the signed SHA-256 before it will run it. If a
package doesn't fully arrive, or fails that check, the watch ends up in update
mode or back on the firmware it had. From there you can try again, or put
Espruino back.

## Before you start

**If this iPhone was ever paired with the watch under Espruino**, remove that
pairing first. Go to Settings → Bluetooth, tap ⓘ next to *Bangle.js xxxx*, then
tap *Forget This Device*. JMC OS uses the same Bluetooth address as Espruino
did. An iPhone that still holds Espruino's keys tries to use them, and the
connection fails. (If you forget to do this, the watch face shows a red
**RE-PAIR** tag. Forget the device then and pair again.)

## You need

- **`jmc-os-m1-<build>.zip`**, saved to the Files app on your iPhone (AirDrop
  works). Don't unzip it.
- **Nordic's free *nRF Device Firmware Update* app** from the App Store. Nordic's
  *nRF Connect for Mobile* has the same DFU feature, if you already have it.
- **One setting changed in that app, before you start:** tap **Settings**,
  turn on **Packets receipt notification**, and set **Number of Packets** to
  **4**. It's off by default. Without it, the phone sends data faster than the
  bootloader (Nordic SDK 15) can keep up with while it erases flash. Data
  gets dropped, and the app stops with *Sending firmware failed*.
- A watch with some charge.

## 1. Put the watch into update mode

The bootloader runs every time the watch starts. If the button is held down
when it starts, it shows this screen, with a bar that fills over about
2.5 seconds:

```
RELEASE BTN FOR DFU
HOLD BTN TO BOOT
<====               >
```

**Let go while the bar is filling** and you're in update mode. The screen
shows `DFU STARTED` and `HOLD BTN TO REBOOT`. If you keep holding until the
bar is full, it boots the normal firmware instead.

How to get to that screen:

- **From Espruino:** press and hold the button. Espruino stops feeding its
  watchdog while the button is down, so after about 5 seconds the watch
  restarts and shows `WATCHDOG`, then the bar.
- **From JMC OS M1:** press and hold the button. At 1.5 s the screen says
  *RELEASE TO TURN OFF*. **Don't let go then**, or the watch turns off. At
  5 s the screen says *REBOOTING*. About a second later the watch restarts
  and shows `WATCHDOG` and `DFU 2V19`, then the bar. Keep holding until you
  see it.
  - **Builds `744b467`, `5968344` and `8d9274d` can't get to the bar this
    way.** They restart with a software reset, and after one of those the
    2v19 bootloader starts JMC OS straight away, without its screen or the
    bar. From those builds, use the "watch is off" route below: hold 1.5 s
    from the STATUS page and let go to turn the watch off, then turn it on.
- **From JMC OS M0:** hold for about 10 s. M0 restarts through the watchdog,
  which takes longer.
- **If the watch is off:** press and hold the button. After about a second the
  bootloader starts, and soon after that the bar appears.

## 2. Send the update

Do this within **about 30 seconds**. If nothing connects in that time, the
bootloader gives up and restarts the current firmware. If that happens, just
repeat step 1.

1. Open *nRF Device Firmware Update*.
2. **File** → choose the zip.
3. **Device** → choose **`DfuTarg`**, which is the name the bootloader advertises.
4. **Start**.

The watch shows `CONNECT`, then `STARTED`. M1 is about 207 KB, so expect a
minute or two with packet receipts at 4. The watch then restarts by itself.

## 3. First start

You should see the **JMC OS** splash, with an **M1** tag and the build number,
and feel a short buzz. Then the watch face appears, showing **TIME NOT SET**,
dashes for the time and a yellow **PAIR ME** tag.

## 4. Pair with your iPhone

1. On the iPhone, open **Settings → Bluetooth**. **JMC OS** should be listed
   under *Other Devices*. Tap it. (The first M1 build, `744b467`, wasn't
   listed there. Later builds advertise the way Espruino does for this.)
2. The iPhone asks you to confirm a six-digit code. The watch buzzes and shows
   **CONFIRM ON IPHONE** with a code in yellow.
3. If the two codes match, **press the watch button** and tap **Pair** on the
   iPhone. You have 30 seconds. After that the watch turns the request down.
4. The watch shows **PAIRED WITH IPHONE**. Within a few seconds the face
   shows the time and date, and a cyan **LINK** tag.

iOS also asks whether JMC OS can show your notifications. Say **Allow**:
that's how notifications reach the watch. (If you said no, turn on *Share
System Notifications* for JMC OS under Settings → Bluetooth → ⓘ.)

If JMC OS doesn't appear in Bluetooth settings, use *nRF Connect for Mobile*
instead: on the **Scanner** tab, tap **Connect** next to *JMC OS*, and the same
pairing request appears. Once paired, JMC OS is listed under *My Devices* in
iOS Settings and reconnects from there. Please tell me if you have to do this.

After pairing, the iPhone reconnects by itself whenever the watch is in range.
You don't need to do anything.

## Using it

| Do this | What happens |
|---|---|
| Short press | Face → **INBOX** → **STATUS** → **SYSTEM** → face. Short buzz, backlight on for 5 s. Pages go back to the face after 30 s. |
| On the inbox: press twice | Opens the newest notification. |
| On a notification: press | The next (older) one, or closes after the last. Cards close by themselves after 30 s. |
| On a notification: press twice | Clears it on the iPhone, when the card shows a red **CLEAR** (the label is the iPhone's). |
| Incoming call: press | **Answers** on the iPhone. |
| Incoming call: press twice | **Declines.** |
| Short press during pairing | Accepts the pairing request (only press if the codes match). |
| Hold 1.5 s, then let go | **Turns the watch off.** The screen says *RELEASE TO TURN OFF* while you hold. |
| Hold 5 s | Restarts (*REBOOTING*, then the bootloader). Keep holding into the bar for update mode. |
| When it's off: hold until the bar fills, then let go | Turns it on. Let go *during* the bar and you get update mode instead. It gives up after 30 s and starts JMC OS anyway. |

What the face shows:

- **Top line:** the date, with AM/PM. The clock is 12-hour; a 24-hour face
  is a build option (`CONFIG_JMC_CLOCK_24H`).
- **Tag at top right:**
  - **LINK**: connected and encrypted.
  - **NO LINK**: paired, but the phone isn't connected.
  - **PAIR ME**: no phone paired yet.
  - **WAIT**: connected, setting up encryption.
  - **RE-PAIR**: encryption failed. See "If something goes wrong".
- **Big numbers:** hours in white, minutes in red. They update once a minute.
- **Right-hand column:** battery (with **CHARGING** on the charger), and how
  long ago the time came from the phone. The top slot counts unread
  notifications (red when there are any).

Notifications:

- A new notification buzzes once and pops up as a card: app and age at the
  top, the title, then the message. Calls take the whole screen and buzz
  every 1.5 s until you answer, decline or the iPhone stops ringing.
- The inbox keeps the 8 newest. Clearing a notification on the iPhone
  removes it from the watch too.
- Notifications that were already on the iPhone when the watch connects are
  listed in the inbox but don't buzz. Nor do ones iOS marks as silent.
- Which ones pop up is set by a table in `app/src/rules.c`, by app and
  category (ask, show, quiet, decline straight away). By default calls,
  messages and calendar alerts pop up with their actions; mail and most
  apps pop up without them; news, entertainment and finance go to the inbox
  quietly. Change the table and rebuild.
- Text the watch has no letters for (emoji, most non-Latin scripts) is left
  out; accented Latin letters show without their accents.

The time is lost when the watch restarts or turns off, until the iPhone
reconnects, which normally takes a few seconds. The watch also re-reads the
time from the phone every hour, and whenever the phone's time changes (for
example, a time-zone or daylight-saving change).

## What I'd like you to check

The Bluetooth and power code in M1 is written from Nordic's samples and
Espruino's source, but **hasn't run on a watch yet**. In rough order:

1. **Pairing from iOS Settings.** Did JMC OS show up? Did the codes match?
   Did LINK and the time appear?
2. **Is the time right**, including the time zone? Then change the iPhone's
   time zone (Settings → General → Date & Time). Does the watch follow
   within a few seconds?
3. **Reconnecting.** Turn the iPhone's Bluetooth off: NO LINK. Turn it back on:
   how long until LINK?
4. **A restart (hold 5 s).** Does the iPhone reconnect and bring the time
   back without pairing again? The STATUS screen's RESET line should say
   *Button held*.
5. **Turning off.** Hold 1.5 s and let go: *TURNING OFF*, then a blank
   screen. Turn it back on. RESET should say *After power off*.
6. **Pairing surviving an update.** Install the same zip again. Is it still
   paired afterwards? RESET should say *Firmware update*. This tells us
   whether updates leave the pairing pages alone. They should: the bootloader
   reserves 3 pages for app data.
7. **A photo of the SYSTEM screen.** I'm interested in POWER (*DC/DC*), ACCEL
   (*Standby*), FLASH (*Asleep* followed by the chip's ID) and STORE.
8. **Battery after a day** connected to the phone. A rough percentage is
   plenty.

### The RESET line

JMC OS records why it restarts in a register that survives most resets. It
shows *After power off*, *Firmware update*, *Crash, restarted* or *Hang,
restarted*. *First start* means the first run of M1. *Button held* means the
button was still down when JMC OS started, which is how a hold-to-restart is
recognised: that restart goes through the watchdog so that the bootloader
shows its bar, and a watchdog reset clears the register.

*Not reported* means nothing was recorded. That happens after a
hold-to-restart where you let go before the bootloader started, and after the
battery runs flat. It also happens because Espruino's bootloaders
before 2v26 clear the chip's own reset reason before starting the firmware
(Espruino ChangeLog, 2v26: "Bootloader now doesn't reset RESETREAS"). The
bootloader's own screen still shows the chip's reason (`WATCHDOG`, `LOCKUP`,
`SW RESET`...) at each restart.

## Installing over the debug pins (SWD)

Use this only when update mode can't be reached. It needs a debug probe, and it
writes JMC OS alone. Espruino's bootloader, the Bluetooth stack it uses, and your
pairing stay as they are, so Bluetooth updates keep working afterwards.

**The watch doesn't need opening.** The four contacts on the back are GND,
SWDIO, SWDCLK and VCC, and the charge cable carries all four out to its USB
plug ([Espruino: Bangle.js 2 technical
information](https://www.espruino.com/Bangle.js2+Technical#swd)). Plug the
cable into a USB-A socket and wire the socket to the probe:

| USB-A pin | USB name | Usual wire colour | Wire to |
|-----------|----------|-------------------|---------|
| 1 | VBUS (5 V) | red | nothing |
| 2 | D− | white | SWDIO |
| 3 | D+ | green | SWDCLK |
| 4 | GND | black | GND |

The colours are the usual USB 2.0 ones for the wires inside a cable. They
aren't guaranteed, so go by the labels printed on a breakout board. If colours
are all you have, check each wire against the plug's pins with a multimeter's
continuity setting.

On the watch itself, the two outer contacts are the charging pair and the two
inner ones are SWD. With the back facing you and the button on the left, they
run GND, SWDCLK, SWDIO, 5V
([Espruino's photo](https://github.com/espruino/EspruinoDocs/blob/master/info/Bangle.js2%20Technical/SWD.jpg)).
Espruino says that any tape or adhesive on the SWDIO and SWDCLK contacts must
be removed completely.

The probe must use 3.3 V logic: never a 5 V board such as an Arduino Uno. Only
GND, SWDIO and SWDCLK are connected. The watch runs from its own battery, so
charge it first. Probes that work:

- A Raspberry Pi Pico or Pico 2 running Raspberry Pi's
  [`debugprobe`](https://github.com/raspberrypi/debugprobe) firmware, which
  makes it a CMSIS-DAP probe. Hold BOOTSEL while plugging it in, then copy
  `debugprobe_on_pico.uf2` (or `debugprobe_on_pico2.uf2`) to the drive that
  appears. Wire it like this:
  - Pico pin 3 (GND) to GND.
  - Pin 4 (GP2) to SWDCLK.
  - Pin 5 (GP3) to SWDIO.
- An Adafruit KB2040, running the KB2040 build of the same firmware,
  `debugprobe_on_adafruit_kb2040.uf2`. Build it with
  [`tools/debugprobe-kb2040`](../tools/debugprobe-kb2040/). Raspberry Pi doesn't
  publish one, and the Pico file uses the Pico's crystal start-up time. The
  KB2040's own board file in the Pico SDK asks for 64 times longer.
  - **Install it.** Hold BOOT, the square button, then press RST, or plug the
    board in while holding BOOT. Copy the file to the RPI-RP2 drive that
    appears.
  - **Wire it** by the printed labels:
    - Any pin labelled GND to GND.
    - D2 to SWDCLK.
    - D3 to SWDIO.
    - Nothing to RAW, which is USB 5 V, or to 3V.
- Raspberry Pi's Debug Probe, which runs the same firmware.
- Other CMSIS-DAP dongles. Espruino has used a DAPLink one.
- A Nordic nRF52 DK or nRF52840 DK. Tie its `GND DETECT` pin to GND and `VTG` to
  `VDD`, so it programs the watch and not its own chip.
- A SEGGER J-Link.

### Three things that can go wrong

- **Erasing the whole chip.** The chip holds five things:
  - Nordic's MBR and SoftDevice, at `0x00000`–`0x25FFF`.
  - JMC OS, from `0x26000`. Build 1d6a201 ends at `0x58AC7`.
  - Your pairing, at `0xF4000`–`0xF6FFF`.
  - Espruino's bootloader, from `0xF7000`.
  - The bootloader's address, kept in UICR.

  Any full erase removes the bootloader, and Bluetooth updates with it. That
  includes "erase all", "recover", `nrf52_recover`, nRF Connect Programmer's
  *Erase & write*, and `nrfutil device program` without options (its default
  `chip_erase_mode` is `ERASE_ALL`). Use only the commands below.
- **A locked debug port.** Revision 3 of the nRF52840 locks the debug port at
  every power-on, pin, watchdog or wake-from-off reset. Only running firmware
  can reopen it, and only if UICR.APPROTECT holds `0x5A` (Nordic's
  [erratum 249](https://docs.nordicsemi.com/bundle/errata_nRF52840_Rev3/page/ERR/nRF52840/Rev3/latest/config_840_249.html)).
  Espruino's bootloader never reopens it: there's no APPROTECT code in its
  2v19 or 2v29 source. JMC OS does what Nordic's startup code does: it copies
  UICR.APPROTECT, so it reopens the port only if that holds `0x5A`. So connect
  while JMC OS is running. If the probe reports the chip as protected or "AP
  lock engaged", **stop**. The only way in is a full erase, and that is a
  different install.
- **The watchdog.** It's always running by the time JMC OS starts, and a
  debugger restart doesn't stop it. The bootloader sets it to pause while the
  CPU is halted. But OpenOCD normally writes flash by running a small loader on
  the watch's CPU, and the watchdog counts while that runs. Five seconds of it
  would restart the watch halfway through the write. Setting `WORKAREASIZE 0`
  makes OpenOCD write each word from the probe with the CPU halted instead.
  That's slow, a few minutes, but the watchdog stays paused. If a write is cut
  short anyway, the bootloader is untouched: hold the button for update mode
  and send the `.zip` over Bluetooth.

### Steps with OpenOCD 0.12

These use a CMSIS-DAP probe. For a J-Link or DK, replace
`-f interface/cmsis-dap.cfg` with `-f interface/jlink.cfg -c "transport select swd"`.
The file is `jmc-os-m1-1d6a201.hex`, which is the build's `app/zephyr/zephyr.hex`
renamed. It's the same image as the `.zip`, byte for byte, plus its address.

1. **Check, changing nothing.** With JMC OS running on the watch:

   ```
   openocd -c "set WORKAREASIZE 0" -f interface/cmsis-dap.cfg -f target/nrf52.cfg \
     -c "adapter speed 1000" \
     -c "init" -c "echo [mdw 0x10000100 2]; echo [mdw 0x10001014]; echo [mdw 0x10001208]; exit"
   ```

   (OpenOCD 0.12 doesn't print `mdw` results from `-c` on its own, hence the
   `echo`.)

   You should see:
   - `0x10000100: 00052840 4141xx30`. This is the part number and variant.
     If the variant's third byte is `46` (the letter F), the chip is revision 3.
   - `0x10001014`: where the bootloader starts. I expect `000f7000`; tell me
     if it's different.
   - `0x10001208`: UICR.APPROTECT. Any value is fine if it was read at all.

   If it says "AP lock engaged" instead, stop there. Don't run what it suggests.
2. **Write JMC OS:**

   ```
   openocd -c "set WORKAREASIZE 0" -f interface/cmsis-dap.cfg -f target/nrf52.cfg \
     -c "adapter speed 1000" \
     -c "program jmc-os-m1-1d6a201.hex verify reset exit"
   ```

   This erases only `0x26000`–`0x58FFF`, the pages the image covers. Then it
   writes, verifies and restarts. Wait for `** Verified OK **`.

   **The bootloader will then refuse the new image.** On every normal start
   it checks the app's size and CRC-32 against its settings page at
   `0xFF000`, which still describes the last image installed over Bluetooth.
   The watch stays in update mode; send the build's `.zip` from the iPhone and
   it starts normally. To skip that, write a settings page for the new image
   in the same session (see "Repairing the bootloader" below for how).
3. The watch shows the splash with the new build. The RESET line says
   **Firmware update**, and the phone should still be paired.

With a DK or J-Link you can use `nrfjprog -f NRF52 --program
jmc-os-m1-1d6a201.hex --sectorerase --verify --reset` instead. That runs
SEGGER's loader on the watch's CPU, so the watchdog point above applies. A
J-Link is quick, so it will probably finish inside five seconds, but I haven't
tested that.

## Repairing the bootloader

Builds up to d063d3a kept settings at `0xF5000`–`0xF7FFF`, but Espruino's
bootloader starts at `0xF7000` (`secure_bootloader_gcc_nrf52.ld`, and UICR
says so on the watch). The first start of those builds erased the
bootloader's first page, which holds its vector table. Bluetooth updates then
stop working, and the next restart probably doesn't get past the MBR. The
debug port still works (the watch checked was variant AAC0, not revision 3),
so it can be repaired over SWD. This is how one watch was repaired on
2026-12-18:

1. **Back up** the whole flash, UICR and FICR with `dump_image` (11 s at
   4 MHz).
2. **Find the bootloader version.** Its strings include ` DFU 2v19`.
   Espruino doesn't publish bootloader binaries, so build that release:
   `RELEASE_2V19`, nRF5 SDK 15.0 installed as in `scripts/provision.sh`, Arm
   GCC `8-2018-q4-major` (the compiler Espruino's CI used), then
   `make BOARD=BANGLEJS2 RELEASE=1 BOOTLOADER=1`.
3. **Prove it's the same build.** `0xF8000`–`0xFDFFF` of the build must match
   the watch byte for byte (it did: 0 bytes differed). Then its first page,
   `0xF7000`–`0xF7FFF`, is the page that was erased.
4. **Build a settings page** for the image you're about to write: copy the
   watch's `0xFF000` page, set `bank_0.image_size` (offset `0x18`) and
   `bank_0.image_crc` (offset `0x1C`, zlib CRC-32 of the image from
   `0x26000`), then set the first word to the CRC-32 of bytes `4`–`91`. Check
   the method first by recomputing the CRCs already on the watch.
5. **With the CPU halted** (`halt`, not `reset halt`, which would run the
   broken boot path), write the bootloader page, the new JMC OS `.hex` and the
   settings page with `flash write_image erase`, `verify_image` all three,
   read the top of flash back, and only then `reset run`.

After the restart the CPU should be running inside JMC OS with VTOR at
`0x26000`.

## Going back to Espruino

Download the Bangle.js 2 firmware from Espruino's site: the `.zip` whose name
ends `banglejs2`, not the `.hex`. Install it exactly as above. It's signed
with the same key, so the bootloader accepts it.

Before pairing the phone with Espruino again, forget **JMC OS** in the
iPhone's Bluetooth settings. It's the same address problem as above, the other
way round.

## If something goes wrong

- **The face shows RE-PAIR, or STATUS says *Forget on iPhone*:** the iPhone
  holds pairing keys the watch doesn't have. Usually they're Espruino's, or
  the watch's pairing pages were erased. On the iPhone, go to Settings →
  Bluetooth, tap ⓘ next to the watch, tap *Forget This Device*, then pair
  again.
- **NOT PAIRED, *Not answered in time*:** the watch waits 30 s for the press.
  Start again from the iPhone.
- **STATUS says *No time service* or *Read failed*:** the iPhone didn't
  provide the time. Please tell me, with the iOS version.
- **"Sending firmware failed"**: the checksum of the data the watch received
  didn't match, three times in a row. The watch *accepted* the package (that
  check happens before any data is sent), but data got lost on the way. Turn on
  *Packets receipt notification* (see "You need"), get back into update mode,
  and send it again.
- **After a failed transfer the watch shows `LOCKUP`, `CHECK STORAGE`,
  `NO NEW FW`, `BOOTING...`, again and again**: the bootloader starts the
  installed firmware, which crashes before it can draw anything. My best
  explanation, from reading the bootloader source rather than testing, is
  this. When Espruino updates itself through the App Loader, it doesn't
  update the bootloader's record of how big the installed firmware is. A
  two-bank update stores incoming data straight after where the bootloader
  *thinks* the firmware ends. If Espruino has grown since, that's on top of
  the end of the real Espruino, and an interrupted transfer leaves it damaged.
  Any **complete** transfer fixes it, JMC OS or Espruino. The bootloader only
  switches to an image once it has fully arrived and passed its checks. Hold
  the button until the bar appears, release, and send again.
- **Any other DFU app error**: the watch either stays in update mode or
  restarts the firmware it already had. Try again from step 1. If it keeps
  failing, tell me the exact error text.
- **The watch restarts over and over** (for example, a crash at startup):
  hold the button through one of the restarts. The bootloader checks the
  button every time it starts, so you'll get the bar and can release into
  update mode.
- **Blank screen, but you felt the boot buzz**: JMC OS is running and the
  display is the problem. Hold 5 s to get to update mode, put Espruino back,
  and tell me what you saw.
- **Nothing at all**: charge it for a while, then hold the button until the bar
  appears.
