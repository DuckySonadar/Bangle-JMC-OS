#pragma once
#include <stdbool.h>

#include "gfx.h"

int lcd_init(void);

/* Send every line that differs from what the panel shows. */
int lcd_flush(const struct gfx *g);

/*
 * With the backlight on, EXTCOMIN has to toggle much faster or the panel
 * flickers visibly (Espruino uses ~120 Hz then, and a slow pulse otherwise).
 */
void lcd_set_fast_vcom(bool fast);

/* Blank the panel and stop the VCOM pulse, before powering down. */
void lcd_off(void);
