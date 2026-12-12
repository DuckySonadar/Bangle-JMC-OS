/* The M0 screens. Pure drawing code: state in, pixels out. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "gfx.h"

enum m0_screen {
	M0_SPLASH,
	M0_HEARTBEAT,
	M0_DIAG,
	M0_HOLD,
	M0_REBOOTING,
};

struct m0_state {
	enum m0_screen screen;
	const char *build;       /* git describe of the firmware */
	uint32_t uptime_s;
	int batt_pct;            /* -1 if unknown */
	int batt_mv;             /* -1 if unknown */
	bool charging;
	uint32_t presses;
	const char *reset_long;  /* e.g. "WATCHDOG" */
	const char *reset_short; /* e.g. "WDT" */
	const char *lfclk;       /* 32 kHz clock source: "Crystal", "RC", ... */
	bool wdt_running;
	const char *touch;       /* touch controller: "Asleep", "No reply" */
	int hold_left_s;         /* M0_HOLD: seconds until the reboot starts */
};

void m0_draw(struct gfx *g, const struct m0_state *s);
