# Installing JMC OS on a Bangle.js 2

JMC OS installs over Bluetooth through the bootloader already on your watch,
from your iPhone. No cables, no programmer, and nothing on the watch is opened.

## What changes, and what doesn't

| Part of the watch | What happens to it |
|---|---|
| Bootloader (the "RELEASE BTN FOR DFU" screen) | **Never touched.** It's your way back from anything. |
| Bluetooth SoftDevice (Nordic's radio stack, S140 v6) | Kept. The bootloader needs it. |
| Espruino firmware | Replaced by JMC OS. |
| Espruino apps, settings and files | Should survive. Espruino keeps them on the watch's separate 8 MB flash chip, and JMC OS M0 never touches that chip. |

The bootloader only accepts packages signed with Espruino's key, and it checks
the whole image against the signed SHA-256 before it will run it. If a
package fails to arrive or fails the check, you end up in update mode or back
on the firmware you had. From there you can retry, or put Espruino back.

## You need

- **`jmc-os-m0.zip`**, saved to the Files app on your iPhone (AirDrop works).
  Don't unzip it.
- **Nordic's free *nRF Device Firmware Update* app** from the App Store. Nordic's
  *nRF Connect for Mobile* has the same DFU feature if you already have it.
- **One setting changed in that app, before you start:** tap **Settings**,
  turn on **Packets receipt notification**, and set **Number of Packets** to
  **4**. It's off by default. Without it the phone sends faster than the
  bootloader (Nordic SDK 15) can keep up with while it erases flash. Data
  gets dropped and the app stops with *Sending firmware failed*. A low number
  only costs a few seconds for a file this small.
- A watch with some charge.

## 1. Put the watch into update mode

The bootloader runs every time the watch starts. If the button is held down
when it starts, it shows this, with a bar filling over about 2.5 seconds:

```
RELEASE BTN FOR DFU
HOLD BTN TO BOOT
<====               >
```

**Let go while the bar is filling** and you're in update mode. The screen
shows `DFU STARTED` and `HOLD BTN TO REBOOT`. (Keep holding until the bar is
full and it boots the normal firmware instead.)

How to get to that screen:

- **From Espruino:** press and hold the button. Espruino stops feeding its
  watchdog while the button is down, so after about 5 seconds the watch
  restarts and shows `WATCHDOG`, then the bar. Keep holding until the bar
  appears.
- **From JMC OS:** press and hold the button. After 1.5 s you'll see
  *HOLD TO REBOOT* with a countdown, then *REBOOTING*. About 10 s into the
  hold the watch restarts and the bar appears.
- **If the watch is off:** press and hold the button. After about a second the
  bootloader starts. Keep holding until the bar appears.

## 2. Send the update

Do this within **about 30 seconds**: the bootloader gives up and restarts the
current firmware if nothing connects. If that happens, just repeat step 1.

1. Open *nRF Device Firmware Update*.
2. **File** → choose `jmc-os-m0.zip`.
3. **Device** → choose **`DfuTarg`**, which is the name the bootloader advertises.
4. **Start**.

The watch shows `CONNECT`, then `STARTED`. JMC OS is about 58 KB, so the transfer takes
well under a minute. The watch then restarts by itself.

## 3. First boot

You should see the **JMC OS** splash (white JMC, red OS, build number in the
corner) and feel a short buzz. After 1.5 s it switches to the heartbeat screen.

| Do this | What happens |
|---|---|
| Short press | Flip between **HEARTBEAT** and **SYSTEM**. Short buzz, backlight on for 5 s. |
| Hold 1.5 s | **HOLD TO REBOOT** with a countdown. Let go to cancel. |
| Hold about 10 s | Watchdog restart. Keep holding to reach update mode (step 1). |

M0 has no "turn off" yet. That arrives with the clock in M1. Its battery
draw hasn't been measured. If you need the watch off, put Espruino back.

## What I'd like you to check

M0 exists to prove the hardware drivers on a real watch. These parts are
written from Espruino's source and datasheets but **have not run on hardware
yet**:

1. **Does the screen look right?** If the image is scrambled, with lines in the
   wrong order, mirrored or shifted, the likely cause is the order of the
   display's line-address bits. Espruino's driver and Zephyr's upstream driver
   disagree on it; I followed Espruino.
2. **A photo of the SYSTEM screen**, please. In particular:
   - **BATT**: compare it with what Espruino showed. Volts should read about 3.7–4.2 V.
   - **CHG**: does it change to *Charging* on the charger?
   - **RESET**: depends on your bootloader. Espruino's bootloaders before
     2v26 clear the reset reason before starting the firmware (Espruino
     ChangeLog, 2v26: "Bootloader now doesn't reset RESETREAS"). On those,
     M0 always shows *Power on*. The bootloader's own screen still shows the
     real reason (`WATCHDOG`, `LOCKUP`...) at each restart. Bootloader 2v19
     behaves this way, confirmed on a watch.
   - **32K**: should read *Crystal*.
   - **TOUCH**: *Asleep* means the touch chip answered and went to sleep;
     *No reply* means it didn't (harmless for M0).
   - **WDT**: should read *Armed · 5 s*.
3. **Long-press reboot**: does holding for about 10 s restart the watch, and can
   you reach update mode from there?
4. **Battery after a day**: a rough percentage is plenty.

## Going back to Espruino

Download the Bangle.js 2 firmware from Espruino's site: the `.zip` whose name
ends `banglejs2`, not the `.hex`. Install it exactly as above. It's signed
with the same key, so the bootloader accepts it.

## If something goes wrong

- **"Sending firmware failed"**: the checksum of the data the watch received
  didn't match, three times in a row. The watch *accepted* the package (that
  check comes before any data is sent); data got lost on the way. Turn on
  *Packets receipt notification* (see "You need"), get back into update mode, and
  send it again.
- **After a failed transfer the watch shows `LOCKUP`, `CHECK STORAGE`,
  `NO NEW FW`, `BOOTING...`, again and again**: the bootloader starts the
  installed firmware, which crashes before it can draw anything. My best explanation, from reading the
  bootloader source rather than testing: when Espruino updates itself through
  the App Loader, it doesn't update the bootloader's record of how big the
  installed firmware is. A two-bank update stores incoming data straight
  after where the bootloader *thinks* the firmware ends. If Espruino has grown
  since, that's on top of the end of the real Espruino, and an interrupted
  transfer leaves it damaged. Any **complete** transfer fixes it, JMC OS or
  Espruino, because the bootloader only switches over to a fully received,
  verified image. Hold the button until the bar appears, release, and send
  again.
- **Any other DFU app error**: the watch either stays in update mode or
  restarts the firmware it already had. Try again from step 1. If it keeps
  failing, tell me the exact error text.
- **The watch restarts over and over** (for example, a crash at startup): hold the
  button through one of the restarts. The bootloader checks the button every
  time it starts, so you'll get the bar and can release into update mode.
- **Blank screen, but you felt the boot buzz**: JMC OS is running and the
  display driver is the problem. Hold about 10 s to get to update mode, put
  Espruino back, and tell me what you saw.
- **Nothing at all**: charge it for a while, then hold the button until the bar
  appears.
