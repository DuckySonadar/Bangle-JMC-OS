/*
 * Why JMC OS restarted, as it records it in GPREGRET2 just before restarting.
 *
 * Espruino bootloaders before 2v26 clear RESETREAS before starting the app,
 * so the chip's own record is usually gone by the time we look. GPREGRET2 is
 * a retained register: it survives a soft reset, a CPU lockup and waking from
 * System OFF, but a watchdog reset, a pin reset or power loss clears it
 * (Nordic DevZone 54465). So JMC OS restarts itself with a soft reset after a
 * hang or a fault. Hold-to-reboot is the exception: it restarts through the
 * hardware watchdog, because after a soft reset the 2v19 bootloader skips its
 * screen and the update-mode check (see wdog.c), so that restart is recognised
 * by the button still being down when JMC OS starts.
 *
 * The values stay clear of the ones Nordic's bootloader gives meaning to
 * (0xA8-0xAF in GPREGRET2, 0xB0-0xB7 in GPREGRET) and of Espruino's DC/DC
 * guard (0xDC in GPREGRET).
 */
#pragma once

enum jmc_restart {
	JMC_RST_NONE = 0,
	JMC_RST_HOLD = 0x4A, /* button held 5 s: deliberate reboot */
	JMC_RST_HANG = 0x4B, /* the main loop stopped checking in; the feeder rebooted */
	JMC_RST_FAULT = 0x4C, /* CPU fault or kernel panic */
	JMC_RST_OFF = 0x4D,  /* turned off from the hold screen, then back on */
	JMC_RST_SW = 0x4E,   /* software reboot */
};

#define JMC_RST_FIRST JMC_RST_HOLD
#define JMC_RST_LAST JMC_RST_SW
