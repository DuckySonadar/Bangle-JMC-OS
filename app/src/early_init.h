#pragma once
#include <stdbool.h>
#include <stdint.h>

extern uint32_t jmc_resetreas;     /* NRF_POWER->RESETREAS as found at boot */
extern bool jmc_wdt_was_running;   /* did the bootloader start the watchdog? */
extern uint32_t jmc_lfclk_at_boot; /* NRF_CLOCK->LFCLKSTAT as found at boot */

/* Reload every enabled watchdog reload register. Safe from any context. */
void jmc_wdt_feed_hw(void);
