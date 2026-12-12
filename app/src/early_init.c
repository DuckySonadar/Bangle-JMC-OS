/*
 * Runs before any driver. Espruino's bootloader hands over with two things we
 * must deal with straight away:
 *
 *  1. The hardware watchdog is already running (5 s, reload register 0). It
 *     cannot be stopped, so feed it now and keep feeding it (see wdog.c).
 *  2. RESETREAS still holds why the chip last reset. Capture it for the
 *     diagnostics screen, then clear it so the next boot starts clean.
 *
 * It also normalises the 32 kHz clock and RTC1 in case the bootloader left
 * either running in a state Zephyr's drivers don't expect.
 */
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include <nrfx.h>

#include "early_init.h"

#define WDT_RELOAD 0x6E524635UL

uint32_t jmc_resetreas;
bool jmc_wdt_was_running;
uint32_t jmc_lfclk_at_boot;

void jmc_wdt_feed_hw(void)
{
	if (NRF_WDT->RUNSTATUS) {
		for (int i = 0; i < 8; i++) {
			if (NRF_WDT->RREN & (1UL << i)) {
				NRF_WDT->RR[i] = WDT_RELOAD;
			}
		}
	}
}

static int jmc_early_init(void)
{
	jmc_wdt_was_running = NRF_WDT->RUNSTATUS != 0;
	jmc_wdt_feed_hw();

	jmc_resetreas = NRF_POWER->RESETREAS;
	NRF_POWER->RESETREAS = jmc_resetreas; /* write-1-to-clear */

	/* Zephyr's system timer owns RTC1; its prescaler can only be set while stopped. */
	NRF_RTC1->TASKS_STOP = 1;
	NRF_RTC1->INTENCLR = 0xFFFFFFFFUL;
	NRF_RTC1->EVTENCLR = 0xFFFFFFFFUL;
	NRF_RTC1->TASKS_CLEAR = 1;

	/*
	 * LFCLKSRC is ignored while the clock runs. If something started it from
	 * the internal RC oscillator, stop it so Zephyr can restart it from the
	 * 32.768 kHz crystal (better timekeeping). The watchdog keeps its own RC
	 * clock while LFCLK is down.
	 */
	jmc_lfclk_at_boot = NRF_CLOCK->LFCLKSTAT;
	if ((jmc_lfclk_at_boot & CLOCK_LFCLKSTAT_STATE_Msk) &&
	    ((jmc_lfclk_at_boot & CLOCK_LFCLKSTAT_SRC_Msk) >> CLOCK_LFCLKSTAT_SRC_Pos) !=
		    CLOCK_LFCLKSTAT_SRC_Xtal) {
		NRF_CLOCK->TASKS_LFCLKSTOP = 1;
		for (int i = 0; i < 1000 && (NRF_CLOCK->LFCLKSTAT & CLOCK_LFCLKSTAT_STATE_Msk);
		     i++) {
			k_busy_wait(10);
		}
	}
	return 0;
}

SYS_INIT(jmc_early_init, PRE_KERNEL_1, 0);
