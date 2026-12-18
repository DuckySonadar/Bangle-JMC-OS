/*
 * The inbox: iPhone notifications as JMC OS keeps them, newest first.
 * Pure C with no Zephyr dependencies (ancs.c does the locking), so the same
 * code runs in host tests.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define INBOX_MAX 8

#define NOTE_APP_ID_LEN 32 /* bundle identifier, e.g. "com.apple.MobileSMS" */
#define NOTE_APP_LEN 20    /* display name, e.g. "Messages" */
#define NOTE_TITLE_LEN 32
#define NOTE_SUB_LEN 32
#define NOTE_MSG_LEN 128
#define NOTE_LABEL_LEN 16

/* ANCS CategoryID values (Apple's ANCS specification, table 3-3). */
enum note_cat {
	NOTE_CAT_OTHER = 0,
	NOTE_CAT_INCOMING_CALL = 1,
	NOTE_CAT_MISSED_CALL = 2,
	NOTE_CAT_VOICEMAIL = 3,
	NOTE_CAT_SOCIAL = 4,
	NOTE_CAT_SCHEDULE = 5,
	NOTE_CAT_EMAIL = 6,
	NOTE_CAT_NEWS = 7,
	NOTE_CAT_FITNESS = 8,
	NOTE_CAT_FINANCE = 9,
	NOTE_CAT_LOCATION = 10,
	NOTE_CAT_ENTERTAINMENT = 11,
	NOTE_CAT_COUNT
};

/* What happens when a notification arrives; see rules.c. */
enum rule {
	RULE_ASK,     /* pop up with a buzz, and offer the iPhone's actions */
	RULE_SHOW,    /* pop up with a buzz; no actions, a press closes it */
	RULE_QUIET,   /* into the inbox only: no pop-up, no buzz */
	RULE_DECLINE, /* send the iPhone's negative action at once (decline, clear) */
};

struct note {
	uint32_t uid;     /* ANCS NotificationUID */
	uint8_t cat;      /* enum note_cat */
	uint8_t rule;     /* enum rule, decided when it arrived */
	bool unread;
	bool has_pos;     /* the iPhone offers a positive action (answer, accept) */
	bool has_neg;     /* ... and a negative one (decline, clear) */
	int64_t when_s;   /* local time it was posted, seconds since 2000; -1 unknown */
	uint32_t got_ms;  /* uptime when it arrived */
	char app_id[NOTE_APP_ID_LEN];
	char app[NOTE_APP_LEN];
	char title[NOTE_TITLE_LEN];
	char sub[NOTE_SUB_LEN];
	char msg[NOTE_MSG_LEN];
	char pos[NOTE_LABEL_LEN]; /* positive action label, e.g. "Answer" */
	char neg[NOTE_LABEL_LEN]; /* negative action label, e.g. "Clear" */
};

struct inbox {
	struct note n[INBOX_MAX]; /* n[0] is the newest */
	int count;
};

void inbox_clear(struct inbox *b);

/* Add a note, or replace the one with the same uid. The oldest falls off a full inbox. */
void inbox_put(struct inbox *b, const struct note *n);

/* Remove by uid; false if it wasn't there. */
bool inbox_remove(struct inbox *b, uint32_t uid);

/* Index of the note with this uid, or -1. */
int inbox_find(const struct inbox *b, uint32_t uid);

int inbox_unread(const struct inbox *b);

/*
 * Copy UTF-8 text from the iPhone into dst as the characters the watch's
 * fonts have: printable ASCII and U+00B7. Curly quotes, dashes, ellipses,
 * bullets and accented Latin letters are folded to ASCII; line breaks become
 * spaces; anything else (emoji, direction marks) is dropped. src need not be
 * NUL-terminated; a sequence cut off at the end is dropped.
 */
void text_from_utf8(char *dst, size_t dst_len, const uint8_t *src, size_t src_len);

/* A display name for a bundle identifier: a known app's name, else its last part. */
void app_display_name(const char *app_id, char *out, size_t out_len);

/*
 * Parse ANCS's date attribute, "yyyyMMdd'T'HHmmSS" in local time, into
 * seconds since 2000. Returns -1 if it doesn't parse.
 */
int64_t ancs_date_to_secs(const char *s);
