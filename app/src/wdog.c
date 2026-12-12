/*
 * Watchdog feeding, hang detection and the hold-to-reboot backstop.
 *
 * The bootloader leaves a 5 s hardware watchdog running, and it cannot be
 * stopped. We feed it once a second from the system work queue, but only while
 * the main loop keeps its promises: each pass it says when it will be back
 * (wdog_checkin), so it can sleep a whole minute between clock updates and a
 * hang is still caught. If it misses its deadline, the feeder restarts the
 * chip with a soft reset, which keeps the restart cause (see restart.h).
 *
 * Holding the button 5 s reboots. The main loop does that itself and on time;
 * the feeder does it a second later in case the main loop cannot. If the work
 * queue itself is stuck, nothing feeds the watchdog and it resets the chip
 * within 5 s: the last resort, which leaves no restart cause behind.
 *
 * If the button is still held when the bootloader starts, releasing it at the
 * progress bar enters DFU (update) mode, the same as with Espruino.
 */
#include "wdog.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include "early_init.h"
#include "hw.h"
#include "power.h"

#define FEED_PERIOD_MS 1000
#define BACKSTOP_HOLD_MS (HW_HOLD_REBOOT_MS + 1000)
#define FIRST_CHECKIN_MS 5000

static struct k_work_delayable feed_work;
static atomic_t deadline;

void wdog_checkin(uint32_t within_ms)
{
	atomic_set(&deadline, (atomic_val_t)(k_uptime_get_32() + within_ms));
}

static void feed(struct k_work *work)
{
	uint32_t now = k_uptime_get_32();

	ARG_UNUSED(work);

	if ((int32_t)(now - (uint32_t)atomic_get(&deadline)) > 0) {
		power_restart(JMC_RST_HANG);
	}
	if (hw_button_held_ms() >= BACKSTOP_HOLD_MS) {
		power_restart(JMC_RST_HOLD);
	}
	jmc_wdt_feed_hw();
	k_work_schedule(&feed_work, K_MSEC(FEED_PERIOD_MS));
}

void wdog_start(void)
{
	wdog_checkin(FIRST_CHECKIN_MS);
	k_work_init_delayable(&feed_work, feed);
	k_work_schedule(&feed_work, K_NO_WAIT);
}
