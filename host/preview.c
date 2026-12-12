/*
 * Renders the M0 screens with the firmware's own drawing code and writes each
 * framebuffer as a PPM. tools/preview.py builds and runs this, then lays the
 * frames out as a PNG. What you see there is what the panel gets, pixel for pixel.
 */
#include <stdio.h>
#include <string.h>

#include "screens.h"

static struct gfx fb;

static void dump(const char *dir, const char *name)
{
	char path[512];
	FILE *f;

	snprintf(path, sizeof(path), "%s/%s.ppm", dir, name);
	f = fopen(path, "wb");
	fprintf(f, "P6 %d %d 255\n", GFX_W, GFX_H);
	for (int y = 0; y < GFX_H; y++) {
		for (int x = 0; x < GFX_W; x++) {
			uint8_t c = fb.px[y][x];
			unsigned char rgb[3] = {(c & 1) ? 255 : 0, (c & 2) ? 255 : 0, (c & 4) ? 255 : 0};

			fwrite(rgb, 1, 3, f);
		}
	}
	fclose(f);
}

int main(int argc, char **argv)
{
	const char *dir = argc > 1 ? argv[1] : ".";
	struct m0_state s = {
		.build = "a1b2c3d",
		.uptime_s = 7 * 60 + 42,
		.batt_pct = 84,
		.batt_mv = 3986,
		.charging = false,
		.presses = 3,
		.reset_long = "Power on",
		.reset_short = "PWR",
		.lfclk = "Crystal",
		.wdt_running = true,
		.touch = "Asleep",
		.hold_left_s = 3,
	};

	s.screen = M0_SPLASH;
	m0_draw(&fb, &s);
	dump(dir, "1_splash");

	s.screen = M0_HEARTBEAT;
	m0_draw(&fb, &s);
	dump(dir, "2_heartbeat");

	s.screen = M0_HEARTBEAT;
	s.uptime_s = 26 * 3600 + 5 * 60;
	s.charging = true;
	s.batt_pct = 100;
	s.presses = 12;
	s.reset_short = "WDT";
	m0_draw(&fb, &s);
	dump(dir, "3_heartbeat_charging");

	s.screen = M0_DIAG;
	s.reset_long = "Watchdog";
	s.batt_mv = 4187;
	m0_draw(&fb, &s);
	dump(dir, "4_diagnostics");

	s.screen = M0_HOLD;
	m0_draw(&fb, &s);
	dump(dir, "5_hold");

	s.screen = M0_REBOOTING;
	m0_draw(&fb, &s);
	dump(dir, "6_rebooting");
	return 0;
}
