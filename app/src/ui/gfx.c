#include "gfx.h"

#include <string.h>

void gfx_clear(struct gfx *g, uint8_t c)
{
	memset(g->px, c, sizeof(g->px));
}

void gfx_fill(struct gfx *g, int x, int y, int w, int h, uint8_t c)
{
	int x1 = x + w, y1 = y + h;

	if (x < 0) {
		x = 0;
	}
	if (y < 0) {
		y = 0;
	}
	if (x1 > GFX_W) {
		x1 = GFX_W;
	}
	if (y1 > GFX_H) {
		y1 = GFX_H;
	}
	for (int yy = y; yy < y1; yy++) {
		if (x1 > x) {
			memset(&g->px[yy][x], c, x1 - x);
		}
	}
}

/* Next code point from a UTF-8 string, mapped to a font slot (0 = end). */
static int next_code(const char **s)
{
	const unsigned char *p = (const unsigned char *)*s;

	if (!*p) {
		return 0;
	}
	if (p[0] == 0xC2 && p[1] == 0xB7) { /* U+00B7 MIDDLE DOT */
		*s += 2;
		return 0x7F;
	}
	if (p[0] < 0x80) {
		*s += 1;
		return p[0];
	}
	/* Anything else non-ASCII: skip the whole sequence and draw '?'. */
	do {
		p++;
	} while ((*p & 0xC0) == 0x80);
	*s = (const char *)p;
	return '?';
}

static const struct glyph *find(const struct font *f, int code)
{
	if (code < f->first || code > f->last) {
		code = '?';
		if (code < f->first || code > f->last) {
			return 0;
		}
	}
	return &f->glyphs[code - f->first];
}

int gfx_text_width(const struct font *f, const char *s)
{
	int w = 0, code;

	while ((code = next_code(&s))) {
		const struct glyph *gl = find(f, code);

		if (gl) {
			w += gl->adv;
		}
	}
	return w;
}

static void blit(struct gfx *g, const struct font *f, const struct glyph *gl, int x, int y,
		 uint8_t c)
{
	const uint8_t *bits = f->bitmap + gl->offset;
	int i = 0;

	for (int row = 0; row < gl->h; row++) {
		int py = y + gl->yoff + row;

		for (int col = 0; col < gl->w; col++, i++) {
			int px = x + gl->xoff + col;

			if ((bits[i >> 3] & (0x80 >> (i & 7))) && px >= 0 && px < GFX_W && py >= 0 &&
			    py < GFX_H) {
				g->px[py][px] = c;
			}
		}
	}
}

int gfx_text(struct gfx *g, const struct font *f, int x, int y, const char *s, uint8_t c)
{
	int x0 = x, code;

	while ((code = next_code(&s))) {
		const struct glyph *gl = find(f, code);

		if (gl) {
			blit(g, f, gl, x, y, c);
			x += gl->adv;
		}
	}
	return x - x0;
}

int gfx_text_right(struct gfx *g, const struct font *f, int x, int y, const char *s, uint8_t c)
{
	int w = gfx_text_width(f, s);

	return gfx_text(g, f, x - w, y, s, c);
}

int gfx_pill(struct gfx *g, const struct font *f, int x, int y, const char *s, uint8_t bg,
	     int min_w)
{
	int padx = f->cap >= 16 ? 6 : 3;
	int pady = f->cap >= 16 ? 4 : 2;
	int w = gfx_text_width(f, s) + 2 * padx;

	if (w < min_w) {
		w = min_w;
	}
	gfx_fill(g, x, y - f->cap - pady, w, f->cap + 2 * pady, bg);
	gfx_text(g, f, x + padx, y, s, GFX_BLACK);
	return w;
}
