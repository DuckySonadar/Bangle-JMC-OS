/*
 * Runs before any driver. Espruino's bootloader hands over with things we
 * must deal with straight away:
 *
 *  1. The hardware watchdog is already running (5 s, reload register 0). It
 *     cannot be stopped, so feed it now and keep feeding it (see wdog.c).
 *  2. RESETREAS may still hold why the chip last reset. Capture it for the
 *     status screen, then clear it so the next boot starts clean. (Bootloaders
 *     before 2v26 clear it themselves, so it usually reads 0.)
 *  3. GPREGRET2 may hold the restart cause JMC OS wrote before its own
 *     restarts (see restart.h). It survives every reset but power loss.
 *
 * It also turns on the DC/DC converter behind Espruino's lockup guard, and
 * normalises the 32 kHz clock and RTC1 in case the bootloader left either
 * running in a state Zephyr's drivers don't expect.
 */
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include <nrfx.h>

#include "early_init.h"
#include "restart.h"

#define WDT_RELOAD 0x6E524635UL

/*
 * Written to GPREGRET while the DC/DC converter is switched on. If the chip
 * locks up at that moment (missing or faulty inductor), the value survives
 * the lockup reset and we skip the converter from then on. The same value and
 * logic as Espruino (targets/nrf5x/bluetooth.c), so either firmware honours a
 * mark the other left. 0xDC is clear of the bootloader's DFU values (0xB0-0xB7).
 */
#define DCDC_GUARD 0xDCU

uint32_t jmc_resetreas;
bool jmc_wdt_was_running;
uint32_t jmc_lfclk_at_boot;
uint8_t jmc_restart_marker;
enum jmc_dcdc jmc_dcdc;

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

static void dcdc_on_guarded(void)
{
	uint32_t old = NRF_POWER->GPREGRET;

	if (old == DCDC_GUARD) {
		jmc_dcdc = JMC_DCDC_SKIPPED;
		return;
	}
	NRF_POWER->GPREGRET = DCDC_GUARD;
	NRF_POWER->DCDCEN = 1;
	NRF_POWER->GPREGRET = old;
	jmc_dcdc = JMC_DCDC_ON;
}

static int jmc_early_init(void)
{
	uint32_t m;

	jmc_wdt_was_running = NRF_WDT->RUNSTATUS != 0;
	jmc_wdt_feed_hw();

	jmc_resetreas = NRF_POWER->RESETREAS;
	NRF_POWER->RESETREAS = jmc_resetreas; /* write-1-to-clear */

	/* Only take our own values: the bootloader uses 0xA8-0xAF in this register. */
	m = NRF_POWER->GPREGRET2;
	if (m >= JMC_RST_FIRST && m <= JMC_RST_LAST) {
		jmc_restart_marker = (uint8_t)m;
		NRF_POWER->GPREGRET2 = 0;
	}

	dcdc_on_guarded();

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

void jmc_set_restart_marker(enum jmc_restart why)
{
	NRF_POWER->GPREGRET2 = (uint32_t)why;
}
