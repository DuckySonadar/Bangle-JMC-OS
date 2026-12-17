#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Start feeding the bootloader's watchdog from the system work queue. */
void wdog_start(void);

/*
 * The main loop promises to call this again within within_ms. If it does not,
 * the feeder restarts the chip and records a hang.
 */
void wdog_checkin(uint32_t within_ms);

/* Feed the hardware watchdog now (a hold just ended: give back the full period). */
void wdog_feed_now(void);

/*
 * Stop feeding for good, so the hardware watchdog resets the chip within its
 * 5 s period. Returns false if the watchdog is not running.
 */
bool wdog_let_bite(void);
