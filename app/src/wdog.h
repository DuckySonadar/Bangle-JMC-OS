#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Start feeding the bootloader's watchdog from the system work queue. */
void wdog_start(void);

/* The main loop calls this every pass. If it stops, so does the feeding. */
void wdog_heartbeat(void);

/* How long the button has been held, as the feeder saw it (0 if released). */
uint32_t wdog_hold_ms(void);

/* True once feeding has stopped and a reset is on its way. */
bool wdog_rebooting(void);

#define WDOG_HOLD_TO_REBOOT_MS 5000
