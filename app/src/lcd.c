/*
 * JDI LPM013M126 memory LCD, 176x176, 3 bits per pixel.
 *
 * Protocol, as Espruino drives it (libs/graphics/lcd_memlcd.c):
 *  - SPI mode 0 at 4 MHz, sent LSB first, chip select active HIGH.
 *  - Each line: a 2-byte header, then 66 bytes of pixels. The header is the
 *    command 0x80 ("update, 3-bit") and the 1-based line number, both meant
 *    MSB first, so with an LSB-first bus they are bit-reversed before sending.
 *  - Pixels are a continuous bitstream, R G B per pixel, pixel 0 first. With
 *    LSB-first sending that is pixel x at bits 3x..3x+2, R in the lowest bit.
 *  - Lines follow each other inside one chip-select frame; 2 dummy bytes end it.
 *  - EXTCOMIN must get a short pulse regularly to invert the common electrode.
 *
 * Zephyr 4.4 ships its own driver for this panel (display_lpm013m126.c) and we
 * use its devicetree binding, but not the driver: it sends the line address in
 * the opposite bit order to Espruino, whose code has driven every Bangle.js 2
 * for years. Until that is settled on hardware we follow Espruino.
 *
 * The panel keeps its image with no refresh, so we only send lines that changed.
 * Like Espruino we send the contiguous span from the first to the last changed
 * line, which is the transfer shape known to work on this panel.
 */
#include "lcd.h"

#include <string.h>

#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>

#define LCD_NODE DT_NODELABEL(lcd)
#define STRIDE ((GFX_W * 3 + 7) / 8) /* 66 bytes of pixels per line */
#define HDR 2

BUILD_ASSERT(DT_PROP(LCD_NODE, width) == GFX_W, "panel width");
BUILD_ASSERT(DT_PROP(LCD_NODE, height) == GFX_H, "panel height");

static const struct spi_dt_spec spi =
	SPI_DT_SPEC_GET(LCD_NODE, SPI_OP_MODE_MASTER | SPI_WORD_SET(8) | SPI_TRANSFER_LSB);
static const struct gpio_dt_spec extcomin = GPIO_DT_SPEC_GET(LCD_NODE, extcomin_gpios);
static const struct gpio_dt_spec disp = GPIO_DT_SPEC_GET(LCD_NODE, disp_gpios);

static uint8_t shadow[GFX_H][STRIDE]; /* what the panel is showing */
static bool shadow_valid;
static uint8_t tx[GFX_H * (HDR + STRIDE) + 2];
static struct k_timer vcom_timer;

static uint8_t rev8(uint8_t b)
{
	b = (uint8_t)((b & 0xF0) >> 4 | (b & 0x0F) << 4);
	b = (uint8_t)((b & 0xCC) >> 2 | (b & 0x33) << 2);
	b = (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
	return b;
}

static void pack_line(const uint8_t *px, uint8_t *out)
{
	memset(out, 0, STRIDE);
	for (int x = 0; x < GFX_W; x++) {
		unsigned int bit = 3u * (unsigned int)x;
		unsigned int v = (unsigned int)(px[x] & 7u) << (bit & 7u);

		out[bit >> 3] |= (uint8_t)v;
		if (v > 0xFF) {
			out[(bit >> 3) + 1] |= (uint8_t)(v >> 8);
		}
	}
}

static void vcom_pulse(struct k_timer *t)
{
	ARG_UNUSED(t);
	gpio_pin_set_dt(&extcomin, 1);
	k_busy_wait(3); /* datasheet minimum is 2 us */
	gpio_pin_set_dt(&extcomin, 0);
}

void lcd_set_fast_vcom(bool fast)
{
	k_timeout_t p = fast ? K_MSEC(8) : K_MSEC(1000);

	k_timer_start(&vcom_timer, p, p);
}

void lcd_off(void)
{
	/* What Espruino does before System OFF: stop VCOM and blank the panel. */
	k_timer_stop(&vcom_timer);
	gpio_pin_set_dt(&extcomin, 0);
	gpio_pin_set_dt(&disp, 0);
}

int lcd_init(void)
{
	int err;

	if (!spi_is_ready_dt(&spi) || !gpio_is_ready_dt(&extcomin) || !gpio_is_ready_dt(&disp)) {
		return -ENODEV;
	}
	err = gpio_pin_configure_dt(&extcomin, GPIO_OUTPUT_INACTIVE);
	if (!err) {
		err = gpio_pin_configure_dt(&disp, GPIO_OUTPUT_ACTIVE);
	}
	if (err) {
		return err;
	}
	shadow_valid = false; /* the bootloader's text is still on the glass */
	k_timer_init(&vcom_timer, vcom_pulse, NULL);
	lcd_set_fast_vcom(false);
	return 0;
}

int lcd_flush(const struct gfx *g)
{
	uint8_t line[STRIDE];
	int first = -1, last = -1;
	size_t n = 0;

	for (int y = 0; y < GFX_H; y++) {
		pack_line(g->px[y], line);
		if (!shadow_valid || memcmp(line, shadow[y], STRIDE) != 0) {
			memcpy(shadow[y], line, STRIDE);
			if (first < 0) {
				first = y;
			}
			last = y;
		}
	}
	shadow_valid = true;
	if (first < 0) {
		return 0;
	}

	for (int y = first; y <= last; y++) {
		tx[n++] = rev8(0x80);
		tx[n++] = rev8((uint8_t)(y + 1));
		memcpy(&tx[n], shadow[y], STRIDE);
		n += STRIDE;
	}
	tx[n++] = 0;
	tx[n++] = 0;

	const struct spi_buf buf = {.buf = tx, .len = n};
	const struct spi_buf_set set = {.buffers = &buf, .count = 1};
	int err = spi_write_dt(&spi, &set);

	if (err) {
		shadow_valid = false; /* resend everything next time */
	}
	return err;
}
