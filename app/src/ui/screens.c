/*
 * JMC OS screens in the josiahsmakercave.xyz style: black ground, Anton
 * display type, Departure Mono kickers, accent colours, colour pills, and
 * whitespace rather than rules to separate things. Coordinates follow the
 * approved mockups (docs/design/m1-m2-mockups.png).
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
#define HEAD1_Y 52  /* stacked Anton 34 headline */
#define HEAD2_Y 86
#define FOOT_Y 170  /* bottom line of small print */
#define MIDDOT "\xc2\xb7"

static void kicker(struct gfx *g, const char *s, uint8_t c)
{
	gfx_text(g, &font_dep_11, MARGIN, KICKER_Y, s, c);
}

static void pill_right(struct gfx *g, const char *s, uint8_t bg)
{
	int w = gfx_text_width(&font_dep_11, s) + 6;

	gfx_pill(g, &font_dep_11, GFX_W - MARGIN - w, KICKER_Y, s, bg, 0);
}

static void headline(struct gfx *g, const char *a, uint8_t ca, const char *b, uint8_t cb)
{
	gfx_text(g, &font_anton_34, MARGIN, HEAD1_Y, a, ca);
	gfx_text(g, &font_anton_34, MARGIN, HEAD2_Y, b, cb);
}

/* One stat in the right column: a big Anton value over a mono label. */
static void stat(struct gfx *g, int y, const char *value, uint8_t c, const char *label)
{
	gfx_text(g, &font_anton_26, COL_X, y, value, c);
	gfx_text(g, &font_dep_11, COL_X, y + 13, label, JMC_TEXT);
}

static void footer(struct gfx *g, const char *s, uint8_t c)
{
	gfx_text(g, &font_dep_11, MARGIN, FOOT_Y, s, c);
}

/* "2M", "5H", "3D" since the last sync; "NOW" in the first minute. */
static void age(char *p, int64_t s)
{
	if (s < 0) {
		put_s(p, "--");
	} else if (s < 60) {
		put_s(p, "NOW");
	} else if (s < 3600) {
		put_s(put_u(p, (uint32_t)(s / 60)), "M");
	} else if (s < 48 * 3600) {
		put_s(put_u(p, (uint32_t)(s / 3600)), "H");
	} else {
		put_s(put_u(p, (uint32_t)(s / 86400)), "D");
	}
}

static void link_pill(struct gfx *g, const struct ui_state *s)
{
	switch (s->link) {
	case BLE_LINK_SECURE:
		pill_right(g, "LINK", JMC_MINT);
		break;
	case BLE_LINK_CONNECTED:
		if (s->sec_err) {
			/* Encryption failed: usually an old pairing on the phone. */
			pill_right(g, "RE-PAIR", JMC_ORANGE);
		} else {
			pill_right(g, "WAIT", JMC_YELLOW);
		}
		break;
	case BLE_LINK_ADVERTISING:
		if (s->bonds > 0) {
			pill_right(g, "NO LINK", JMC_TEXT);
		} else {
			pill_right(g, "PAIR ME", JMC_YELLOW);
		}
		break;
	default:
		pill_right(g, "BT OFF", JMC_ORANGE);
		break;
	}
}

/* ---- splash ------------------------------------------------------------------ */

static void draw_splash(struct gfx *g, const struct ui_state *s)
{
	kicker(g, "MAKER CAVE", JMC_TEXT);
	pill_right(g, s->milestone, JMC_YELLOW);
	gfx_text(g, &font_anton_80, 4, BIG1_Y, "JMC", JMC_TEXT);
	gfx_text(g, &font_anton_80, 4, BIG2_Y, "OS", JMC_ORANGE);
	gfx_text_right(g, &font_dep_11, GFX_W - MARGIN, BIG2_Y - 14, s->build, JMC_TEXT);
	gfx_text_right(g, &font_dep_11, GFX_W - MARGIN, BIG2_Y - 1, "[ BOOTING ]", JMC_TEXT);
}

/* ---- watch face -------------------------------------------------------------- */

static void draw_face(struct gfx *g, const struct ui_state *s)
{
	char k[24], h[4], m[4], v[12];

	if (s->time_set) {
		const struct caltime *t = &s->now;
		unsigned int hr = t->hour;
		char *p = put_s(k, cal_wday_name(t->wday));

		p = put_s(p, " ");
		p = put_u(p, t->day);
		p = put_s(p, " ");
		p = put_s(p, cal_month_name(t->month));
		if (!s->clock_24h) {
			put_s(p, hr < 12 ? " AM" : " PM");
			hr %= 12;
			if (hr == 0) {
				hr = 12;
			}
			put_u(h, hr);
		} else {
			put_02u(h, hr);
		}
		put_02u(m, t->min);
	} else {
		put_s(k, "TIME NOT SET");
		put_s(h, "--");
		put_s(m, "--");
	}
	kicker(g, k, JMC_TEXT);
	link_pill(g, s);

	gfx_text(g, &font_anton_80, 4, BIG1_Y, h, JMC_TEXT);
	gfx_text(g, &font_anton_80, 4, BIG2_Y, m, JMC_ORANGE);

	put_u(v, (uint32_t)s->unread);
	stat(g, 54, v, s->unread ? JMC_ORANGE : JMC_TEXT, "MSGS");
	if (s->batt_pct >= 0) {
		put_s(put_u(v, (uint32_t)s->batt_pct), "%");
	} else {
		put_s(v, "--");
	}
	stat(g, 102, v, JMC_MINT, s->charging ? "CHARGING" : "BATT");
	age(v, s->since_sync_s);
	stat(g, 150, v, JMC_PURPLE, "SYNCED");
}

/* ---- status and system pages ------------------------------------------------- */

static void row(struct gfx *g, int y, const char *key, uint8_t bg, const char *value)
{
	gfx_pill(g, &font_dep_11, MARGIN, y, key, bg, 42);
	gfx_text(g, &font_inter_13, MARGIN + 42 + 6, y + 1, value, JMC_TEXT);
}

static void page_title(struct gfx *g, const struct ui_state *s, const char *title)
{
	char k[32];

	gfx_text(g, &font_anton_34, MARGIN, 37, title, JMC_ORANGE);
	put_s(put_s(put_s(k, s->milestone), " " MIDDOT " "), s->build);
	gfx_text(g, &font_dep_11, MARGIN, 55, k, JMC_TEXT);
}

static void phone_text(char *v, const struct ui_state *s)
{
	if (s->sec_err && s->link != BLE_LINK_SECURE) {
		put_s(v, s->sec_err);
		return;
	}
	switch (s->link) {
	case BLE_LINK_SECURE:
		put_s(v, "Linked " MIDDOT " secure");
		return;
	case BLE_LINK_CONNECTED:
		put_s(v, "Connecting");
		return;
	case BLE_LINK_ADVERTISING:
		put_s(v, s->bonds > 0 ? "Searching" : "Not paired");
		return;
	case BLE_LINK_ERROR: {
		/* Zephyr errors are negative errno values; show the number to report. */
		char *p = put_s(v, "Error ");

		if (s->ble_err < 0) {
			p = put_s(p, "-");
		}
		put_u(p, (uint32_t)(s->ble_err < 0 ? -s->ble_err : s->ble_err));
		return;
	}
	default:
		put_s(v, "Bluetooth off");
		return;
	}
}

static void time_text(char *v, const struct ui_state *s)
{
	switch (s->cts) {
	case BLE_CTS_DISCOVERING:
	case BLE_CTS_READING:
		put_s(v, "Asking iPhone");
		return;
	case BLE_CTS_NOT_FOUND:
		put_s(v, "No time service");
		return;
	case BLE_CTS_READ_FAILED:
		put_s(v, "Read failed");
		return;
	case BLE_CTS_BAD_VALUE:
		put_s(v, "Bad time value");
		return;
	default:
		break;
	}
	if (s->since_sync_s < 0) {
		put_s(v, "Not set");
	} else if (s->since_sync_s < 60) {
		put_s(v, "Synced just now");
	} else {
		int64_t t = s->since_sync_s;
		char *p = put_s(v, "Synced ");

		if (t < 3600) {
			p = put_s(put_u(p, (uint32_t)(t / 60)), " min");
		} else if (t < 48 * 3600) {
			p = put_s(put_u(p, (uint32_t)(t / 3600)), " h");
		} else {
			p = put_s(put_u(p, (uint32_t)(t / 86400)), " days");
		}
		put_s(p, " ago");
	}
}

static void batt_text(char *v, const struct ui_state *s)
{
	if (s->batt_mv >= 0) {
		char *p = put_u(v, (uint32_t)s->batt_mv / 1000);

		p = put_s(p, ".");
		p = put_02u(p, ((uint32_t)s->batt_mv % 1000) / 10);
		p = put_s(p, " V " MIDDOT " ");
		put_s(put_u(p, (uint32_t)s->batt_pct), "%");
	} else {
		put_s(v, "No reading");
	}
}

static void uptime_text(char *v, uint32_t t)
{
	char *p = put_u(v, t / 3600);

	p = put_s(p, ":");
	p = put_02u(p, (t / 60) % 60);
	p = put_s(p, ":");
	put_02u(p, t % 60);
}

static void draw_status(struct gfx *g, const struct ui_state *s)
{
	char v[32];

	page_title(g, s, "STATUS");
	phone_text(v, s);
	row(g, 74, "PHONE", JMC_MINT, v);
	time_text(v, s);
	row(g, 90, "TIME", JMC_YELLOW, v);
	batt_text(v, s);
	row(g, 106, "BATT", JMC_PURPLE, v);
	row(g, 122, "CHG", JMC_ORANGE, s->charging ? "Charging" : "Not charging");
	row(g, 138, "RESET", JMC_MINT, s->reset);
	if (s->bonds > 0) {
		put_s(put_u(v, (uint32_t)s->bonds), s->bonds == 1 ? " phone" : " phones");
	} else {
		put_s(v, "None");
	}
	row(g, 154, "BONDS", JMC_YELLOW, v);
	uptime_text(v, s->uptime_s);
	row(g, 170, "UP", JMC_PURPLE, v);
}

static void draw_system(struct gfx *g, const struct ui_state *s)
{
	page_title(g, s, "SYSTEM");
	row(g, 74, "32K", JMC_ORANGE, s->lfclk);
	row(g, 90, "POWER", JMC_MINT, s->power);
	row(g, 106, "WDT", JMC_YELLOW, s->wdt_running ? "Armed " MIDDOT " 5 s" : "Not running");
	row(g, 122, "TOUCH", JMC_PURPLE, s->touch);
	row(g, 138, "ACCEL", JMC_ORANGE, s->accel);
	row(g, 154, "FLASH", JMC_MINT, s->flash);
	row(g, 170, "STORE", JMC_YELLOW, s->store);
}

/* ---- pairing ----------------------------------------------------------------- */

static void put_03u(char *p, uint32_t n)
{
	p[0] = (char)('0' + (n / 100) % 10);
	p[1] = (char)('0' + (n / 10) % 10);
	p[2] = (char)('0' + n % 10);
	p[3] = 0;
}

/* "482 917": two groups of three, as iOS shows the code. */
static void passkey(struct gfx *g, uint32_t key)
{
	char a[4], b[4];
	int x;

	put_03u(a, (key / 1000) % 1000);
	put_03u(b, key % 1000);
	x = MARGIN + gfx_text(g, &font_anton_52, MARGIN, 145, a, JMC_YELLOW);
	gfx_text(g, &font_anton_52, x + 12, 145, b, JMC_YELLOW);
}

static void draw_pair(struct gfx *g, const struct ui_state *s)
{
	kicker(g, "PAIRING", JMC_TEXT);
	switch (s->pair) {
	case BLE_PAIR_CONFIRM:
		headline(g, "CONFIRM ON", JMC_TEXT, "IPHONE", JMC_MINT);
		passkey(g, s->passkey);
		footer(g, "[ PRESS IF IT MATCHES ]", JMC_TEXT);
		break;
	case BLE_PAIR_WAIT:
		headline(g, "CONFIRM ON", JMC_TEXT, "IPHONE", JMC_MINT);
		passkey(g, s->passkey);
		footer(g, "[ AWAITING HANDSHAKE ]", JMC_TEXT);
		break;
	case BLE_PAIR_DISPLAY:
		headline(g, "TYPE THIS ON", JMC_TEXT, "IPHONE", JMC_MINT);
		passkey(g, s->passkey);
		footer(g, "[ ENTER IT ON THE PHONE ]", JMC_TEXT);
		break;
	case BLE_PAIR_ASK:
		headline(g, "PAIR WITH", JMC_TEXT, "THIS PHONE?", JMC_MINT);
		gfx_text(g, &font_inter_13, MARGIN, 120, "No code to compare.", JMC_TEXT);
		gfx_text(g, &font_inter_13, MARGIN, 136, "Press only if you asked.", JMC_TEXT);
		footer(g, "[ PRESS TO PAIR ]", JMC_TEXT);
		break;
	case BLE_PAIR_DONE:
		headline(g, "PAIRED WITH", JMC_TEXT, "IPHONE", JMC_MINT);
		gfx_text(g, &font_inter_13, MARGIN, 120, "Bonded. It reconnects", JMC_TEXT);
		gfx_text(g, &font_inter_13, MARGIN, 136, "by itself from now on.", JMC_TEXT);
		footer(g, s->pair_msg ? s->pair_msg : "[ DONE ]", JMC_TEXT);
		break;
	default:
		headline(g, "NOT", JMC_TEXT, "PAIRED", JMC_ORANGE);
		gfx_text(g, &font_inter_13, MARGIN, 120, s->pair_msg ? s->pair_msg : "Failed",
			 JMC_TEXT);
		gfx_text(g, &font_inter_13, MARGIN, 136, "Try again on the iPhone.", JMC_TEXT);
		footer(g, "[ PRESS TO DISMISS ]", JMC_TEXT);
		break;
	}
}

/* ---- notifications ----------------------------------------------------------- */

static const struct {
	const char *tag;
	uint8_t c;
} cats[NOTE_CAT_COUNT] = {
	[NOTE_CAT_OTHER] = {"APP", JMC_TEXT},
	[NOTE_CAT_INCOMING_CALL] = {"CALL", JMC_ORANGE},
	[NOTE_CAT_MISSED_CALL] = {"CALL", JMC_ORANGE},
	[NOTE_CAT_VOICEMAIL] = {"VM", JMC_ORANGE},
	[NOTE_CAT_SOCIAL] = {"MSG", JMC_MINT},
	[NOTE_CAT_SCHEDULE] = {"CAL", JMC_YELLOW},
	[NOTE_CAT_EMAIL] = {"MAIL", JMC_PURPLE},
	[NOTE_CAT_NEWS] = {"NEWS", JMC_YELLOW},
	[NOTE_CAT_FITNESS] = {"FIT", JMC_MINT},
	[NOTE_CAT_FINANCE] = {"BANK", JMC_PURPLE},
	[NOTE_CAT_LOCATION] = {"MAP", JMC_MINT},
	[NOTE_CAT_ENTERTAINMENT] = {"FUN", JMC_PURPLE},
};

static const char *cat_tag(uint8_t c)
{
	return c < NOTE_CAT_COUNT ? cats[c].tag : "APP";
}

static uint8_t cat_color(uint8_t c)
{
	return c < NOTE_CAT_COUNT ? cats[c].c : JMC_TEXT;
}

/* Copy at most n - 1 bytes, upper-casing ASCII letters (Anton is set in capitals). */
static void upcase(char *dst, const char *src, size_t n)
{
	size_t i = 0;

	for (; src[i] && i + 1 < n; i++) {
		char c = src[i];

		dst[i] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
	}
	dst[i] = 0;
}

/* Drop the last character of a UTF-8 string (ASCII or the two-byte U+00B7). */
static void chop(char *s, size_t *len)
{
	if (*len && (unsigned char)s[*len - 1] >= 0x80) {
		while (*len && (unsigned char)s[*len - 1] >= 0x80) {
			(*len)--;
		}
	} else if (*len) {
		(*len)--;
	}
	s[*len] = 0;
}

/* Copy src into dst (n bytes), shortened with "..." if it's wider than max_w. */
static void fit(const struct font *f, const char *src, int max_w, char *dst, size_t n)
{
	size_t len;

	put_s(dst, "");
	for (len = 0; src[len] && len + 1 < n; len++) {
		dst[len] = src[len];
	}
	dst[len] = 0;
	if (gfx_text_width(f, dst) <= max_w) {
		return;
	}
	while (len) {
		chop(dst, &len);
		while (len && dst[len - 1] == ' ') {
			dst[--len] = 0;
		}
		if (len + 4 <= n) {
			put_s(dst + len, "...");
			if (gfx_text_width(f, dst) <= max_w) {
				return;
			}
			dst[len] = 0;
		}
	}
}

/*
 * Word-wrap text into at most max_lines lines max_w wide, baselines lh apart
 * from y. A word too long for a line is broken; text that doesn't fit ends
 * in "...". Returns the number of lines drawn.
 */
static int wrap(struct gfx *g, const struct font *f, int x, int y, int lh, int max_w,
		int max_lines, const char *text, uint8_t c)
{
	char line[NOTE_MSG_LEN + 4];
	int lines = 0;
	const char *p = text;

	while (*p == ' ') {
		p++;
	}
	while (*p && lines < max_lines) {
		size_t len = 0, last_fit = 0, brk = 0;
		const char *q = p;

		/* Take words while they fit. */
		while (*q && len + 1 < sizeof(line) - 4) {
			line[len++] = *q++;
			line[len] = 0;
			if (gfx_text_width(f, line) > max_w) {
				len--;
				line[len] = 0;
				q--;
				break;
			}
			last_fit = len;
			if (*q == ' ' || !*q) {
				brk = len;
			}
		}
		if (*q && brk) {
			/* Break after the last whole word. */
			len = brk;
			q = p + brk;
		} else {
			len = last_fit;
			/* Don't split U+00B7 across lines. */
			while (len && (unsigned char)p[len - 1] == 0xC2) {
				len--;
			}
			q = p + len;
		}
		if (!len) {
			break;
		}
		line[len] = 0;
		lines++;
		while (*q == ' ') {
			q++;
		}
		if (lines == max_lines && *q) {
			/* Out of lines: end this one with "...". */
			char buf[NOTE_MSG_LEN + 8];

			put_s(put_s(buf, line), "...");
			fit(f, buf, max_w, line, sizeof(line));
		}
		gfx_text(g, f, x, y, line, c);
		y += lh;
		p = q;
	}
	return lines;
}

/* "NOW", "5M", "2H", "3D" */
static void age_short(char *p, int64_t s)
{
	if (s < 0) {
		put_s(p, "");
	} else {
		age(p, s);
	}
}

static void card_kicker(struct gfx *g, const struct note *n, int64_t age_s)
{
	char k[48], a[8], app[NOTE_APP_LEN];
	int x = MARGIN + gfx_pill(g, &font_dep_11, MARGIN, KICKER_Y, cat_tag(n->cat),
				  cat_color(n->cat), 0) + 6;
	char *p;

	upcase(app, n->app[0] ? n->app : "iPhone", sizeof(app));
	p = put_s(k, app);
	age_short(a, age_s);
	if (a[0]) {
		put_s(put_s(p, " " MIDDOT " "), a);
	}
	{
		char shown[48];

		fit(&font_dep_11, k, GFX_W - MARGIN - x, shown, sizeof(shown));
		gfx_text(g, &font_dep_11, x, KICKER_Y, shown, JMC_TEXT);
	}
}

static void draw_card(struct gfx *g, const struct ui_state *s)
{
	const struct note *n = &s->card;
	char t[NOTE_TITLE_LEN], line[NOTE_TITLE_LEN + 4], pos[12];
	int y = 74, body_lines = 4;
	bool act = n->rule == RULE_ASK && n->has_neg;

	card_kicker(g, n, s->card_age_s);

	upcase(t, n->title[0] ? n->title : n->app, sizeof(t));
	fit(&font_anton_34, t, GFX_W - 2 * MARGIN, line, sizeof(line));
	gfx_text(g, &font_anton_34, MARGIN, HEAD1_Y, line, JMC_TEXT);

	if (n->sub[0]) {
		fit(&font_inter_13, n->sub, GFX_W - 2 * MARGIN, line, sizeof(line));
		gfx_text(g, &font_inter_13, MARGIN, y, line, JMC_YELLOW);
		y += 16;
		body_lines--;
	}
	wrap(g, &font_inter_13, MARGIN, y, 16, GFX_W - 2 * MARGIN, body_lines, n->msg, JMC_TEXT);

	/* "2/4": where this one sits in the inbox. */
	if (s->card_total > 0) {
		char *p = put_u(pos, (uint32_t)s->card_pos);

		put_u(put_s(p, "/"), (uint32_t)s->card_total);
		gfx_text_right(g, &font_dep_11, GFX_W - MARGIN, 166, pos, JMC_TEXT);
	}
	if (act) {
		char label[NOTE_LABEL_LEN], shown[NOTE_LABEL_LEN + 4];
		int w;

		upcase(label, n->neg[0] ? n->neg : "Clear", sizeof(label));
		fit(&font_anton_26, label, 70, shown, sizeof(shown));
		w = gfx_pill(g, &font_anton_26, MARGIN, 166, shown, JMC_ORANGE, 0);
		gfx_text(g, &font_dep_11, MARGIN + w + 6, 154, "PRESS 2X", JMC_TEXT);
		gfx_text(g, &font_dep_11, MARGIN + w + 6, 166,
			 s->card_pos < s->card_total ? "1X NEXT" : "1X CLOSE", JMC_TEXT);
	} else {
		footer(g, s->card_pos < s->card_total ? "[ PRESS: NEXT ]" : "[ PRESS: CLOSE ]",
		       JMC_TEXT);
	}
}

/* A solid block with a label in black Anton, centred. */
static void block(struct gfx *g, int x, int y, int w, int h, uint8_t bg, const char *label)
{
	char shown[NOTE_LABEL_LEN + 4];
	int tw;

	gfx_fill(g, x, y, w, h, bg);
	fit(&font_anton_26, label, w - 4, shown, sizeof(shown));
	tw = gfx_text_width(&font_anton_26, shown);
	gfx_text(g, &font_anton_26, x + (w - tw) / 2, y + (h + font_anton_26.cap) / 2, shown,
		 JMC_BG);
}

static void draw_call(struct gfx *g, const struct ui_state *s)
{
	const struct note *n = &s->card;
	char name[NOTE_TITLE_LEN], shown[NOTE_TITLE_LEN + 4], line[48], label[NOTE_LABEL_LEN];
	char *p;

	gfx_text(g, &font_dep_11, MARGIN, KICKER_Y, "INCOMING CALL", JMC_MINT);

	upcase(name, n->title[0] ? n->title : "Unknown", sizeof(name));
	if (gfx_text_width(&font_anton_52, name) <= GFX_W - 2 * MARGIN) {
		gfx_text(g, &font_anton_52, MARGIN, 92, name, JMC_TEXT);
	} else {
		fit(&font_anton_34, name, GFX_W - 2 * MARGIN, shown, sizeof(shown));
		gfx_text(g, &font_anton_34, MARGIN, 82, shown, JMC_TEXT);
	}

	/* "MOBILE · 0:04" */
	upcase(name, n->sub[0] ? n->sub : n->app, sizeof(name));
	p = put_s(line, name);
	p = put_s(p, name[0] ? " " MIDDOT " " : "");
	p = put_u(p, s->ring_s / 60);
	p = put_s(p, ":");
	put_02u(p, s->ring_s % 60);
	fit(&font_dep_11, line, GFX_W - 2 * MARGIN, shown, sizeof(shown));
	gfx_text(g, &font_dep_11, MARGIN, 116, shown, JMC_TEXT);

	/* DECLINE (press twice) and ANSWER (press once), as in the mockup. */
	if (n->has_neg) {
		upcase(label, n->neg[0] ? n->neg : "Decline", sizeof(label));
		gfx_text(g, &font_dep_11, MARGIN, 132, "PRESS 2X", JMC_TEXT);
		block(g, MARGIN, 138, 81, 34, JMC_ORANGE, label);
	}
	if (n->has_pos) {
		upcase(label, n->pos[0] ? n->pos : "Answer", sizeof(label));
		gfx_text(g, &font_dep_11, 89, 132, "PRESS 1X", JMC_TEXT);
		block(g, 89, 138, 81, 34, JMC_MINT, label);
	}
}

static void inbox_subtitle(char *v, const struct ui_state *s)
{
	switch (s->ancs) {
	case ANCS_OFF:
		put_s(v, s->inbox_count ? "IPHONE AWAY " MIDDOT " OLD LIST" : "IPHONE NOT LINKED");
		return;
	case ANCS_LOOKING:
		put_s(v, "ASKING THE IPHONE");
		return;
	case ANCS_MISSING:
		put_s(v, "NO NOTIFICATIONS ON IPHONE");
		return;
	case ANCS_FAILED:
		put_s(v, "NOTIFICATIONS FAILED");
		return;
	default:
		break;
	}
	if (!s->inbox_count) {
		put_s(v, "ALL CLEAR");
		return;
	}
	{
		char *p = put_s(put_u(v, (uint32_t)s->unread), " NEW");

		if (s->last_min_of_day >= 0) {
			unsigned int h = (unsigned int)s->last_min_of_day / 60;

			if (!s->clock_24h) {
				h %= 12;
				if (h == 0) {
					h = 12;
				}
			}
			p = put_s(p, " " MIDDOT " LAST ");
			p = s->clock_24h ? put_02u(p, h) : put_u(p, h);
			p = put_s(p, ":");
			put_02u(p, (uint32_t)s->last_min_of_day % 60);
		}
	}
}

static void draw_inbox(struct gfx *g, const struct ui_state *s)
{
	char v[48];

	gfx_text(g, &font_anton_34, MARGIN, 37, "INBOX", JMC_ORANGE);
	inbox_subtitle(v, s);
	gfx_text(g, &font_dep_11, MARGIN, 55, v, JMC_TEXT);

	for (int i = 0; i < s->nrows && i < UI_INBOX_ROWS; i++) {
		const struct note *n = &s->rows[i];
		char text[NOTE_TITLE_LEN + NOTE_MSG_LEN + 4], shown[64];
		int y = 80 + i * 22, x;
		char *p;

		x = MARGIN + gfx_pill(g, &font_dep_11, MARGIN, y, cat_tag(n->cat), cat_color(n->cat),
				      34) + 6;
		p = put_s(text, n->title[0] ? n->title : n->app);
		if (n->msg[0]) {
			put_s(put_s(p, " " MIDDOT " "), n->msg);
		}
		fit(&font_inter_13, text, GFX_W - MARGIN - x, shown, sizeof(shown));
		gfx_text(g, &font_inter_13, x, y + 1, shown, n->unread ? JMC_TEXT : JMC_MINT);
	}
	if (s->inbox_count) {
		footer(g, "[ PRESS 2X TO READ ]", JMC_TEXT);
		if (s->inbox_count > s->nrows) {
			put_s(put_u(put_s(v, "+"), (uint32_t)(s->inbox_count - s->nrows)), "");
			gfx_text_right(g, &font_dep_11, GFX_W - MARGIN, FOOT_Y, v, JMC_TEXT);
		}
	}
}

/* ---- button hold, reboot, power off ------------------------------------------ */

static void draw_hold(struct gfx *g, const struct ui_state *s)
{
	char n[4];

	kicker(g, "BUTTON HELD", JMC_TEXT);
	headline(g, "RELEASE TO", JMC_TEXT, "TURN OFF", JMC_ORANGE);
	put_u(n, s->hold_left_s > 0 ? (uint32_t)s->hold_left_s : 0);
	gfx_text(g, &font_anton_80, 4, BIG2_Y, n, JMC_YELLOW);
	gfx_text(g, &font_dep_11, 62, BIG2_Y - 14, "KEEP HOLDING", JMC_TEXT);
	gfx_text(g, &font_dep_11, 62, BIG2_Y - 1, "TO REBOOT", JMC_TEXT);
}

static void draw_reboot(struct gfx *g, const struct ui_state *s)
{
	(void)s;
	kicker(g, "BUTTON HELD", JMC_TEXT);
	gfx_text(g, &font_anton_34, MARGIN, HEAD1_Y, "REBOOTING", JMC_ORANGE);
	gfx_text(g, &font_dep_11, MARGIN, 120, "FOR UPDATE MODE:", JMC_YELLOW);
	gfx_text(g, &font_dep_11, MARGIN, 135, "KEEP HOLDING, THEN", JMC_TEXT);
	gfx_text(g, &font_dep_11, MARGIN, 150, "RELEASE AT THE BAR", JMC_TEXT);
}

static void draw_off(struct gfx *g, const struct ui_state *s)
{
	(void)s;
	kicker(g, "POWER", JMC_TEXT);
	headline(g, "TURNING", JMC_TEXT, "OFF", JMC_ORANGE);
	gfx_text(g, &font_dep_11, MARGIN, 135, "TO TURN ON: HOLD THE", JMC_TEXT);
	gfx_text(g, &font_dep_11, MARGIN, 150, "BUTTON UNTIL THE BAR", JMC_TEXT);
	gfx_text(g, &font_dep_11, MARGIN, 165, "FILLS, THEN RELEASE", JMC_TEXT);
}

void ui_draw(struct gfx *g, const struct ui_state *s)
{
	gfx_clear(g, JMC_BG);
	switch (s->screen) {
	case UI_SPLASH:
		draw_splash(g, s);
		break;
	case UI_FACE:
		draw_face(g, s);
		break;
	case UI_STATUS:
		draw_status(g, s);
		break;
	case UI_SYSTEM:
		draw_system(g, s);
		break;
	case UI_PAIR:
		draw_pair(g, s);
		break;
	case UI_INBOX:
		draw_inbox(g, s);
		break;
	case UI_CARD:
		draw_card(g, s);
		break;
	case UI_CALL:
		draw_call(g, s);
		break;
	case UI_HOLD:
		draw_hold(g, s);
		break;
	case UI_REBOOT:
		draw_reboot(g, s);
		break;
	case UI_OFF:
		draw_off(g, s);
		break;
	}
}
