#pragma once
#include <stdbool.h>

/* Check the storage partition and start the settings store. Before bt_enable(). */
int store_init(void);

/* After settings_load(): remember this build, noting if it differs from the last. */
void store_note_build(const char *build);

/* True if this boot erased the partition (Espruino's old data, or unreadable). */
bool store_was_wiped(void);

/* True if the previous boot ran a different JMC OS build (an update happened). */
bool store_firmware_changed(void);

/* True if no build was recorded before this boot (first run of M1 or later). */
bool store_first_run(void);
