/* Local calendar time <-> seconds since 2000-01-01 00:00:00. Pure C. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

struct caltime {
	uint16_t year;  /* 2000-2199 */
	uint8_t month;  /* 1-12 */
	uint8_t day;    /* 1-31 */
	uint8_t hour;   /* 0-23 */
	uint8_t min;
	uint8_t sec;
	uint8_t wday;   /* 0 = Monday ... 6 = Sunday; set by cal_from_secs() */
};

bool cal_valid(const struct caltime *t);
int64_t cal_to_secs(const struct caltime *t);
void cal_from_secs(int64_t s, struct caltime *t);

/* "MON".."SUN" and "JAN".."DEC", upper case for the kicker line. */
const char *cal_wday_name(unsigned int wday);
const char *cal_month_name(unsigned int month);
