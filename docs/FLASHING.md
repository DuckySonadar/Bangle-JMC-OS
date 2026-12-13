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

iOS may also ask whether JMC OS can show your notifications. Saying yes is
fine. M1 doesn't use notifications yet; M2 will.

If JMC OS doesn't appear in Bluetooth settings, use *nRF Connect for Mobile*
instead: on the **Scanner** tab, tap **Connect** next to *JMC OS*, and the same
pairing request appears. Once paired, JMC OS is listed under *My Devices* in
iOS Settings and reconnects from there. Please tell me if you have to do this.

After pairing, the iPhone reconnects by itself whenever the watch is in range.
You don't need to do anything.

## Using it

| Do this | What happens |
|---|---|
| Short press | Face → **STATUS** → **SYSTEM** → face. Short buzz, backlight on for 5 s. Pages go back to the face after 30 s. |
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
  long ago the time came from the phone. The empty top slot is for unread
  messages, which arrive in M2.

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
