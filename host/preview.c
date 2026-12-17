/*
 * Renders the JMC OS screens with the firmware's own drawing code and writes
 * each framebuffer as a PPM. tools/preview.py builds and runs this, then lays
 * the frames out as a PNG. What you see there is what the panel gets, pixel
 * for pixel.
 *
 * It also fails if anything is drawn in the outermost two pixels of a frame:
 * text that long would be clipped or crowd the bezel on the watch.
 */
#include <stdio.h>
#include <string.h>

#include "screens.h"

static struct gfx fb;
static int problems;

static void dump(const char *dir, const char *name)
{
	char path[512];
	FILE *f;

	for (int y = 0; y < GFX_H; y++) {
		for (int x = 0; x < GFX_W; x++) {
			bool edge = x < 2 || x >= GFX_W - 2 || y < 2 || y >= GFX_H - 2;

			if (edge && fb.px[y][x] != JMC_BG) {
				printf("%s: drawn at the edge (%d,%d)\n", name, x, y);
				problems++;
				x = GFX_W;
				y = GFX_H;
			}
		}
	}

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

static void frame(const char *dir, const char *name, const struct ui_state *s)
{
	ui_draw(&fb, s);
	dump(dir, name);
}

int main(int argc, char **argv)
{
	const char *dir = argc > 1 ? argv[1] : ".";
	struct ui_state s = {
		.build = "a1b2c3d",
		.milestone = "M1",
		.time_set = true,
		.now = {.year = 2026, .month = 12, .day = 12, .hour = 22, .min = 42, .wday = 5},
		.since_sync_s = 2 * 60 + 5,
		.batt_pct = 84,
		.batt_mv = 3986,
		.link = BLE_LINK_SECURE,
		.cts = BLE_CTS_SYNCED,
		.bonds = 1,
		.passkey = 482917,
		.uptime_s = 3 * 3600 + 7 * 60 + 42,
		.reset = "After power off",
		.lfclk = "Crystal",
		.touch = "Asleep",
		.accel = "Standby",
		.flash = "Asleep \xc2\xb7 C84017",
		.power = "DC/DC",
		.store = "Ready",
		.wdt_running = true,
		.hold_left_s = 3,
	};

	s.screen = UI_SPLASH;
	frame(dir, "01_splash", &s);

	s.screen = UI_FACE;
	frame(dir, "02_face", &s);

	s.now.hour = 9;
	s.now.min = 5;
	s.charging = true;
	s.link = BLE_LINK_ADVERTISING;
	s.since_sync_s = 5 * 3600;
	frame(dir, "03_face_away_charging", &s);

	s.time_set = false;
	s.charging = false;
	s.bonds = 0;
	s.since_sync_s = -1;
	frame(dir, "04_face_first_boot", &s);

	s.screen = UI_PAIR;
	s.link = BLE_LINK_CONNECTED;
	s.pair = BLE_PAIR_CONFIRM;
	frame(dir, "05_pair_confirm", &s);

	s.pair = BLE_PAIR_WAIT;
	frame(dir, "06_pair_wait", &s);

	s.pair = BLE_PAIR_DONE;
	frame(dir, "07_pair_done", &s);

	s.pair = BLE_PAIR_FAILED;
	s.pair_msg = "Codes rejected";
	frame(dir, "08_pair_failed", &s);

	s.pair = BLE_PAIR_ASK;
	frame(dir, "09_pair_just_works", &s);

	s.screen = UI_STATUS;
	s.time_set = true;
	s.link = BLE_LINK_SECURE;
	s.bonds = 1;
	s.since_sync_s = 2 * 60 + 5;
	frame(dir, "10_status", &s);

	s.link = BLE_LINK_CONNECTED;
	s.sec_err = "Forget on iPhone";
	s.cts = BLE_CTS_IDLE;
	s.since_sync_s = -1;
	s.reset = "Firmware update";
	frame(dir, "11_status_old_pairing", &s);

	s.screen = UI_FACE;
	frame(dir, "12_face_old_pairing", &s);

	s.screen = UI_SYSTEM;
	frame(dir, "13_system", &s);

	s.screen = UI_HOLD;
	frame(dir, "14_hold", &s);

	s.screen = UI_REBOOT;
	frame(dir, "15_reboot", &s);

	s.screen = UI_OFF;
	frame(dir, "16_off", &s);

	if (problems) {
		printf("%d frame(s) draw at the edge\n", problems);
	}
	return problems ? 1 : 0;
}
