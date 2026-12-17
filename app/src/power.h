#pragma once
#include <zephyr/toolchain.h>

#include "restart.h"

/* Deep power-down the SPI flash and put the accelerometer in standby. */
void power_sleep_unused(void);

/* Results of power_sleep_unused(), for the system screen. */
const char *power_flash_status(void);
const char *power_accel_status(void);

/* Soft reset, recording why for the next boot. */
FUNC_NORETURN void power_restart(enum jmc_restart why);

/*
 * System OFF: the nRF52840 itself draws well under a microamp (the board's
 * other parts add their own standby current). Only the button wakes it, and Espruino's
 * bootloader then wants it held through its progress bar before it starts
 * JMC OS again. Call with the button released, Bluetooth closed and the
 * display blanked.
 */
FUNC_NORETURN void power_off(void);
