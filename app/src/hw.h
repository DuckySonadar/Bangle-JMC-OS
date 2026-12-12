#pragma once
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/kernel.h>

/* Set up button, backlight, motor, battery sense and charger input; sleep touch. */
int hw_init(struct k_sem *wake);

/* Side button. hw_button_take_press() returns true once per short press. */
bool hw_button_down(void);
bool hw_button_take_press(void);

void hw_backlight_for(uint32_t ms);
void hw_buzz(uint32_t ms);

/* Battery: millivolts and percent, both -1 if the read failed. */
void hw_battery(int *mv, int *pct);
bool hw_charging(void);

/* Result of putting the touch controller to sleep, for the diagnostics screen. */
const char *hw_touch_status(void);
