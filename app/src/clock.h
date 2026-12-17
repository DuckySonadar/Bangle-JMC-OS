#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "caltime.h"

/* Set local time (from the phone). frac256 is 1/256ths of a second. */
void clock_set_local(const struct caltime *t, uint8_t frac256);

/* Current local time; false if it has not been set since boot. */
bool clock_now(struct caltime *t);
bool clock_now_ms(int64_t *ms_since_2000);

/* Seconds since the last sync, or -1 if never synced. */
int64_t clock_since_sync_s(void);
