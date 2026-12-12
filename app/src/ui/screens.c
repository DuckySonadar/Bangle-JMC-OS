/*
 * M0 screens in the josiahsmakercave.xyz style: black ground, Anton display
 * type, Departure Mono kickers, accent colours, colour pills, and whitespace
 * rather than rules to separate things. Coordinates follow the approved
 * mockups (see docs/design/mockups.png).
 */
#include "screens.h"

#include "fonts.h"

/*
 * Tiny formatters instead of snprintf: the firmware links picolibc's minimal
 * printf, and these behave the same on the watch and in host previews.
 */
static char *put_u(char *p, uint32_t n)
{
	char tmp[10];
	int i = 0;

	do {
		tmp[i++] = (char)('0' + n % 10);
		n /= 10;
	} while (n);
	while (i) {
		*p++ = tmp[--i];
	}
	*p = 0;
	return p;
}

static char *put_02u(char *p, uint32_t n)
{
	*p++ = (char)('0' + (n / 10) % 10);
	*p++ = (char)('0' + n % 10);
	*p = 0;
	return p;
}

static char *put_s(char *p, const char *s)
{
	while (*s) {
		*p++ = *s++;
	}
	*p = 0;
	return p;
}

#define MARGIN 6
#define KICKER_Y 16 /* kicker baseline */
#define BIG1_Y 92   /* stacked Anton 80: first line baseline */
#define BIG2_Y 164  /* second line baseline */
#define COL_X 104   /* right-hand stat column */

static void kicker(struct gfx *g, const char *s, uint8_t c)
{
	gfx_text(g, &font_dep_11, MARGIN, KICKER_Y, s, c);
}

static void pill_right(struct gfx *g, const char *s, uint8_t bg)
{
	int w = gfx_text_width(&font_dep_11, s) + 6;

	gfx_pill(g, &font_dep_11, GFX_W - MARGIN - w, KICKER_Y, s, bg, 0);
}

/* One stat in the right column: a big Anton number over a mono label. */
static void stat(struct gfx *g, int y, const char *value, uint8_t c, const char *label)
{
	gfx_text(g, &font_anton_26, COL_X, y, value, c);
	gfx_text(g, &font_dep_11, COL_X, y + 13, label, JMC_TEXT);
}

static void draw_splash(struct gfx *g, const struct m0_state *s)
{
	kicker(g, "MAKER CAVE", JMC_TEXT);
	pill_right(g, "M0", JMC_YELLOW);
	gfx_text(g, &font_anton_80, 4, BIG1_Y, "JMC", JMC_TEXT);
	gfx_text(g, &font_anton_80, 4, BIG2_Y, "OS", JMC_ORANGE);
	gfx_text_right(g, &font_dep_11, GFX_W - MARGIN, BIG2_Y - 14, s->build, JMC_TEXT);
	gfx_text_right(g, &font_dep_11, GFX_W - MARGIN, BIG2_Y - 1, "[ BOOTING ]", JMC_TEXT);
}

static void draw_heartbeat(struct gfx *g, const struct m0_state *s)
{
	char a[8], b[8], v[12];
	uint32_t t = s->uptime_s;
	bool hours = t >= 3600;

	if (hours) {
		put_02u(a, (t / 3600) % 100);
		put_02u(b, (t / 60) % 60);
	} else {
		put_02u(a, t / 60);
		put_02u(b, t % 60);
	}
	kicker(g, hours ? "UPTIME \xc2\xb7 HR/MIN" : "UPTIME \xc2\xb7 MIN/SEC", JMC_TEXT);
	if (s->charging) {
		pill_right(g, "CHG", JMC_MINT);
	} else {
		pill_right(g, "M0", JMC_YELLOW);
	}

	gfx_text(g, &font_anton_80, 4, BIG1_Y, a, JMC_TEXT);
	gfx_text(g, &font_anton_80, 4, BIG2_Y, b, JMC_ORANGE);

	if (s->batt_pct >= 0) {
		put_s(put_u(v, (uint32_t)s->batt_pct), "%");
	} else {
		put_s(v, "--");
	}
	stat(g, 54, v, JMC_MINT, "BATT");
	put_u(v, s->presses % 100000);
	stat(g, 102, v, JMC_ORANGE, "PRESSES");
	stat(g, 150, s->reset_short, JMC_PURPLE, "RESET");
}

static void row(struct gfx *g, int y, const char *key, uint8_t bg, const char *value)
{
	gfx_pill(g, &font_dep_11, MARGIN, y, key, bg, 42);
	gfx_text(g, &font_inter_13, MARGIN + 42 + 6, y + 1, value, JMC_TEXT);
}

static void draw_diag(struct gfx *g, const struct m0_state *s)
{
	char v[32], k[24];
	uint32_t t = s->uptime_s;

	gfx_text(g, &font_anton_34, MARGIN, 37, "SYSTEM", JMC_ORANGE);
	put_s(put_s(k, "M0 \xc2\xb7 "), s->build);
	gfx_text(g, &font_dep_11, MARGIN, 55, k, JMC_TEXT);

	if (s->batt_mv >= 0) {
		char *p = put_u(v, (uint32_t)s->batt_mv / 1000);

		p = put_s(p, ".");
		p = put_02u(p, ((uint32_t)s->batt_mv % 1000) / 10);
		p = put_s(p, " V \xc2\xb7 ");
		put_s(put_u(p, (uint32_t)s->batt_pct), "%");
	} else {
		put_s(v, "No reading");
	}
	row(g, 74, "BATT", JMC_MINT, v);
	row(g, 90, "CHG", JMC_YELLOW, s->charging ? "Charging" : "Not charging");
	row(g, 106, "RESET", JMC_PURPLE, s->reset_long);
	row(g, 122, "32K", JMC_ORANGE, s->lfclk);
	row(g, 138, "TOUCH", JMC_MINT, s->touch);
	row(g, 154, "WDT", JMC_YELLOW, s->wdt_running ? "Armed \xc2\xb7 5 s" : "Not running");
	{
		char *p = put_u(v, t / 3600);

		p = put_s(p, ":");
		p = put_02u(p, (t / 60) % 60);
		p = put_s(p, ":");
		put_02u(p, t % 60);
	}
	row(g, 170, "UP", JMC_PURPLE, v);
}

static void draw_hold(struct gfx *g, const struct m0_state *s)
{
	char n[4];

	kicker(g, "BUTTON HELD", JMC_TEXT);
	gfx_text(g, &font_anton_34, MARGIN, 52, "HOLD TO", JMC_TEXT);
	gfx_text(g, &font_anton_34, MARGIN, 86, "REBOOT", JMC_ORANGE);
	put_u(n, s->hold_left_s > 0 ? (uint32_t)s->hold_left_s : 0);
	gfx_text(g, &font_anton_80, 4, BIG2_Y, n, JMC_YELLOW);
	gfx_text(g, &font_dep_11, 62, BIG2_Y - 14, "RELEASE TO", JMC_TEXT);
	gfx_text(g, &font_dep_11, 62, BIG2_Y - 1, "CANCEL", JMC_TEXT);
}

static void draw_rebooting(struct gfx *g, const struct m0_state *s)
{
	(void)s;
	kicker(g, "WATCHDOG", JMC_TEXT);
	gfx_text(g, &font_anton_34, MARGIN, 52, "REBOOTING", JMC_ORANGE);
	gfx_text(g, &font_dep_11, MARGIN, 80, "RESTARTING IN A FEW", JMC_TEXT);
	gfx_text(g, &font_dep_11, MARGIN, 95, "SECONDS.", JMC_TEXT);
	gfx_text(g, &font_dep_11, MARGIN, 130, "FOR UPDATE MODE:", JMC_YELLOW);
	gfx_text(g, &font_dep_11, MARGIN, 145, "KEEP HOLDING, THEN", JMC_TEXT);
	gfx_text(g, &font_dep_11, MARGIN, 160, "RELEASE AT THE BAR", JMC_TEXT);
}

void m0_draw(struct gfx *g, const struct m0_state *s)
{
	gfx_clear(g, JMC_BG);
	switch (s->screen) {
	case M0_SPLASH:
		draw_splash(g, s);
		break;
	case M0_HEARTBEAT:
		draw_heartbeat(g, s);
		break;
	case M0_DIAG:
		draw_diag(g, s);
		break;
	case M0_HOLD:
		draw_hold(g, s);
		break;
	case M0_REBOOTING:
		draw_rebooting(g, s);
		break;
	}
}
