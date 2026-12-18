/*
 * Bluetooth LE: be findable by the iPhone, pair with a check on the watch,
 * keep the bond in flash, and take the time from the iPhone.
 *
 *  - Advertising solicits the Current Time Service by its 16-bit UUID, 0x1805.
 *    That is what lists the watch under iOS Settings > Bluetooth. M1 first
 *    solicited only the 128-bit ANCS UUID, as Nordic's ANCS sample does, and
 *    iOS did not list it. Espruino made the same switch in 2022 (commit
 *    74493abb: soliciting 0x1805 "is enough to cause the device to show up in
 *    a scan on iOS's Bluetooth settings page", checked on iOS 13.7 and 15.1.1).
 *    The ANCS solicitation stays, in the scan response. The name goes in the
 *    advertising packet itself, as Espruino's does.
 *    ANCS itself (notifications) is milestone 2.
 *  - Intervals follow Apple's accessory guidance (Technical Q&A QA1931): 20 ms
 *    for the first 30 s, then one of Apple's listed slower intervals, 1022.5 ms.
 *  - Pairing is LE Secure Connections only, with MITM protection: the iPhone
 *    and the watch both show a six-digit code and the wearer presses the
 *    button if they match. Nothing bonds without that press.
 *  - Once the link is encrypted, the iPhone's Current Time Service (CTS) is
 *    read, subscribed to for changes, and re-read hourly. CTS gives local time.
 */
#include "ble.h"

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci_types.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/sys/atomic.h>

#include <bluetooth/gatt_dm.h>
#include <bluetooth/services/cts_client.h>

#include "ancs.h"
#include "clock.h"

/* 7905F431-B5CE-4E99-A40F-4B1E122D00D0, from Apple's ANCS specification. */
#define ANCS_UUID_VAL BT_UUID_128_ENCODE(0x7905f431, 0xb5ce, 0x4e99, 0xa40f, 0x4b1e122d00d0)

#define ADV_FAST_INT 32   /* 20 ms in 0.625 ms units */
#define ADV_SLOW_INT 1636 /* 1022.5 ms */
#define ADV_FAST_MS 30000
#define CTS_REFRESH_MS (60 * 60 * 1000)
#define DISCONNECT_WAIT_MS 500

/* 3 + 4 + 4 + (2 + name) bytes: 19 for "JMC OS", within the 31-byte limit. */
static const struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	BT_DATA_BYTES(BT_DATA_SOLICIT16, BT_UUID_16_ENCODE(BT_UUID_CTS_VAL)),
	BT_DATA_BYTES(BT_DATA_GAP_APPEARANCE, (CONFIG_BT_DEVICE_APPEARANCE & 0xff),
		      (CONFIG_BT_DEVICE_APPEARANCE >> 8)),
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};
BUILD_ASSERT(3 + 4 + 4 + 2 + sizeof(CONFIG_BT_DEVICE_NAME) - 1 <= 31,
	     "advertising packet too long: shorten CONFIG_BT_DEVICE_NAME");

static const struct bt_data sd[] = {
	BT_DATA_BYTES(BT_DATA_SOLICIT128, ANCS_UUID_VAL),
};

static struct k_sem *ui_wake;
static struct k_spinlock lock;
static struct ble_status st;     /* guarded by lock */
static struct bt_conn *conn;     /* the connection, with a reference held */
static struct bt_conn *pair_conn; /* connection waiting for the wearer's answer */
static bool discovery_started;
static bool adv_fast = true;
static bool shutting_down;
/*
 * Set when a real connection ends, so recycled() knows the freed object was
 * a link. Stopping connectable advertising frees Zephyr's placeholder object
 * too and fires recycled(), which must not restart advertising: adv_start()
 * stops advertising itself, so that would loop forever on the system work
 * queue (seen on hardware: from the 30 s fast-to-slow switch on, the main
 * loop never ran again and the hang check restarted the watch at 66 s).
 */
static atomic_t link_ended;

static struct bt_cts_client cts;
static struct k_work adv_work;
static struct k_work_delayable adv_slow_work;
static struct k_work_delayable cts_refresh_work;
static K_SEM_DEFINE(disconnected_sem, 0, 1);

/* Run statements under the status lock. Variadic so commas in them are safe. */
#define LOCKED(...)                                                                               \
	do {                                                                                       \
		k_spinlock_key_t _k = k_spin_lock(&lock);                                           \
		__VA_ARGS__;                                                                       \
		k_spin_unlock(&lock, _k);                                                           \
	} while (0)

static void wake(void)
{
	if (ui_wake) {
		k_sem_give(ui_wake);
	}
}

static const char *security_err_text(enum bt_security_err err)
{
	switch (err) {
	case BT_SECURITY_ERR_AUTH_FAIL:
		return "Codes rejected";
	case BT_SECURITY_ERR_PIN_OR_KEY_MISSING:
		/* The phone holds a bond we do not (often Espruino's, same address). */
		return "Forget on iPhone";
	case BT_SECURITY_ERR_AUTH_REQUIREMENT:
		return "Security too low";
	case BT_SECURITY_ERR_PAIR_NOT_SUPPORTED:
		return "Not supported";
	case BT_SECURITY_ERR_PAIR_NOT_ALLOWED:
		return "Not allowed";
	case BT_SECURITY_ERR_KEY_REJECTED:
		return "Key rejected";
	default:
		return "Failed";
	}
}

/* ---- time ------------------------------------------------------------------ */

static void apply_time(const struct bt_cts_current_time *ct)
{
	const struct bt_cts_exact_time_256 *e = &ct->exact_time_256;
	struct caltime t = {
		.year = e->year,
		.month = e->month,
		.day = e->day,
		.hour = e->hours,
		.min = e->minutes,
		.sec = e->seconds,
	};

	if (cal_valid(&t)) {
		clock_set_local(&t, e->fractions256);
		LOCKED(st.cts = BLE_CTS_SYNCED);
	} else {
		LOCKED(st.cts = BLE_CTS_BAD_VALUE);
	}
	wake();
}

static void cts_notified(struct bt_cts_client *c, struct bt_cts_current_time *ct)
{
	ARG_UNUSED(c);
	apply_time(ct);
}

static void cts_read_done(struct bt_cts_client *c, struct bt_cts_current_time *ct, int err)
{
	if (err) {
		LOCKED(st.cts = BLE_CTS_READ_FAILED);
		wake();
		return;
	}
	apply_time(ct);
	/* Subscribe after the first read; later reads get -EALREADY, which is fine. */
	(void)bt_cts_subscribe_current_time(c, cts_notified);
}

static void cts_refresh(struct k_work *w)
{
	bool ok;

	ARG_UNUSED(w);
	LOCKED(ok = conn != NULL && cts.conn == conn);
	if (ok) {
		(void)bt_cts_read_current_time(&cts, cts_read_done);
		k_work_schedule(&cts_refresh_work, K_MSEC(CTS_REFRESH_MS));
	}
}

static void discovery_completed(struct bt_gatt_dm *dm, void *ctx)
{
	int err = bt_cts_handles_assign(dm, &cts);
	struct bt_conn *c = bt_gatt_dm_conn_get(dm);

	ARG_UNUSED(ctx);
	bt_gatt_dm_data_release(dm);
	/* Discovery is one at a time: notifications next, whatever CTS found. */
	ancs_start(c);
	if (err) {
		LOCKED(st.cts = BLE_CTS_NOT_FOUND);
		wake();
		return;
	}
	LOCKED(st.cts = BLE_CTS_READING);
	if (bt_cts_read_current_time(&cts, cts_read_done)) {
		LOCKED(st.cts = BLE_CTS_READ_FAILED);
	}
	k_work_schedule(&cts_refresh_work, K_MSEC(CTS_REFRESH_MS));
	wake();
}

static void discovery_not_found(struct bt_conn *c, void *ctx)
{
	ARG_UNUSED(ctx);
	ancs_start(c);
	LOCKED(st.cts = BLE_CTS_NOT_FOUND);
	wake();
}

static void discovery_error(struct bt_conn *c, int err, void *ctx)
{
	ARG_UNUSED(err);
	ARG_UNUSED(ctx);
	ancs_start(c);
	LOCKED(st.cts = BLE_CTS_READ_FAILED);
	wake();
}

static const struct bt_gatt_dm_cb discovery_cb = {
	.completed = discovery_completed,
	.service_not_found = discovery_not_found,
	.error_found = discovery_error,
};

/* ---- advertising ------------------------------------------------------------ */

static void adv_start(struct k_work *w)
{
	uint16_t iv = adv_fast ? ADV_FAST_INT : ADV_SLOW_INT;
	struct bt_le_adv_param p = BT_LE_ADV_PARAM_INIT(BT_LE_ADV_OPT_CONN, iv, iv, NULL);
	bool busy;
	int err;

	ARG_UNUSED(w);
	LOCKED(busy = shutting_down || conn != NULL);
	if (busy) {
		return;
	}
	(void)bt_le_adv_stop();
	err = bt_le_adv_start(&p, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
	LOCKED(st.link = err ? BLE_LINK_ERROR : BLE_LINK_ADVERTISING; st.err = err);
	if (!err && adv_fast) {
		k_work_schedule(&adv_slow_work, K_MSEC(ADV_FAST_MS));
	}
	wake();
}

static void adv_go_slow(struct k_work *w)
{
	ARG_UNUSED(w);
	adv_fast = false;
	k_work_submit(&adv_work);
}

/* ---- connections ------------------------------------------------------------ */

static void connected(struct bt_conn *c, uint8_t err)
{
	if (err) {
		adv_fast = true;
		k_work_submit(&adv_work);
		return;
	}
	k_work_cancel_delayable(&adv_slow_work);
	LOCKED(conn = bt_conn_ref(c); st.link = BLE_LINK_CONNECTED; st.cts = BLE_CTS_IDLE;
	       st.sec_err = NULL; discovery_started = false);
	/*
	 * Ask for authenticated LE Secure Connections (level 4). A bonded iPhone
	 * simply re-encrypts; a new one starts pairing.
	 */
	if (bt_conn_set_security(c, BT_SECURITY_L4)) {
		(void)bt_conn_set_security(c, BT_SECURITY_L2);
	}
	wake();
}

static void disconnected(struct bt_conn *c, uint8_t reason)
{
	struct bt_conn *drop = NULL, *drop_pair = NULL;

	ARG_UNUSED(reason);
	/* Before any unref below, in case ours is the last and frees it. */
	atomic_set(&link_ended, 1);
	k_work_cancel_delayable(&cts_refresh_work);
	ancs_stop(c);
	LOCKED({
		if (c == conn) {
			drop = conn;
			conn = NULL;
		}
		if (c == pair_conn) {
			drop_pair = pair_conn;
			pair_conn = NULL;
			if (st.pair != BLE_PAIR_DONE) {
				st.pair = BLE_PAIR_FAILED;
				st.pair_msg = "Disconnected";
				st.pair_seq++;
			}
		}
		st.link = shutting_down ? BLE_LINK_OFF : BLE_LINK_ADVERTISING;
		st.cts = BLE_CTS_IDLE;
	});
	if (drop) {
		bt_conn_unref(drop);
	}
	if (drop_pair) {
		bt_conn_unref(drop_pair);
	}
	k_sem_give(&disconnected_sem);
	wake();
}

static void recycled(void)
{
	/*
	 * A connection object is free again. Only after a link ended: advertise
	 * (fast) for the next one. Otherwise it was the advertising placeholder,
	 * freed by our own bt_le_adv_stop(); see link_ended.
	 */
	if (!atomic_cas(&link_ended, 1, 0)) {
		return;
	}
	adv_fast = true;
	k_work_submit(&adv_work);
}

static void security_changed(struct bt_conn *c, bt_security_t level, enum bt_security_err err)
{
	bool start = false;

	LOCKED({
		if (c == conn) {
			if (err) {
				st.sec_err = security_err_text(err);
			} else if (level >= BT_SECURITY_L2) {
				st.link = BLE_LINK_SECURE;
				st.level = (uint8_t)level;
				st.sec_err = NULL;
				start = !discovery_started;
				discovery_started = true;
			}
		}
	});
	if (start) {
		LOCKED(st.cts = BLE_CTS_DISCOVERING);
		if (bt_gatt_dm_start(c, BT_UUID_CTS, &discovery_cb, NULL)) {
			LOCKED(st.cts = BLE_CTS_READ_FAILED);
			ancs_start(c);
		}
	}
	wake();
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
	.recycled = recycled,
	.security_changed = security_changed,
};

/* ---- pairing ---------------------------------------------------------------- */

static void pair_begin(struct bt_conn *c, enum ble_pair kind, unsigned int passkey)
{
	struct bt_conn *old;

	LOCKED({
		old = pair_conn;
		pair_conn = bt_conn_ref(c);
		st.pair = kind;
		st.passkey = passkey;
		st.pair_msg = NULL;
		st.pair_seq++;
	});
	if (old) {
		bt_conn_unref(old);
	}
	wake();
}

static void pair_end(enum ble_pair result, const char *msg)
{
	struct bt_conn *old;

	LOCKED({
		old = pair_conn;
		pair_conn = NULL;
		st.pair = result;
		st.pair_msg = msg;
		st.pair_seq++;
	});
	if (old) {
		bt_conn_unref(old);
	}
	wake();
}

static void passkey_confirm(struct bt_conn *c, unsigned int passkey)
{
	pair_begin(c, BLE_PAIR_CONFIRM, passkey);
}

static void passkey_display(struct bt_conn *c, unsigned int passkey)
{
	pair_begin(c, BLE_PAIR_DISPLAY, passkey);
}

static void pairing_confirm(struct bt_conn *c)
{
	/* Just Works (the phone has no display): still needs a press. */
	pair_begin(c, BLE_PAIR_ASK, 0);
}

static void auth_cancel(struct bt_conn *c)
{
	ARG_UNUSED(c);
	pair_end(BLE_PAIR_FAILED, "Cancelled");
}

static void pairing_complete(struct bt_conn *c, bool bonded)
{
	ARG_UNUSED(c);
	if (bonded) {
		LOCKED(st.bonds++);
	}
	pair_end(BLE_PAIR_DONE, bonded ? NULL : "Not bonded");
}

static void pairing_failed(struct bt_conn *c, enum bt_security_err reason)
{
	ARG_UNUSED(c);
	pair_end(BLE_PAIR_FAILED, security_err_text(reason));
}

static struct bt_conn_auth_cb auth_cb = {
	.passkey_display = passkey_display,
	.passkey_confirm = passkey_confirm,
	.pairing_confirm = pairing_confirm,
	.cancel = auth_cancel,
};

static struct bt_conn_auth_info_cb auth_info_cb = {
	.pairing_complete = pairing_complete,
	.pairing_failed = pairing_failed,
};

void ble_pair_confirm(void)
{
	struct bt_conn *c;
	enum ble_pair kind;

	LOCKED({
		c = pair_conn ? bt_conn_ref(pair_conn) : NULL;
		kind = st.pair;
		if (c && (kind == BLE_PAIR_CONFIRM || kind == BLE_PAIR_ASK)) {
			st.pair = BLE_PAIR_WAIT;
			st.pair_seq++;
		}
	});
	if (!c) {
		return;
	}
	if (kind == BLE_PAIR_CONFIRM) {
		(void)bt_conn_auth_passkey_confirm(c);
	} else if (kind == BLE_PAIR_ASK) {
		(void)bt_conn_auth_pairing_confirm(c);
	}
	bt_conn_unref(c);
	wake();
}

void ble_pair_refuse(const char *why)
{
	struct bt_conn *c;

	LOCKED(c = pair_conn ? bt_conn_ref(pair_conn) : NULL);
	if (c) {
		(void)bt_conn_auth_cancel(c);
		bt_conn_unref(c);
	}
	/* End it here too, in case the stack reports nothing back. */
	pair_end(BLE_PAIR_FAILED, why);
}

void ble_pair_clear(void)
{
	LOCKED({
		if (st.pair == BLE_PAIR_DONE || st.pair == BLE_PAIR_FAILED) {
			st.pair = BLE_PAIR_NONE;
			st.pair_msg = NULL;
		}
	});
}

/* ---- public ----------------------------------------------------------------- */

static void count_bond(const struct bt_bond_info *info, void *user)
{
	ARG_UNUSED(info);
	(*(int *)user)++;
}

int ble_init(struct k_sem *wake_sem)
{
	int err, bonds = 0;

	ui_wake = wake_sem;
	k_work_init(&adv_work, adv_start);
	k_work_init_delayable(&adv_slow_work, adv_go_slow);
	k_work_init_delayable(&cts_refresh_work, cts_refresh);
	bt_cts_client_init(&cts);
	ancs_init(wake_sem);

	err = bt_conn_auth_cb_register(&auth_cb);
	if (!err) {
		err = bt_conn_auth_info_cb_register(&auth_info_cb);
	}
	if (!err) {
		err = bt_enable(NULL);
	}
	if (err) {
		LOCKED(st.link = BLE_LINK_ERROR; st.err = err);
		return err;
	}
	/* Bonds, the identity address and our own "jmc/..." values. */
	settings_load();
	bt_foreach_bond(BT_ID_DEFAULT, count_bond, &bonds);
	LOCKED(st.bonds = bonds);

	k_work_submit(&adv_work);
	return 0;
}

void ble_get_status(struct ble_status *out)
{
	LOCKED(*out = st);
}

void ble_shutdown(void)
{
	struct bt_conn *c;

	LOCKED(shutting_down = true; c = conn ? bt_conn_ref(conn) : NULL);
	k_work_cancel_delayable(&adv_slow_work);
	k_work_cancel_delayable(&cts_refresh_work);
	(void)bt_le_adv_stop();
	if (c) {
		/* Tell the iPhone we are switching off, rather than letting it time out. */
		k_sem_reset(&disconnected_sem);
		if (bt_conn_disconnect(c, BT_HCI_ERR_REMOTE_POWER_OFF) == 0) {
			(void)k_sem_take(&disconnected_sem, K_MSEC(DISCONNECT_WAIT_MS));
		}
		bt_conn_unref(c);
	}
	LOCKED(st.link = BLE_LINK_OFF);
}
