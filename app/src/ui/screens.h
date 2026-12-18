/* The JMC OS screens. Pure drawing code: state in, pixels out. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "caltime.h"
#include "gfx.h"
#include "inbox.h"

enum ui_screen {
	UI_SPLASH,
	UI_FACE,
	UI_STATUS,
	UI_SYSTEM,
	UI_PAIR,
	UI_INBOX, /* the inbox list, a page after the face */
	UI_CARD,  /* one notification */
	UI_CALL,  /* an incoming call */
	UI_HOLD,
	UI_REBOOT,
	UI_OFF,
};

/* Bluetooth states the screens show (ble.c fills them in). */
enum ble_link {
	BLE_LINK_OFF,
	BLE_LINK_ERROR,
	BLE_LINK_ADVERTISING,
	BLE_LINK_CONNECTED, /* connected, not encrypted yet */
	BLE_LINK_SECURE,    /* encrypted with a bonded or freshly paired phone */
};

enum ble_cts {
	BLE_CTS_IDLE,
	BLE_CTS_DISCOVERING,
	BLE_CTS_READING,
	BLE_CTS_SYNCED,
	BLE_CTS_NOT_FOUND,
	BLE_CTS_READ_FAILED,
	BLE_CTS_BAD_VALUE,
};

enum ble_pair {
	BLE_PAIR_NONE,
	BLE_PAIR_CONFIRM, /* numeric comparison: press if the codes match */
	BLE_PAIR_DISPLAY, /* passkey entry: type this code on the phone */
	BLE_PAIR_ASK,     /* Just Works: press to allow */
	BLE_PAIR_WAIT,    /* answered, waiting for the phone */
	BLE_PAIR_DONE,
	BLE_PAIR_FAILED,
};

/* Notifications from the iPhone (ancs.c fills it in). */
enum ancs_state {
	ANCS_OFF,     /* no encrypted link */
	ANCS_LOOKING, /* discovering the service on the iPhone */
	ANCS_ON,
	ANCS_MISSING, /* the iPhone doesn't offer it */
	ANCS_FAILED,
};

#define UI_INBOX_ROWS 4

struct ui_state {
	enum ui_screen screen;
	const char *build;       /* git describe of the firmware */
	const char *milestone;   /* "M1" */

	bool time_set;
	struct caltime now;      /* local time, valid if time_set */
	bool clock_24h;
	int64_t since_sync_s;    /* -1 if never synced */

	int batt_pct;            /* -1 if unknown */
	int batt_mv;             /* -1 if unknown */
	bool charging;

	enum ble_link link;
	enum ble_cts cts;
	int bonds;
	const char *sec_err;     /* encryption failure on this connection, or NULL */
	int ble_err;             /* Bluetooth start or advertising error, 0 if none */

	enum ble_pair pair;
	uint32_t passkey;
	const char *pair_msg;

	uint32_t uptime_s;
	const char *reset;       /* why the last restart happened */
	const char *lfclk;       /* 32 kHz clock source */
	const char *touch;       /* touch controller */
	const char *accel;       /* accelerometer */
	const char *flash;       /* external SPI flash */
	const char *power;       /* DC/DC or LDO */
	const char *store;       /* settings store in the storage partition */
	bool wdt_running;

	int hold_left_s;         /* UI_HOLD: seconds until the reboot */

	/* Notifications */
	enum ancs_state ancs;
	int unread;              /* face and inbox */
	int inbox_count;
	int last_min_of_day;     /* inbox: local time of the newest arrival, -1 if unknown */
	struct note rows[UI_INBOX_ROWS]; /* UI_INBOX: newest first */
	int nrows;
	struct note card;        /* UI_CARD and UI_CALL */
	int64_t card_age_s;      /* -1 if unknown */
	int card_pos;            /* UI_CARD: 1-based position in the inbox ... */
	int card_total;          /* ... of this many */
	uint32_t ring_s;         /* UI_CALL: seconds since it started ringing */
};

void ui_draw(struct gfx *g, const struct ui_state *s);
