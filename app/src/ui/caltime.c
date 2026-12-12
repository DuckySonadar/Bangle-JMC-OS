/*
 * Calendar arithmetic for local wall-clock time, counted in seconds from
 * 2000-01-01 00:00:00. Pure C so the host preview and tests use the same code.
 *
 * days_from_civil() and civil_from_days() are Howard Hinnant's public-domain
 * algorithms ("chrono-Compatible Low-Level Date Algorithms",
 * https://howardhinnant.github.io/date_algorithms.html), shifted to a 2000 epoch.
 */
#include "caltime.h"

#define DAYS_1970_TO_2000 10957

static const char *const wdays[7] = {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
static const char *const months[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
				       "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

static int64_t days_from_civil(int64_t y, unsigned int m, unsigned int d)
{
	int64_t era;
	unsigned int yoe, doy, doe;

	y -= m <= 2;
	era = (y >= 0 ? y : y - 399) / 400;
	yoe = (unsigned int)(y - era * 400);
	doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return era * 146097 + (int64_t)doe - 719468;
}

static void civil_from_days(int64_t z, int64_t *y, unsigned int *m, unsigned int *d)
{
	int64_t era;
	unsigned int doe, yoe, doy, mp;

	z += 719468;
	era = (z >= 0 ? z : z - 146096) / 146097;
	doe = (unsigned int)(z - era * 146097);
	yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	*y = (int64_t)yoe + era * 400;
	doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	mp = (5 * doy + 2) / 153;
	*d = doy - (153 * mp + 2) / 5 + 1;
	*m = mp < 10 ? mp + 3 : mp - 9;
	*y += *m <= 2;
}

static bool leap(unsigned int y)
{
	return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

bool cal_valid(const struct caltime *t)
{
	static const uint8_t mdays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
	unsigned int dim;

	if (t->year < 2000 || t->year > 2199 || t->month < 1 || t->month > 12) {
		return false;
	}
	dim = mdays[t->month - 1] + (t->month == 2 && leap(t->year));
	return t->day >= 1 && t->day <= dim && t->hour < 24 && t->min < 60 && t->sec < 60;
}

int64_t cal_to_secs(const struct caltime *t)
{
	int64_t days = days_from_civil(t->year, t->month, t->day) - DAYS_1970_TO_2000;

	return days * 86400 + t->hour * 3600 + t->min * 60 + t->sec;
}

void cal_from_secs(int64_t s, struct caltime *t)
{
	int64_t days = s / 86400, y;
	int64_t rem = s % 86400;
	unsigned int m, d;

	if (rem < 0) {
		rem += 86400;
		days--;
	}
	civil_from_days(days + DAYS_1970_TO_2000, &y, &m, &d);
	t->year = (uint16_t)y;
	t->month = (uint8_t)m;
	t->day = (uint8_t)d;
	t->hour = (uint8_t)(rem / 3600);
	t->min = (uint8_t)(rem / 60 % 60);
	t->sec = (uint8_t)(rem % 60);
	/* 2000-01-01 was a Saturday (index 5 with Monday as 0). */
	t->wday = (uint8_t)(((days % 7) + 7 + 5) % 7);
}

const char *cal_wday_name(unsigned int wday)
{
	return wday < 7 ? wdays[wday] : "---";
}

const char *cal_month_name(unsigned int month)
{
	return month >= 1 && month <= 12 ? months[month - 1] : "---";
}
