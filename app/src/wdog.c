/*
 * Watchdog feeding, hang detection, and the watchdog as the hold-to-reboot timer.
 *
 * The bootloader leaves a 5 s hardware watchdog running, and it cannot be
 * stopped. We feed it once a second from the system work queue, but only while
 * the main loop keeps its promises: each pass it says when it will be back
 * (wdog_checkin), so it can sleep a whole minute between clock updates and a
 * hang is still caught. If it misses its deadline, the feeder restarts the
 * chip with a soft reset, which keeps the restart cause (see restart.h) and
 * comes straight back into JMC OS.
 *
 * Holding the button is different, because the wearer may want update mode.
 * On this watch, after a soft reset Espruino's 2v19 bootloader starts the app
 * at once without drawing anything or looking at the button (seen on
 * hardware, December 2026; its published source suggests otherwise). After a
 * watchdog reset it shows its screen and, with the button still held, the
 * update-mode bar, which is how Espruino's own hold-to-reboot works. So:
 *
 *  - Once the button has been held HW_HOLD_MENU_MS, the feeder stops feeding.
 *    If the wearer lets go before HW_HOLD_REBOOT_MS (turn off), the main loop
 *    feeds at once and the feeder carries on. The last feed came 0.5-1.5 s
 *    into the hold, so the watchdog would reset the chip 5.5-6.5 s in.
 *  - At HW_HOLD_REBOOT_MS the main loop shows the rebooting screen and calls
 *    wdog_let_bite(): nothing feeds again, whatever the button does.
 *  - If the main loop is stuck, the same not-feeding resets the chip anyway.
 */
#include "wdog.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <nrfx.h>

#include "early_init.h"
#include "hw.h"
#include "power.h"

#define FEED_PERIOD_MS 1000
#define FIRST_CHECKIN_MS 5000

static struct k_work_delayable feed_work;
static atomic_t deadline;
static atomic_t biting; /* set once: never feed again */

void wdog_checkin(uint32_t within_ms)
{
	atomic_set(&deadline, (atomic_val_t)(k_uptime_get_32() + within_ms));
}

static void feed(struct k_work *work)
{
	uint32_t now = k_uptime_get_32();

	ARG_UNUSED(work);

	if (atomic_get(&biting)) {
		return;
	}
	if ((int32_t)(now - (uint32_t)atomic_get(&deadline)) > 0) {
		power_restart(JMC_RST_HANG);
	}
	if (hw_button_held_ms() < HW_HOLD_MENU_MS) {
		jmc_wdt_feed_hw();
	}
	k_work_schedule(&feed_work, K_MSEC(FEED_PERIOD_MS));
}

void wdog_feed_now(void)
{
	if (!atomic_get(&biting)) {
		jmc_wdt_feed_hw();
	}
}

bool wdog_let_bite(void)
{
	if (!NRF_WDT->RUNSTATUS) {
		return false;
	}
	atomic_set(&biting, 1);
	return true;
}

void wdog_start(void)
{
	wdog_checkin(FIRST_CHECKIN_MS);
	k_work_init_delayable(&feed_work, feed);
	k_work_schedule(&feed_work, K_NO_WAIT);
}
