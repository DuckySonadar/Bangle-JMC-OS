/*
 * Checks app/src/ui/caltime.c against dates computed independently with
 * Python's datetime module, and round-trips every day from 2000 to 2199.
 * Build and run: cc -std=c11 -Wall -Wextra -Iapp/src/ui host/test_caltime.c \
 *   app/src/ui/caltime.c -o /tmp/t && /tmp/t
 */
#include <stdio.h>

#include "caltime.h"

/* seconds since 2000-01-01, y, m, d, h, min, s, weekday (0 = Monday) */
static const struct {
	long long s;
	int y, m, d, h, mi, se, wd;
} vec[] = {
	{0LL, 2000, 1, 1, 0, 0, 0, 5},
	{59LL, 2000, 1, 1, 0, 0, 59, 5},
	{86399LL, 2000, 1, 1, 23, 59, 59, 5},
	{86400LL, 2000, 1, 2, 0, 0, 0, 6},
	{951782400LL, 2030, 2, 28, 0, 0, 0, 3},
	{951868800LL, 2030, 3, 1, 0, 0, 0, 4},
	{3155760000LL, 2100, 1, 1, 0, 0, 0, 4},
	{851040000LL, 2026, 12, 20, 0, 0, 0, 6},
	{4872057333LL, 2154, 5, 22, 13, 15, 33, 2},
	{3280387012LL, 2103, 12, 14, 10, 36, 52, 4},
	{1095513148LL, 2034, 9, 18, 13, 12, 28, 0},
	{1930549411LL, 2061, 3, 5, 7, 43, 31, 5},
	{2798570523LL, 2088, 9, 5, 20, 42, 3, 6},
	{3387541014LL, 2107, 5, 7, 15, 36, 54, 5},
	{403123852LL, 2012, 10, 9, 18, 50, 52, 1},
	{4416718760LL, 2139, 12, 17, 10, 19, 20, 3},
	{3589583794LL, 2113, 10, 1, 2, 36, 34, 6},
	{6153687686LL, 2195, 1, 1, 5, 41, 26, 3},
	{4304012710LL, 2136, 5, 21, 23, 5, 10, 0},
	{1912923437LL, 2060, 8, 13, 7, 37, 17, 4}
};

int main(void)
{
	int bad = 0;
	struct caltime t;

	for (unsigned int i = 0; i < sizeof(vec) / sizeof(vec[0]); i++) {
		cal_from_secs(vec[i].s, &t);
		if (t.year != vec[i].y || t.month != vec[i].m || t.day != vec[i].d ||
		    t.hour != vec[i].h || t.min != vec[i].mi || t.sec != vec[i].se ||
		    t.wday != vec[i].wd || cal_to_secs(&t) != vec[i].s || !cal_valid(&t)) {
			printf("mismatch at %lld\n", vec[i].s);
			bad++;
		}
	}
	for (long long day = 0; day < 73049; day++) { /* 2000-01-01 .. 2199-12-31 */
		cal_from_secs(day * 86400 + 43210, &t);
		if (!cal_valid(&t) || cal_to_secs(&t) != day * 86400 + 43210) {
			printf("round trip failed on day %lld\n", day);
			bad++;
			break;
		}
	}
	t = (struct caltime){.year = 2026, .month = 2, .day = 29};
	bad += cal_valid(&t); /* 2026 is not a leap year */
	t = (struct caltime){.year = 2028, .month = 2, .day = 29};
	bad += !cal_valid(&t);
	printf(bad ? "caltime: %d FAILED\n" : "caltime: all passed\n", bad);
	return bad != 0;
}
