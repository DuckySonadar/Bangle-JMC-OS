/*
 * Watchdog feeding with Espruino's escape hatch.
 *
 * The bootloader leaves a 5 s hardware watchdog running. We feed it once a
 * second from the system work queue, but only while
 *   - the main loop has checked in within the last 5 s (a hang reboots), and
 *   - the button has not been held for 5 s (a deliberate reboot).
 * Once feeding stops it stays stopped, and the watchdog resets the chip within
 * 5 s. That is "hold the button ~10 s to reboot", same as stock firmware. If
 * the button is still held when the bootloader starts, releasing it at the
 * progress bar enters DFU (update) mode.
 */
#include "wdog.h"

#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/reboot.h>

#include <nrfx.h>

#include "early_init.h"

#define FEED_PERIOD_MS 1000
#define MAIN_TIMEOUT_MS 5000

static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios);

static struct k_work_delayable feed_work;
static atomic_t last_beat;
static atomic_t hold_ms;
static atomic_t stopping;
static uint32_t held_since;
static uint32_t stopped_at;

void wdog_heartbeat(void)
{
	atomic_set(&last_beat, (atomic_val_t)k_uptime_get_32());
}

uint32_t wdog_hold_ms(void)
{
	return (uint32_t)atomic_get(&hold_ms);
}

bool wdog_rebooting(void)
{
	return atomic_get(&stopping) != 0;
}

static void feed(struct k_work *work)
{
	uint32_t now = k_uptime_get_32();
	bool held = gpio_pin_get_dt(&button) > 0;

	if (held) {
		if (!held_since) {
			held_since = now ? now : 1;
		}
		atomic_set(&hold_ms, (atomic_val_t)(now - held_since));
	} else {
		held_since = 0;
		atomic_set(&hold_ms, 0);
	}

	if (!atomic_get(&stopping)) {
		bool hold_reboot = held && (now - held_since) >= WDOG_HOLD_TO_REBOOT_MS;
		bool main_hung = (now - (uint32_t)atomic_get(&last_beat)) >= MAIN_TIMEOUT_MS;

		if (hold_reboot || main_hung) {
			atomic_set(&stopping, 1);
			stopped_at = now;
		} else {
			jmc_wdt_feed_hw();
		}
	} else if (!NRF_WDT->RUNSTATUS && (now - stopped_at) >= 5000) {
		/* No hardware watchdog (a different bootloader?): reboot by hand. */
		sys_reboot(SYS_REBOOT_COLD);
	}

	k_work_schedule(&feed_work, K_MSEC(FEED_PERIOD_MS));
}

void wdog_start(void)
{
	/* The button is configured by hw_init(); reading it here only needs the port. */
	wdog_heartbeat();
	k_work_init_delayable(&feed_work, feed);
	k_work_schedule(&feed_work, K_NO_WAIT);
}
