#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "restart.h"

enum jmc_dcdc {
	JMC_DCDC_OFF = 0,  /* never tried */
	JMC_DCDC_ON,       /* converter enabled at boot */
	JMC_DCDC_SKIPPED,  /* a lockup while enabling it was recorded: staying on LDO */
};

extern uint32_t jmc_resetreas;      /* NRF_POWER->RESETREAS as found at boot */
extern bool jmc_wdt_was_running;    /* did the bootloader start the watchdog? */
extern uint32_t jmc_lfclk_at_boot;  /* NRF_CLOCK->LFCLKSTAT as found at boot */
extern uint8_t jmc_restart_marker;  /* enum jmc_restart left by the last run, or 0 */
extern enum jmc_dcdc jmc_dcdc;

/* Reload every enabled watchdog reload register. Safe from any context. */
void jmc_wdt_feed_hw(void);

/* Record why JMC OS is about to restart; read back by the next boot. */
void jmc_set_restart_marker(enum jmc_restart why);
