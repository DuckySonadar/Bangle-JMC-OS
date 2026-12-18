/*
 * iPhone notifications through Apple's Notification Center Service (ANCS),
 * with no iOS app.
 *
 * The iPhone posts a short event on the Notification Source for every
 * notification added, modified or removed (uid, category, flags). For each
 * added or modified one we write a Get Notification Attributes command to the
 * Control Point and read the answer from the Data Source: app, title,
 * subtitle, message, date and the labels of the actions it offers. Actions
 * (answer, decline, clear) go back through the Control Point.
 *
 * Nordic's ANCS client does the discovery and the Notification Source. The
 * attribute requests and the Data Source are done here, because the client
 * caps every attribute at 32 bytes (BT_ANCS_ATTR_DATA_MAX) and a message needs
 * more. One Control Point command is in flight at a time; the rest queue.
 *
 * Apple's specification: "Apple Notification Center Service (ANCS)
 * Specification", developer.apple.com.
 */
#include "ancs.h"

#include <string.h>

#include <zephyr/bluetooth/gatt.h>
#include <zephyr/sys/byteorder.h>

#include <bluetooth/gatt_dm.h>
#include <bluetooth/services/ancs_client.h>

#include "rules.h"

#define QUEUE_LEN 16
#define ACT_LEN 4
#define CMD_TIMEOUT_MS 5000
#define RETRY_BUSY_MS 500    /* another discovery (CTS) still running */
#define RETRY_MISSING_MS 10000
#define RETRIES_MISSING 3

/* ANCS command and attribute IDs */
#define CMD_GET_NOTIF_ATTRS 0
#define CMD_PERFORM_ACTION 2
#define ATTR_APP_ID 0
#define ATTR_TITLE 1
#define ATTR_SUBTITLE 2
#define ATTR_MESSAGE 3
#define ATTR_DATE 5
#define ATTR_POS_LABEL 6
#define ATTR_NEG_LABEL 7
#define ATTRS_WANTED (BIT(ATTR_APP_ID) | BIT(ATTR_TITLE) | BIT(ATTR_SUBTITLE) | \
		      BIT(ATTR_MESSAGE) | BIT(ATTR_DATE) | BIT(ATTR_POS_LABEL) |  \
		      BIT(ATTR_NEG_LABEL))

/* Most bytes of UTF-8 to ask for; folding to ASCII then shortens them. */
#define MAX_TITLE 64
#define MAX_SUBTITLE 64
#define MAX_MESSAGE 240

/* Event flags, as bits of the Notification Source's EventFlags byte. */
#define F_SILENT BIT(0)
#define F_PREEXISTING BIT(2)
#define F_POSITIVE BIT(3)
#define F_NEGATIVE BIT(4)

struct pending {
	uint32_t uid;
	uint8_t cat;
	uint8_t flags;
	bool added; /* added rather than modified: may pop up */
};

struct action {
	uint32_t uid;
	bool positive;
};

enum busy {
	IDLE,
	REQUEST, /* attributes asked for; the answer comes on the Data Source */
	ACTION,
};

static struct bt_ancs_client client;
static struct k_sem *ui_wake;
static K_MUTEX_DEFINE(mu); /* guards everything below */

static struct inbox box;
static enum ancs_state state;
static uint32_t alert_seq, alert_uid, last_ms;
static struct bt_conn *conn; /* with a reference, while started */
static int missing_retries;

static struct pending queue[QUEUE_LEN];
static int queue_n;
static struct action actions[ACT_LEN];
static int actions_n;
static enum busy busy;
static bool cp_pending; /* cp_write is with the stack until cp_written() */
static struct pending cur_req;
static struct note cur;

/* Data Source parser: one response, possibly over several notifications. */
static struct {
	uint8_t stage; /* 0 command, 1-4 uid, 5 attribute, 6-7 length, 8 data, 9 done */
	uint32_t uid;
	uint8_t attr;
	uint16_t len, got;
	uint32_t seen; /* attributes parsed so far */
	uint8_t data[MAX_MESSAGE + 1];
} ps;

static struct bt_gatt_subscribe_params ds_sub;
static struct bt_gatt_write_params cp_write;
static uint8_t cp_buf[20];

static struct k_work kick_work;
static struct k_work_delayable timeout_work;
static struct k_work_delayable discover_work;

static void wake(void)
{
	if (ui_wake) {
		k_sem_give(ui_wake);
	}
}

/* ---- finishing a request ------------------------------------------------------ */

static void store_attr(uint8_t attr, const uint8_t *data, size_t len)
{
	switch (attr) {
	case ATTR_APP_ID:
		len = MIN(len, sizeof(cur.app_id) - 1);
		memcpy(cur.app_id, data, len);
		cur.app_id[len] = 0;
		app_display_name(cur.app_id, cur.app, sizeof(cur.app));
		break;
	case ATTR_TITLE:
		text_from_utf8(cur.title, sizeof(cur.title), data, len);
		break;
	case ATTR_SUBTITLE:
		text_from_utf8(cur.sub, sizeof(cur.sub), data, len);
		break;
	case ATTR_MESSAGE:
		text_from_utf8(cur.msg, sizeof(cur.msg), data, len);
		break;
	case ATTR_DATE: {
		char d[20];

		len = MIN(len, sizeof(d) - 1);
		memcpy(d, data, len);
		d[len] = 0;
		cur.when_s = ancs_date_to_secs(d);
		break;
	}
	case ATTR_POS_LABEL:
		text_from_utf8(cur.pos, sizeof(cur.pos), data, len);
		break;
	case ATTR_NEG_LABEL:
		text_from_utf8(cur.neg, sizeof(cur.neg), data, len);
		break;
	default:
		break;
	}
}

static bool queue_action(uint32_t uid, bool positive)
{
	if (actions_n == ACT_LEN) {
		return false;
	}
	actions[actions_n].uid = uid;
	actions[actions_n].positive = positive;
	actions_n++;
	return true;
}

/* All attributes are in: apply the rules and file the note. Called with mu held. */
static void request_done(void)
{
	const struct pending *p = &cur_req;
	bool preexisting = p->flags & F_PREEXISTING;
	enum rule r;

	cur.uid = p->uid;
	cur.cat = p->cat < NOTE_CAT_COUNT ? p->cat : NOTE_CAT_OTHER;
	cur.has_pos = p->flags & F_POSITIVE;
	cur.has_neg = p->flags & F_NEGATIVE;
	cur.got_ms = k_uptime_get_32();
	r = rules_for(cur.app_id, cur.cat);
	cur.rule = (uint8_t)r;

	if (r == RULE_DECLINE && cur.has_neg) {
		(void)queue_action(cur.uid, false);
	} else {
		cur.unread = !preexisting && r != RULE_QUIET;
		inbox_put(&box, &cur);
		if (!preexisting) {
			last_ms = cur.got_ms;
		}
		if (p->added && !preexisting && !(p->flags & F_SILENT) &&
		    (r == RULE_ASK || r == RULE_SHOW)) {
			alert_uid = cur.uid;
			alert_seq++;
		}
	}
	busy = IDLE;
	ps.stage = 9;
}

/* ---- Data Source -------------------------------------------------------------- */

/* Feed one byte of a Get Notification Attributes response. Called with mu held. */
static void parse_byte(uint8_t b)
{
	switch (ps.stage) {
	case 0:
		ps.stage = b == CMD_GET_NOTIF_ATTRS ? 1 : 9;
		ps.uid = 0;
		break;
	case 1:
	case 2:
	case 3:
	case 4:
		ps.uid |= (uint32_t)b << (8 * (ps.stage - 1));
		ps.stage++;
		if (ps.stage == 5 && ps.uid != cur_req.uid) {
			ps.stage = 9; /* not the answer we're waiting for */
		}
		break;
	case 5:
		ps.attr = b;
		ps.stage = 6;
		break;
	case 6:
		ps.len = b;
		ps.stage = 7;
		break;
	case 7:
		ps.len |= (uint16_t)b << 8;
		ps.got = 0;
		ps.stage = ps.len ? 8 : 5;
		if (!ps.len) {
			store_attr(ps.attr, ps.data, 0);
			ps.seen |= BIT(ps.attr);
		}
		break;
	case 8:
		if (ps.got < sizeof(ps.data)) {
			ps.data[ps.got] = b;
		}
		if (++ps.got == ps.len) {
			store_attr(ps.attr, ps.data, MIN(ps.len, sizeof(ps.data)));
			ps.seen |= BIT(ps.attr);
			ps.stage = 5;
		}
		break;
	default:
		return;
	}
	if (ps.stage == 5 && (ps.seen & ATTRS_WANTED) == ATTRS_WANTED) {
		request_done();
	}
}

static uint8_t ds_notify(struct bt_conn *c, struct bt_gatt_subscribe_params *params,
			 const void *data, uint16_t length)
{
	const uint8_t *d = data;
	bool done = false;

	ARG_UNUSED(c);
	ARG_UNUSED(params);
	if (!data) {
		return BT_GATT_ITER_STOP; /* unsubscribed */
	}
	k_mutex_lock(&mu, K_FOREVER);
	if (busy == REQUEST) {
		for (uint16_t i = 0; i < length && busy == REQUEST; i++) {
			parse_byte(d[i]);
		}
		done = busy == IDLE;
	}
	k_mutex_unlock(&mu);
	if (done) {
		k_work_cancel_delayable(&timeout_work);
		k_work_submit(&kick_work);
		wake();
	}
	return BT_GATT_ITER_CONTINUE;
}

/* ---- Notification Source -------------------------------------------------------- */

static void ns_event(struct bt_ancs_client *c, int err, const struct bt_ancs_evt_notif *n)
{
	bool removed = false;

	ARG_UNUSED(c);
	if (err) {
		return;
	}
	k_mutex_lock(&mu, K_FOREVER);
	if (n->evt_id == BT_ANCS_EVENT_ID_NOTIFICATION_REMOVED) {
		removed = inbox_remove(&box, n->notif_uid);
		for (int i = 0; i < queue_n; i++) {
			if (queue[i].uid == n->notif_uid) {
				memmove(&queue[i], &queue[i + 1], (queue_n - i - 1) * sizeof(queue[0]));
				queue_n--;
				break;
			}
		}
	} else {
		struct pending p = {
			.uid = n->notif_uid,
			.cat = (uint8_t)n->category_id,
			.flags = (n->evt_flags.silent ? F_SILENT : 0) |
				 (n->evt_flags.pre_existing ? F_PREEXISTING : 0) |
				 (n->evt_flags.positive_action ? F_POSITIVE : 0) |
				 (n->evt_flags.negative_action ? F_NEGATIVE : 0),
			.added = n->evt_id == BT_ANCS_EVENT_ID_NOTIFICATION_ADDED,
		};
		int i;

		for (i = 0; i < queue_n && queue[i].uid != p.uid; i++) {
		}
		if (i < queue_n) {
			p.added |= queue[i].added;
			queue[i] = p;
		} else {
			if (queue_n == QUEUE_LEN) {
				/* Full (the iPhone lists every old notification on connect): drop the oldest. */
				memmove(&queue[0], &queue[1], (QUEUE_LEN - 1) * sizeof(queue[0]));
				queue_n--;
			}
			queue[queue_n++] = p;
		}
	}
	k_mutex_unlock(&mu);
	k_work_submit(&kick_work);
	if (removed) {
		wake();
	}
}

/* ---- Control Point --------------------------------------------------------------- */

static void cp_written(struct bt_conn *c, uint8_t err, struct bt_gatt_write_params *params)
{
	bool again = false;

	ARG_UNUSED(c);
	ARG_UNUSED(params);
	k_mutex_lock(&mu, K_FOREVER);
	cp_pending = false;
	if (busy == ACTION || (busy == REQUEST && err)) {
		/* An action is done when written; a refused request (often 0xA2: gone) ends too. */
		busy = IDLE;
		ps.stage = 9;
		k_work_cancel_delayable(&timeout_work);
	}
	/* Also after a timeout ended the command while this write was still out. */
	again = busy == IDLE;
	k_mutex_unlock(&mu);
	if (again) {
		k_work_submit(&kick_work);
	}
}

/* Send the next queued action or attribute request, if nothing is in flight. */
static void kick(struct k_work *w)
{
	struct bt_conn *c = NULL;
	uint8_t n = 0;
	int err;

	ARG_UNUSED(w);
	k_mutex_lock(&mu, K_FOREVER);
	if (state != ANCS_ON || busy != IDLE || cp_pending || !conn) {
		k_mutex_unlock(&mu);
		return;
	}
	if (actions_n) {
		struct action a = actions[0];

		memmove(&actions[0], &actions[1], (actions_n - 1) * sizeof(actions[0]));
		actions_n--;
		cp_buf[n++] = CMD_PERFORM_ACTION;
		sys_put_le32(a.uid, &cp_buf[n]);
		n += 4;
		cp_buf[n++] = a.positive ? BT_ANCS_ACTION_ID_POSITIVE : BT_ANCS_ACTION_ID_NEGATIVE;
		busy = ACTION;
	} else if (queue_n) {
		cur_req = queue[0];
		memmove(&queue[0], &queue[1], (queue_n - 1) * sizeof(queue[0]));
		queue_n--;
		memset(&cur, 0, sizeof(cur));
		cur.when_s = -1;
		memset(&ps, 0, offsetof(__typeof__(ps), data));
		cp_buf[n++] = CMD_GET_NOTIF_ATTRS;
		sys_put_le32(cur_req.uid, &cp_buf[n]);
		n += 4;
		cp_buf[n++] = ATTR_APP_ID;
		cp_buf[n++] = ATTR_TITLE;
		sys_put_le16(MAX_TITLE, &cp_buf[n]);
		n += 2;
		cp_buf[n++] = ATTR_SUBTITLE;
		sys_put_le16(MAX_SUBTITLE, &cp_buf[n]);
		n += 2;
		cp_buf[n++] = ATTR_MESSAGE;
		sys_put_le16(MAX_MESSAGE, &cp_buf[n]);
		n += 2;
		cp_buf[n++] = ATTR_DATE;
		cp_buf[n++] = ATTR_POS_LABEL;
		cp_buf[n++] = ATTR_NEG_LABEL;
		busy = REQUEST;
	} else {
		k_mutex_unlock(&mu);
		return;
	}
	c = bt_conn_ref(conn);
	cp_write.func = cp_written;
	cp_write.handle = client.handle_cp;
	cp_write.offset = 0;
	cp_write.data = cp_buf;
	cp_write.length = n;
	cp_pending = true;
	k_mutex_unlock(&mu);

	err = bt_gatt_write(c, &cp_write);
	bt_conn_unref(c);
	if (err) {
		/* Out of buffers or similar: give up on this one and carry on shortly. */
		k_mutex_lock(&mu, K_FOREVER);
		busy = IDLE;
		cp_pending = false;
		k_mutex_unlock(&mu);
		k_work_reschedule(&timeout_work, K_MSEC(RETRY_BUSY_MS));
		return;
	}
	k_work_reschedule(&timeout_work, K_MSEC(CMD_TIMEOUT_MS));
}

/* No (complete) answer in time: drop the command and go on with the next. */
static void timed_out(struct k_work *w)
{
	ARG_UNUSED(w);
	k_mutex_lock(&mu, K_FOREVER);
	busy = IDLE;
	ps.stage = 9;
	k_mutex_unlock(&mu);
	k_work_submit(&kick_work);
}

/* ---- discovery -------------------------------------------------------------------- */

static void set_state(enum ancs_state s)
{
	k_mutex_lock(&mu, K_FOREVER);
	state = s;
	k_mutex_unlock(&mu);
	wake();
}

static void dm_completed(struct bt_gatt_dm *dm, void *ctx)
{
	struct bt_conn *c = bt_gatt_dm_conn_get(dm);
	int err;

	ARG_UNUSED(ctx);
	err = bt_ancs_handles_assign(dm, &client);
	bt_gatt_dm_data_release(dm);
	if (err) {
		set_state(ANCS_FAILED);
		return;
	}

	/* Data Source first: subscribing to the Notification Source starts the flood. */
	memset(&ds_sub, 0, sizeof(ds_sub));
	ds_sub.notify = ds_notify;
	ds_sub.value = BT_GATT_CCC_NOTIFY;
	ds_sub.value_handle = client.handle_ds;
	ds_sub.ccc_handle = client.handle_ds_ccc;
	atomic_set_bit(ds_sub.flags, BT_GATT_SUBSCRIBE_FLAG_VOLATILE);
	err = bt_gatt_subscribe(c, &ds_sub);
	if (!err) {
		err = bt_ancs_subscribe_notification_source(&client, ns_event);
	}

	k_mutex_lock(&mu, K_FOREVER);
	/* A new session: the iPhone sends its current notifications again, as pre-existing. */
	inbox_clear(&box);
	queue_n = 0;
	actions_n = 0;
	busy = IDLE;
	state = err ? ANCS_FAILED : ANCS_ON;
	k_mutex_unlock(&mu);
	wake();
}

static void retry_discovery(uint32_t ms)
{
	k_work_reschedule(&discover_work, K_MSEC(ms));
}

static void dm_not_found(struct bt_conn *c, void *ctx)
{
	bool again;

	ARG_UNUSED(c);
	ARG_UNUSED(ctx);
	/* iOS sometimes adds ANCS a little after encryption: look again a few times. */
	k_mutex_lock(&mu, K_FOREVER);
	again = missing_retries++ < RETRIES_MISSING;
	k_mutex_unlock(&mu);
	if (again) {
		retry_discovery(RETRY_MISSING_MS);
	} else {
		set_state(ANCS_MISSING);
	}
}

static void dm_error(struct bt_conn *c, int err, void *ctx)
{
	ARG_UNUSED(c);
	ARG_UNUSED(err);
	ARG_UNUSED(ctx);
	dm_not_found(c, ctx);
}

static const struct bt_gatt_dm_cb dm_cb = {
	.completed = dm_completed,
	.service_not_found = dm_not_found,
	.error_found = dm_error,
};

static void discover(struct k_work *w)
{
	struct bt_conn *c;
	int err;

	ARG_UNUSED(w);
	k_mutex_lock(&mu, K_FOREVER);
	c = conn ? bt_conn_ref(conn) : NULL;
	k_mutex_unlock(&mu);
	if (!c) {
		return;
	}
	err = bt_gatt_dm_start(c, BT_UUID_ANCS, &dm_cb, NULL);
	bt_conn_unref(c);
	if (err == -EALREADY || err == -EBUSY) {
		retry_discovery(RETRY_BUSY_MS);
	} else if (err) {
		set_state(ANCS_FAILED);
	}
}

/* ---- public ------------------------------------------------------------------------ */

void ancs_init(struct k_sem *wake_sem)
{
	ui_wake = wake_sem;
	k_work_init(&kick_work, kick);
	k_work_init_delayable(&timeout_work, timed_out);
	k_work_init_delayable(&discover_work, discover);
	bt_ancs_client_init(&client);
}

void ancs_start(struct bt_conn *c)
{
	k_mutex_lock(&mu, K_FOREVER);
	if (conn) {
		k_mutex_unlock(&mu);
		return;
	}
	conn = bt_conn_ref(c);
	missing_retries = 0;
	busy = IDLE;
	cp_pending = false;
	state = ANCS_LOOKING;
	/*
	 * Start the client afresh. Its subscriptions from any earlier link were
	 * volatile, so Zephyr dropped them when that link went down.
	 */
	bt_ancs_client_init(&client);
	k_mutex_unlock(&mu);
	wake();
	k_work_reschedule(&discover_work, K_NO_WAIT);
}

void ancs_stop(struct bt_conn *gone)
{
	struct bt_conn *c;

	k_mutex_lock(&mu, K_FOREVER);
	if (gone != conn) {
		k_mutex_unlock(&mu);
		return;
	}
	c = conn;
	conn = NULL;
	state = ANCS_OFF;
	busy = IDLE;
	queue_n = 0;
	actions_n = 0;
	k_mutex_unlock(&mu);
	k_work_cancel_delayable(&discover_work);
	k_work_cancel_delayable(&timeout_work);
	if (c) {
		bt_conn_unref(c);
	}
	wake();
}

void ancs_get_view(struct ancs_view *v)
{
	k_mutex_lock(&mu, K_FOREVER);
	v->state = state;
	v->count = box.count;
	v->unread = inbox_unread(&box);
	v->alert_seq = alert_seq;
	v->alert_uid = alert_uid;
	v->last_ms = last_ms;
	k_mutex_unlock(&mu);
}

bool ancs_get_note(int index, struct note *out)
{
	bool ok;

	k_mutex_lock(&mu, K_FOREVER);
	ok = index >= 0 && index < box.count;
	if (ok) {
		*out = box.n[index];
	}
	k_mutex_unlock(&mu);
	return ok;
}

int ancs_find(uint32_t uid)
{
	int i;

	k_mutex_lock(&mu, K_FOREVER);
	i = inbox_find(&box, uid);
	k_mutex_unlock(&mu);
	return i;
}

void ancs_mark_read(uint32_t uid)
{
	int i;

	k_mutex_lock(&mu, K_FOREVER);
	i = inbox_find(&box, uid);
	if (i >= 0) {
		box.n[i].unread = false;
	}
	k_mutex_unlock(&mu);
}

bool ancs_act(uint32_t uid, bool positive)
{
	bool ok;

	k_mutex_lock(&mu, K_FOREVER);
	ok = state == ANCS_ON && queue_action(uid, positive);
	k_mutex_unlock(&mu);
	if (ok) {
		k_work_submit(&kick_work);
	}
	return ok;
}
