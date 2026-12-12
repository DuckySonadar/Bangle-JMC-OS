/*
 * JMC OS, milestone 0 ("heartbeat").
 *
 * Proves the basics on real hardware: the firmware boots through Espruino's
 * bootloader, keeps its watchdog fed, drives the memory LCD, and reads the
 * button, battery and charger. A short press buzzes, lights the backlight and
 * flips between the heartbeat and system screens. Holding the button ~10 s
 * reboots (and is the way back into update mode).
 */
#include <stdio.h>

#include <zephyr/kernel.h>

#include <nrfx.h>

#include "early_init.h"
#include "hw.h"
#include "lcd.h"
#include "screens.h"
#include "wdog.h"

#ifndef JMC_BUILD
#define JMC_BUILD "dev"
#endif

#define SPLASH_MS 1500
#define BATTERY_PERIOD_MS 30000
#define BACKLIGHT_MS 5000
#define HOLD_SCREEN_MS 1500 /* show the reboot countdown after this long */

static struct gfx fb;
static K_SEM_DEFINE(ui_wake, 0, 1);

static void reset_reason(uint32_t r, const char **lng, const char **shrt)
{
	if (r & POWER_RESETREAS_DOG_Msk) {
		*lng = "Watchdog", *shrt = "WDT";
	} else if (r & POWER_RESETREAS_LOCKUP_Msk) {
		*lng = "CPU lockup", *shrt = "LOCK";
	} else if (r & POWER_RESETREAS_SREQ_Msk) {
		*lng = "Software", *shrt = "SW";
	} else if (r & POWER_RESETREAS_RESETPIN_Msk) {
		*lng = "Reset pin", *shrt = "PIN";
	} else if (r & POWER_RESETREAS_VBUS_Msk) {
		*lng = "Charger", *shrt = "USB";
	} else if (r & POWER_RESETREAS_OFF_Msk) {
		*lng = "Button wake", *shrt = "BTN";
	} else {
		*lng = "Power on", *shrt = "PWR";
	}
}

static const char *lfclk_name(void)
{
	uint32_t s = NRF_CLOCK->LFCLKSTAT;

	if (!(s & CLOCK_LFCLKSTAT_STATE_Msk)) {
		return "Not running";
	}
	switch ((s & CLOCK_LFCLKSTAT_SRC_Msk) >> CLOCK_LFCLKSTAT_SRC_Pos) {
	case CLOCK_LFCLKSTAT_SRC_Xtal:
		return "Crystal";
	case CLOCK_LFCLKSTAT_SRC_RC:
		return "RC (no crystal?)";
	case CLOCK_LFCLKSTAT_SRC_Synth:
		return "Synth";
	default:
		return "Unknown";
	}
}

int main(void)
{
	struct m0_state s = {
		.screen = M0_SPLASH,
		.build = JMC_BUILD,
		.batt_pct = -1,
		.batt_mv = -1,
	};
	uint32_t last_batt = 0;
	enum m0_screen page = M0_HEARTBEAT;

	reset_reason(jmc_resetreas, &s.reset_long, &s.reset_short);
	hw_init(&ui_wake);
	wdog_start();
	lcd_init();

	s.touch = hw_touch_status();
	s.wdt_running = jmc_wdt_was_running;
	m0_draw(&fb, &s);
	lcd_flush(&fb);
	hw_buzz(80);
	hw_backlight_for(SPLASH_MS + 1000);
	k_msleep(SPLASH_MS);

	hw_battery(&s.batt_mv, &s.batt_pct);
	last_batt = k_uptime_get_32();

	for (;;) {
		uint32_t now = k_uptime_get_32();
		uint32_t hold = wdog_hold_ms();
		k_timeout_t wait;

		wdog_heartbeat();

		while (hw_button_take_press()) {
			s.presses++;
			page = (page == M0_HEARTBEAT) ? M0_DIAG : M0_HEARTBEAT;
			hw_buzz(40);
			hw_backlight_for(BACKLIGHT_MS);
		}
		if (now - last_batt >= BATTERY_PERIOD_MS) {
			hw_battery(&s.batt_mv, &s.batt_pct);
			last_batt = now;
		}

		s.uptime_s = now / 1000;
		s.charging = hw_charging();
		s.lfclk = lfclk_name();
		s.wdt_running = NRF_WDT->RUNSTATUS != 0;

		if (wdog_rebooting()) {
			s.screen = M0_REBOOTING;
		} else if (hw_button_down() && hold >= HOLD_SCREEN_MS) {
			int left = (int)((WDOG_HOLD_TO_REBOOT_MS - hold + 999) / 1000);

			s.screen = M0_HOLD;
			s.hold_left_s = left < 1 ? 1 : left;
			hw_backlight_for(BACKLIGHT_MS);
		} else {
			s.screen = page;
		}

		m0_draw(&fb, &s);
		lcd_flush(&fb);

		/* Sleep to the next whole second, or poll faster while the button is down. */
		if (hw_button_down() || wdog_rebooting()) {
			wait = K_MSEC(200);
		} else {
			wait = K_MSEC(1000 - (k_uptime_get_32() % 1000));
		}
		k_sem_take(&ui_wake, wait);
	}
	return 0;
}
