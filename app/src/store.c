/*
 * The 12 kB storage partition (0xF4000) and Zephyr's settings store in it:
 * Bluetooth bonds and a few JMC OS values.
 *
 * Espruino's bootloader leaves these three pages alone during updates: the
 * SDK 15 DFU code reserves 3 pages below the bootloader for app data
 * (NRF_DFU_APP_DATA_AREA_SIZE). So bonds should survive a JMC OS update.
 *
 * Espruino kept its own bonds in the same pages, in Nordic's FDS format.
 * Zephyr's NVS would misread those, so on the first boot after Espruino we
 * recognise FDS's page tag and erase the partition.
 */
#include "store.h"

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/storage/flash_map.h>

#define STORAGE PARTITION_ID(storage_partition)
#define FDS_PAGE_TAG_MAGIC 0xDEADC0DEU /* first word of every FDS page */
#define PAGE 4096

static bool wiped;
static bool fw_changed;
static bool first_run;
static bool have_build;
static char stored_build[24];

static int jmc_set(const char *name, size_t len, settings_read_cb read_cb, void *cb_arg)
{
	if (strcmp(name, "build") == 0 && len < sizeof(stored_build)) {
		ssize_t n = read_cb(cb_arg, stored_build, len);

		if (n >= 0) {
			stored_build[n] = 0;
			have_build = true;
		}
		return 0;
	}
	return -ENOENT;
}

SETTINGS_STATIC_HANDLER_DEFINE(jmc, "jmc", NULL, jmc_set, NULL, NULL);

static int erase_all(const struct flash_area *fa)
{
	wiped = true;
	return flash_area_erase(fa, 0, fa->fa_size);
}

int store_init(void)
{
	const struct flash_area *fa;
	bool foreign = false;
	int err;

	err = flash_area_open(STORAGE, &fa);
	if (err) {
		return err;
	}
	for (size_t off = 0; off < fa->fa_size; off += PAGE) {
		uint32_t w = 0;

		if (flash_area_read(fa, off, &w, sizeof(w)) == 0 && w == FDS_PAGE_TAG_MAGIC) {
			foreign = true;
		}
	}
	if (foreign) {
		erase_all(fa);
	}

	err = settings_subsys_init();
	if (err && !wiped) {
		/* Unreadable for some other reason: start the store afresh. */
		erase_all(fa);
		err = settings_subsys_init();
	}
	flash_area_close(fa);
	return err;
}

void store_note_build(const char *build)
{
	/* Called after settings_load(), so stored_build holds the last run's value. */
	if (have_build && strcmp(stored_build, build) == 0) {
		return;
	}
	fw_changed = have_build;
	first_run = !have_build;
	settings_save_one("jmc/build", build, strlen(build));
}

bool store_was_wiped(void)
{
	return wiped;
}

bool store_first_run(void)
{
	return first_run;
}

bool store_firmware_changed(void)
{
	return fw_changed;
}
