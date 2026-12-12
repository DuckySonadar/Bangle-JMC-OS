#pragma once
#include <stdint.h>

/* Start feeding the bootloader's watchdog from the system work queue. */
void wdog_start(void);

/*
 * The main loop promises to call this again within within_ms. If it does not,
 * the feeder restarts the chip and records a hang.
 */
void wdog_checkin(uint32_t within_ms);
