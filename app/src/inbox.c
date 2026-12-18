/* The inbox and the text clean-up for notifications. Pure C; see inbox.h. */
#include "inbox.h"

#include <string.h>

#include "caltime.h"

void inbox_clear(struct inbox *b)
{
	b->count = 0;
}

int inbox_find(const struct inbox *b, uint32_t uid)
{
	for (int i = 0; i < b->count; i++) {
		if (b->n[i].uid == uid) {
			return i;
		}
	}
	return -1;
}

static void drop_at(struct inbox *b, int i)
{
	memmove(&b->n[i], &b->n[i + 1], (size_t)(b->count - i - 1) * sizeof(b->n[0]));
	b->count--;
}

void inbox_put(struct inbox *b, const struct note *n)
{
	int i = inbox_find(b, n->uid);

	if (i >= 0) {
		/* Modified: update in place, and don't make a read note unread again. */
		bool unread = b->n[i].unread;

		b->n[i] = *n;
		b->n[i].unread = unread && n->unread;
		return;
	}
	if (b->count == INBOX_MAX) {
		b->count--;
	}
	memmove(&b->n[1], &b->n[0], (size_t)b->count * sizeof(b->n[0]));
	b->n[0] = *n;
	b->count++;
}

bool inbox_remove(struct inbox *b, uint32_t uid)
{
	int i = inbox_find(b, uid);

	if (i < 0) {
		return false;
	}
	drop_at(b, i);
	return true;
}

int inbox_unread(const struct inbox *b)
{
	int n = 0;

	for (int i = 0; i < b->count; i++) {
		n += b->n[i].unread;
	}
	return n;
}

/* ---- text -------------------------------------------------------------------- */

/* U+00C0-U+00FF folded to ASCII; 0 drops the character. */
static const char latin1[64] = {
	'A', 'A', 'A', 'A', 'A', 'A', 'A', 'C', 'E', 'E', 'E', 'E', 'I', 'I', 'I', 'I', /* C0 */
	'D', 'N', 'O', 'O', 'O', 'O', 'O', 'x', 'O', 'U', 'U', 'U', 'U', 'Y', 0,   's', /* D0 */
	'a', 'a', 'a', 'a', 'a', 'a', 'a', 'c', 'e', 'e', 'e', 'e', 'i', 'i', 'i', 'i', /* E0 */
	'd', 'n', 'o', 'o', 'o', 'o', 'o', '/', 'o', 'u', 'u', 'u', 'u', 'y', 0,   'y', /* F0 */
};

/*
 * What a code point above U+007F (other than U+00C0-U+00FF, see latin1)
 * becomes: a short ASCII string, or NULL to drop it.
 */
static const char *fold(uint32_t c)
{
	switch (c) {
	case 0x00A0: /* no-break space */
	case 0x2002: case 0x2003: case 0x2009: case 0x202F:
		return " ";
	case 0x00B7: case 0x2022: case 0x2027: /* middle dot, bullets */
		return "\xc2\xb7";
	case 0x2018: case 0x2019: case 0x201A: case 0x201B: case 0x2032: case 0x00B4:
		return "'";
	case 0x201C: case 0x201D: case 0x201E: case 0x2033:
		return "\"";
	case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2212:
		return "-";
	case 0x2026:
		return "...";
	case 0x00AB:
		return "<<";
	case 0x00BB:
		return ">>";
	case 0x2192:
		return "->";
	default:
		return NULL; /* emoji, direction marks (U+202A..U+202E), joiners, ... */
	}
}

void text_from_utf8(char *dst, size_t dst_len, const uint8_t *src, size_t src_len)
{
	size_t o = 0, i = 0;
	bool space = true; /* drop leading spaces and runs of them */

	if (!dst_len) {
		return;
	}
	while (i < src_len && src[i]) {
		uint32_t c = src[i];
		size_t n = 1;
		const char *rep;
		char ascii[2];

		if (c >= 0xF0) {
			n = 4;
		} else if (c >= 0xE0) {
			n = 3;
		} else if (c >= 0xC0) {
			n = 2;
		} else if (c >= 0x80) {
			i++; /* a stray continuation byte */
			continue;
		}
		if (i + n > src_len) {
			break; /* cut off mid-character */
		}
		if (n > 1) {
			c &= 0x3F >> (n - 1);
			for (size_t k = 1; k < n; k++) {
				c = (c << 6) | (src[i + k] & 0x3F);
			}
		}
		i += n;

		if (c == '\n' || c == '\r' || c == '\t' || c == 0x2028 || c == 0x2029) {
			c = ' ';
		}
		if (c < 0x20 || c == 0x7F) {
			continue;
		}
		if (c < 0x7F || (c >= 0xC0 && c <= 0xFF)) {
			ascii[0] = c < 0x7F ? (char)c : latin1[c - 0xC0];
			ascii[1] = 0;
			if (!ascii[0]) {
				continue;
			}
			rep = ascii;
		} else {
			rep = fold(c);
			if (!rep) {
				continue;
			}
		}
		if (rep[0] == ' ' && rep[1] == 0) {
			if (space) {
				continue;
			}
			space = true;
		} else {
			space = false;
		}
		size_t len = strlen(rep);

		if (o + len >= dst_len) {
			break;
		}
		memcpy(dst + o, rep, len);
		o += len;
	}
	while (o && dst[o - 1] == ' ') {
		o--;
	}
	dst[o] = 0;
}

/* ---- apps -------------------------------------------------------------------- */

static const struct {
	const char *id;
	const char *name;
} apps[] = {
	{"com.apple.MobileSMS", "Messages"},
	{"com.apple.mobilephone", "Phone"},
	{"com.apple.mobilemail", "Mail"},
	{"com.apple.mobilecal", "Calendar"},
	{"com.apple.reminders", "Reminders"},
	{"com.apple.facetime", "FaceTime"},
	{"com.apple.Passbook", "Wallet"},
	{"com.apple.Health", "Health"},
	{"com.apple.findmy", "Find My"},
	{"com.apple.Home", "Home"},
	{"com.apple.mobiletimer", "Clock"},
	{"com.apple.shortcuts", "Shortcuts"},
	{"net.whatsapp.WhatsApp", "WhatsApp"},
	{"com.facebook.Messenger", "Messenger"},
	{"ph.telegra.Telegraph", "Telegram"},
	{"org.whispersystems.signal", "Signal"},
	{"com.hammerandchisel.discord", "Discord"},
	{"com.tinyspeck.chatlyio", "Slack"},
	{"com.google.Gmail", "Gmail"},
	{"com.burbn.instagram", "Instagram"},
};

void app_display_name(const char *app_id, char *out, size_t out_len)
{
	const char *last;
	size_t o = 0;

	if (!out_len) {
		return;
	}
	for (size_t i = 0; i < sizeof(apps) / sizeof(apps[0]); i++) {
		if (strcmp(app_id, apps[i].id) == 0) {
			strncpy(out, apps[i].name, out_len - 1);
			out[out_len - 1] = 0;
			return;
		}
	}
	/* "com.example.PrintMonitor" -> "PrintMonitor" */
	last = strrchr(app_id, '.');
	last = last ? last + 1 : app_id;
	for (; *last && o + 1 < out_len; last++) {
		char c = *last;

		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
			out[o++] = c;
		}
	}
	out[o] = 0;
	if (!o) {
		strncpy(out, "App", out_len - 1);
		out[out_len - 1] = 0;
	}
}

/* ---- dates ------------------------------------------------------------------- */

static int digits(const char *s, int n)
{
	int v = 0;

	for (int i = 0; i < n; i++) {
		if (s[i] < '0' || s[i] > '9') {
			return -1;
		}
		v = v * 10 + (s[i] - '0');
	}
	return v;
}

int64_t ancs_date_to_secs(const char *s)
{
	struct caltime t;
	int y, mo, d, h, mi, se;

	if (strlen(s) < 15 || s[8] != 'T') {
		return -1;
	}
	y = digits(s, 4);
	mo = digits(s + 4, 2);
	d = digits(s + 6, 2);
	h = digits(s + 9, 2);
	mi = digits(s + 11, 2);
	se = digits(s + 13, 2);
	if (y < 0 || mo < 0 || d < 0 || h < 0 || mi < 0 || se < 0) {
		return -1;
	}
	t.year = (uint16_t)y;
	t.month = (uint8_t)mo;
	t.day = (uint8_t)d;
	t.hour = (uint8_t)h;
	t.min = (uint8_t)mi;
	t.sec = (uint8_t)se;
	t.wday = 0;
	if (!cal_valid(&t)) {
		return -1;
	}
	return cal_to_secs(&t);
}
