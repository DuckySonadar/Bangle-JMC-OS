#pragma once
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/kernel.h>

#include "screens.h"

/*
 * enum ble_link, enum ble_pair and enum ble_cts are declared in screens.h,
 * because the screens draw them and the host preview cannot include Zephyr.
 */
struct ble_status {
	enum ble_link link;
	enum ble_cts cts;
	enum ble_pair pair;
	uint32_t passkey;      /* six digits, for BLE_PAIR_CONFIRM and BLE_PAIR_DISPLAY */
	uint32_t pair_seq;     /* changes on every pairing event */
	const char *pair_msg;  /* why pairing failed, or NULL */
	const char *sec_err;   /* why encryption failed on this connection, or NULL */
	int bonds;             /* bonded phones stored in flash */
	uint8_t level;         /* security level once encrypted */
	int err;               /* last bt_enable / advertising error */
};

/* Start Bluetooth, load bonds and settings, and begin advertising. */
int ble_init(struct k_sem *wake);

void ble_get_status(struct ble_status *out);

/* The wearer pressed to accept the pairing request on screen. */
void ble_pair_confirm(void);

/* Turn down the pairing request on screen (e.g. nobody answered in time). */
void ble_pair_refuse(const char *why);

/* The UI has shown a pairing result; forget it. */
void ble_pair_clear(void);

/* Close the connection (telling the phone we are powering off) and stop advertising. */
void ble_shutdown(void);
