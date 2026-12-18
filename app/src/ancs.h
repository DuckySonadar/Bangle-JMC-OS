#pragma once
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/bluetooth/conn.h>
#include <zephyr/kernel.h>

#include "inbox.h"
#include "screens.h"

/* enum ancs_state is declared in screens.h, which draws it. */
struct ancs_view {
	enum ancs_state state;
	int count;          /* notes in the inbox */
	int unread;
	uint32_t alert_seq; /* changes when a note should pop up */
	uint32_t alert_uid; /* ... and this is the one */
	uint32_t last_ms;   /* uptime of the newest arrival, 0 if none */
};

void ancs_init(struct k_sem *wake);

/* The link is encrypted: find ANCS on the iPhone and subscribe (ble.c calls this). */
void ancs_start(struct bt_conn *conn);

/* A link went down; if it was ours, stop. The inbox stays until the next connection. */
void ancs_stop(struct bt_conn *c);

void ancs_get_view(struct ancs_view *v);

/* Copy the note at this inbox index (0 = newest); false if there's none. */
bool ancs_get_note(int index, struct note *out);

/* Index of the note with this uid, or -1. */
int ancs_find(uint32_t uid);

void ancs_mark_read(uint32_t uid);

/*
 * Ask the iPhone to perform a notification's positive (answer, accept) or
 * negative (decline, clear) action. Queued; false if the link is down.
 */
bool ancs_act(uint32_t uid, bool positive);
