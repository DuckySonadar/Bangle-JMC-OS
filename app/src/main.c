/*
 * JMC OS, milestone 1: a watch that pairs with an iPhone and takes its time.
 *
 * The main loop sleeps until something happens (button, charger, Bluetooth)
 * or the face needs its next minute, draws the current screen, and sends the
 * panel only the lines that changed.
 *
 * Button: a short press cycles face -> status -> system -> face, or answers a
 * pairing request. Hold 1.5 s and release to turn off; hold 5 s to reboot
 * (and keep holding into the bootloader for update mode).
 */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <nrfx.h>

#include "ble.h"
#include "clock.h"
#include "early_init.h"
#include "hw.h"
#include "lcd.h"
#include "power.h"
#include "screens.h"
#include "store.h"
#include "wdog.h"

#ifndef JMC_BUILD
#define JMC_BUILD "dev"
#endif

#define SPLASH_MS 1500
#define BACKLIGHT_MS 5000
#define PAGE_TIMEOUT_MS 30000  /* status pages fall back to the face */
#define PAIR_ANSWER_MS 30000   /* an unanswered pairing request is refused */
#define PAIR_RESULT_MS 4000    /* how long "paired" / "not paired" stays up */
#define BATTERY_PERIOD_MS 60000
#define HOLD_POLL_MS 100
#define OFF_NOTICE_MS 1500
#define CHECKIN_SLACK_MS 5000
#define WDT_BITE_WAIT_MS 7000 /* the 5 s watchdog period, plus margin */

enum page {
	PAGE_FACE,
	PAGE_STATUS,
	PAGE_SYSTEM,
	PAGE_COUNT,
};

static struct gfx fb;
static K_SEM_DEFINE(ui_wake, 0, 1);
static char store_text[24] = "Ready";

static const char *restart_text(void)
{
	uint32_t r = jmc_resetreas;

	if (store_firmware_changed()) {
		return "Firmware update";
	}
	switch (jmc_restart_marker) {
	case JMC_RST_HOLD:
		return "Button held";
	case JMC_RST_HANG:
		return "Hang, restarted";
	case JMC_RST_FAULT:
		return "Crash, restarted";
	case JMC_RST_OFF:
		return "After power off";
	case JMC_RST_SW:
		return "Software";
	default:
		break;
	}
	if (store_first_run()) {
		return "First start";
	}
	/* Hold-to-reboot goes through the watchdog, which clears the marker. */
	if (hw_button_down_at_start()) {
		return "Button held";
	}
	/* Bootloaders before 2v26 clear RESETREAS, so this is usually empty. */
	if (r & POWER_RESETREAS_DOG_Msk) {
		return "Watchdog";
	} else if (r & POWER_RESETREAS_LOCKUP_Msk) {
		return "CPU lockup";
	} else if (r & POWER_RESETREAS_SREQ_Msk) {
		return "Software";
	} else if (r & POWER_RESETREAS_RESETPIN_Msk) {
		return "Reset pin";
	} else if (r & POWER_RESETREAS_VBUS_Msk) {
		return "Charger";
	} else if (r & POWER_RESETREAS_OFF_Msk) {
		return "Button wake";
	}
	return "Not reported";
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

static const char *power_name(void)
{
	switch (jmc_dcdc) {
	case JMC_DCDC_ON:
		return "DC/DC";
	case JMC_DCDC_SKIPPED:
		return "LDO: DC/DC fault";
	default:
		return "LDO";
	}
}

static bool pair_waiting_for_wearer(enum ble_pair p)
{
	return p == BLE_PAIR_CONFIRM || p == BLE_PAIR_DISPLAY || p == BLE_PAIR_ASK;
}

static void show(struct ui_state *s)
{
	ui_draw(&fb, s);
	lcd_flush(&fb);
}

static FUNC_NORETURN void shut_down(struct ui_state *s)
{
	s->screen = UI_OFF;
	show(s);
	wdog_checkin(OFF_NOTICE_MS + 2 * CHECKIN_SLACK_MS);
	ble_shutdown();
	k_msleep(OFF_NOTICE_MS);
	hw_outputs_off();
	lcd_off();
	k_msleep(20);
	power_off();
}

/*
 * Restart through the hardware watchdog, so the bootloader shows its screen
 * and, with the button still held, the update-mode bar (see wdog.c). The
 * watchdog clears GPREGRET2, so the marker set here only counts if the soft
 * reset below has to be used; restart_text() recognises the hold instead by
 * the button being down when JMC OS starts again.
 */
static FUNC_NORETURN void reboot_by_watchdog(void)
{
	jmc_set_restart_marker(JMC_RST_HOLD);
	if (wdog_let_bite()) {
		k_msleep(WDT_BITE_WAIT_MS);
	}
	power_restart(JMC_RST_HOLD);
}

static void fill_ble(struct ui_state *s, const struct ble_status *b)
{
	s->link = b->link;
	s->cts = b->cts;
	s->bonds = b->bonds;
	s->sec_err = b->sec_err;
	s->ble_err = b->err;
	s->pair = b->pair;
	s->passkey = b->passkey;
	s->pair_msg = b->pair_msg;
}

/* Milliseconds to wait before the next pass. */
static uint32_t next_wait(const struct ui_state *s, enum page page, uint32_t now,
			  uint32_t page_since, uint32_t pair_since, bool holding)
{
	uint32_t wait;
	int64_t ms;

	if (holding) {
		return HOLD_POLL_MS;
	}
	if (s->screen == UI_PAIR) {
		uint32_t gone = now - pair_since;
		uint32_t limit;

		if (pair_waiting_for_wearer(s->pair)) {
			limit = PAIR_ANSWER_MS;
		} else if (s->pair == BLE_PAIR_DONE || s->pair == BLE_PAIR_FAILED) {
			limit = PAIR_RESULT_MS;
		} else {
			/* Waiting on the phone: its result (or the 30 s SMP timeout) wakes us. */
			return 1000;
		}
		return gone >= limit ? 10 : MIN(limit - gone, 1000);
	}
	if (page == PAGE_STATUS) {
		/* The uptime row counts seconds. */
		wait = 1000 - (now % 1000);
	} else if (clock_now_ms(&ms)) {
		/* Land just after the next minute boundary of the wall clock. */
		wait = (uint32_t)(60000 - (ms % 60000)) + 20;
	} else {
		wait = 60000;
	}
	if (page != PAGE_FACE) {
		uint32_t gone = now - page_since;

		wait = MIN(wait, gone >= PAGE_TIMEOUT_MS ? 10 : PAGE_TIMEOUT_MS - gone);
	}
	return wait;
}

int main(void)
{
	struct ui_state s = {
		.screen = UI_SPLASH,
		.build = JMC_BUILD,
		.milestone = "M1",
		.clock_24h = IS_ENABLED(CONFIG_JMC_CLOCK_24H),
		.batt_pct = -1,
		.batt_mv = -1,
		.since_sync_s = -1,
		.reset = "",
		.store = store_text,
	};
	struct ble_status b;
	enum page page = PAGE_FACE;
	uint32_t t0, last_batt, page_since = 0, pair_since = 0, pair_seq = 0;
	bool was_charging;
	int err;

	hw_init(&ui_wake);
	wdog_start();
	lcd_init();
	power_sleep_unused();

	t0 = k_uptime_get_32();
	show(&s);
	hw_buzz(80);
	hw_backlight_for(SPLASH_MS + 1000);

	/* Bluetooth start-up reads flash; give it room before the first check-in. */
	wdog_checkin(15000);
	err = store_init();
	if (err) {
		snprintk(store_text, sizeof(store_text), "Error %d", err);
	} else if (store_was_wiped()) {
		snprintk(store_text, sizeof(store_text), "Cleared old data");
	}
	ble_init(&ui_wake);
	store_note_build(JMC_BUILD);

	s.reset = restart_text();
	s.lfclk = lfclk_name();
	s.touch = hw_touch_status();
	s.accel = power_accel_status();
	s.flash = power_flash_status();
	s.power = power_name();
	hw_battery(&s.batt_mv, &s.batt_pct);
	last_batt = k_uptime_get_32();
	was_charging = hw_charging();

	if (k_uptime_get_32() - t0 < SPLASH_MS) {
		wdog_checkin(SPLASH_MS + CHECKIN_SLACK_MS);
		k_msleep(SPLASH_MS - (k_uptime_get_32() - t0));
	}

	for (;;) {
		uint32_t now = k_uptime_get_32();
		uint32_t held, wait;

		ble_get_status(&b);

		/* A new pairing event takes over the screen: buzz and light up. */
		if (b.pair_seq != pair_seq) {
			pair_seq = b.pair_seq;
			pair_since = now;
			if (pair_waiting_for_wearer(b.pair)) {
				hw_buzz(150);
				hw_backlight_for(BACKLIGHT_MS * 2);
			} else if (b.pair == BLE_PAIR_DONE || b.pair == BLE_PAIR_FAILED) {
				hw_buzz(b.pair == BLE_PAIR_DONE ? 60 : 300);
				hw_backlight_for(BACKLIGHT_MS);
			}
		}

		while (hw_button_take_press()) {
			hw_backlight_for(BACKLIGHT_MS);
			if (b.pair == BLE_PAIR_CONFIRM || b.pair == BLE_PAIR_ASK) {
				ble_pair_confirm();
				hw_buzz(40);
			} else if (b.pair == BLE_PAIR_DONE || b.pair == BLE_PAIR_FAILED) {
				ble_pair_clear();
			} else if (b.pair == BLE_PAIR_NONE) {
				page = (enum page)((page + 1) % PAGE_COUNT);
				page_since = now;
				hw_buzz(40);
			}
			ble_get_status(&b);
		}

		/* Refuse requests nobody answered; let results go after a while. */
		if (pair_waiting_for_wearer(b.pair) && now - pair_since >= PAIR_ANSWER_MS) {
			ble_pair_refuse("Not answered in time");
		} else if ((b.pair == BLE_PAIR_DONE || b.pair == BLE_PAIR_FAILED) &&
			   now - pair_since >= PAIR_RESULT_MS) {
			ble_pair_clear();
		}
		ble_get_status(&b);

		if (page != PAGE_FACE && now - page_since >= PAGE_TIMEOUT_MS) {
			page = PAGE_FACE;
		}

		if (hw_button_take_long()) {
			/* The feeder paused during the hold; give back the full period. */
			wdog_feed_now();
			shut_down(&s);
		}
		held = hw_button_held_ms();
		if (held >= HW_HOLD_REBOOT_MS) {
			s.screen = UI_REBOOT;
			show(&s);
			reboot_by_watchdog();
		}

		s.charging = hw_charging();
		if (now - last_batt >= BATTERY_PERIOD_MS || s.charging != was_charging) {
			hw_battery(&s.batt_mv, &s.batt_pct);
			last_batt = now;
			was_charging = s.charging;
		}

		fill_ble(&s, &b);
		s.time_set = clock_now(&s.now);
		s.since_sync_s = clock_since_sync_s();
		s.uptime_s = now / 1000;
		s.wdt_running = NRF_WDT->RUNSTATUS != 0;

		if (held >= HW_HOLD_MENU_MS) {
			s.screen = UI_HOLD;
			s.hold_left_s = (int)((HW_HOLD_REBOOT_MS - held + 999) / 1000);
			hw_backlight_for(BACKLIGHT_MS);
		} else if (b.pair != BLE_PAIR_NONE) {
			s.screen = UI_PAIR;
		} else {
			static const enum ui_screen pages[PAGE_COUNT] = {UI_FACE, UI_STATUS,
									  UI_SYSTEM};
			s.screen = pages[page];
		}
		show(&s);

		/*
		 * Poll every 100 ms while the button is down. Ask the button, not
		 * held > 0: the pass the press itself wakes usually runs in the same
		 * millisecond, so held is 0 then. Build 744b467 used held > 0, and on
		 * the face (which sleeps to the next minute) the hold went unseen
		 * until the watchdog feeder's 6 s backstop restarted the watch.
		 */
		wait = next_wait(&s, page, k_uptime_get_32(), page_since, pair_since,
				 hw_button_holding());
		wdog_checkin(wait + CHECKIN_SLACK_MS);
		k_sem_take(&ui_wake, K_MSEC(wait));
	}
	return 0;
}
