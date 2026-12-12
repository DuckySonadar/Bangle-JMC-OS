/*
 * A framebuffer for the 176x176 3-bit panel and the few primitives the UI needs.
 * Pure C with no Zephyr dependencies, so the same code renders host previews.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "font.h"

#define GFX_W 176
#define GFX_H 176

/* Panel colour: bit0 red, bit1 green, bit2 blue (the order the LCD clocks them). */
enum gfx_color {
	GFX_BLACK = 0,
	GFX_RED = 1,
	GFX_GREEN = 2,
	GFX_YELLOW = 3,
	GFX_BLUE = 4,
	GFX_MAGENTA = 5,
	GFX_CYAN = 6,
	GFX_WHITE = 7,
};

/*
 * josiahsmakercave.xyz's palette on the panel. The site's orange (#F54D27) is
 * drawn solid red; yellow, mint and purple land on yellow, cyan and magenta.
 */
#define JMC_BG     GFX_BLACK
#define JMC_TEXT   GFX_WHITE
#define JMC_ORANGE GFX_RED
#define JMC_YELLOW GFX_YELLOW
#define JMC_MINT   GFX_CYAN
#define JMC_PURPLE GFX_MAGENTA

struct gfx {
	uint8_t px[GFX_H][GFX_W];
};

void gfx_clear(struct gfx *g, uint8_t c);
void gfx_fill(struct gfx *g, int x, int y, int w, int h, uint8_t c);

/* Width in pixels of a UTF-8 string (ASCII plus U+00B7). */
int gfx_text_width(const struct font *f, const char *s);

/* Draw text with its baseline at y. Returns the advance width. */
int gfx_text(struct gfx *g, const struct font *f, int x, int y, const char *s, uint8_t c);

/* Right-aligned variant: the text ends at x. */
int gfx_text_right(struct gfx *g, const struct font *f, int x, int y, const char *s, uint8_t c);

/*
 * The site's "pill": black text on a solid colour block, hugging the cap height.
 * min_w pads the block out so a column of pills lines up. Returns block width.
 */
int gfx_pill(struct gfx *g, const struct font *f, int x, int y, const char *s, uint8_t bg,
	     int min_w);
