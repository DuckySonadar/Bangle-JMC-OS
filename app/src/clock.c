/*
 * Wall-clock time. The iPhone's Current Time Service gives local time; we
 * store it as an offset from the kernel's uptime counter, which runs from the
 * 32.768 kHz crystal (typically within +/-20 ppm, under 2 s a day). Every
 * reconnect, every time change on the phone and an hourly re-read while
 * connected put it right again.
 *
 * Nothing survives a restart yet: the time is unknown until the phone
 * reconnects, which a bonded iPhone normally does within seconds.
 */
#include "clock.h"

#include <zephyr/kernel.h>

static struct k_spinlock lock;
static bool is_set;
static int64_t local_ms_at_base; /* local ms since 2000-01-01 at uptime_base */
static int64_t uptime_base;      /* k_uptime_get() at the last sync */

void clock_set_local(const struct caltime *t, uint8_t frac256)
{
	int64_t ms = cal_to_secs(t) * 1000 + (frac256 * 1000) / 256;
	k_spinlock_key_t key = k_spin_lock(&lock);

	local_ms_at_base = ms;
	uptime_base = k_uptime_get();
	is_set = true;
	k_spin_unlock(&lock, key);
}

bool clock_now_ms(int64_t *ms)
{
	k_spinlock_key_t key = k_spin_lock(&lock);
	bool ok = is_set;

	if (ok) {
		*ms = local_ms_at_base + (k_uptime_get() - uptime_base);
	}
	k_spin_unlock(&lock, key);
	return ok;
}

bool clock_now(struct caltime *t)
{
	int64_t ms;

	if (!clock_now_ms(&ms)) {
		return false;
	}
	cal_from_secs(ms / 1000, t);
	return true;
}

int64_t clock_since_sync_s(void)
{
	k_spinlock_key_t key = k_spin_lock(&lock);
	int64_t s = is_set ? (k_uptime_get() - uptime_base) / 1000 : -1;

	k_spin_unlock(&lock, key);
	return s;
}
