#pragma once
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/kernel.h>

/* Set up button, backlight, motor, battery sense and charger input; sleep touch. */
int hw_init(struct k_sem *wake);

/*
 * Side button. hw_button_take_press() returns true once per short press
 * (under 1 s). hw_button_take_long() returns true once after a release
 * between HW_HOLD_MENU_MS and HW_HOLD_REBOOT_MS. hw_button_held_ms() is how
 * long the current press has lasted, 0 if released. It is also 0 in the first
 * millisecond of a press, so use hw_button_holding() to ask whether a press is
 * in progress. A press that began
 * before JMC OS started (turning the watch on means holding the button
 * through the bootloader) counts for none of these until it is released.
 */
#define HW_HOLD_MENU_MS 1500
#define HW_HOLD_REBOOT_MS 5000

bool hw_button_down(void);
bool hw_button_take_press(void);
bool hw_button_take_long(void);
uint32_t hw_button_held_ms(void);
bool hw_button_holding(void);
bool hw_button_down_at_start(void); /* was it held when JMC OS started? */

void hw_backlight_for(uint32_t ms);
void hw_buzz(uint32_t ms);

/* Backlight and motor off now, for powering down. */
void hw_outputs_off(void);

/* Battery: millivolts and percent, both -1 if the read failed. */
void hw_battery(int *mv, int *pct);
bool hw_charging(void);

/* Result of putting the touch controller to sleep, for the diagnostics screen. */
const char *hw_touch_status(void);
