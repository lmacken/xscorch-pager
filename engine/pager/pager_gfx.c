// pager_gfx.c - boxes, lines, text and the title
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include <stdlib.h>
#include <string.h>

#include "pager.h"
#include "pager_gfx.h"

// a row of the panel is a column of the screen, from the bottom up
#define COLUMN(x) ((*backend_frame())[x])
#define AT(y)     (PANEL_W - 1 - (y))

static int clip(int *x, int *y, int *w, int *h)
{
	if (*x < 0) *w += *x, *x = 0;
	if (*y < 0) *h += *y, *y = 0;
	if (*x + *w > SCREEN_W) *w = SCREEN_W - *x;
	if (*y + *h > SCREEN_H) *h = SCREEN_H - *y;
	return *w > 0 && *h > 0;
}

void gfx_fill(int x, int y, int w, int h, rgb c)
{
	int i, j;

	if (!clip(&x, &y, &w, &h)) return;
	for (i = x; i < x + w; i++) {
		rgb *p = &COLUMN(i)[AT(y + h - 1)];

		for (j = 0; j < h; j++) p[j] = c;
	}
}

void gfx_shade(int x, int y, int w, int h)
{
	int i, j;

	if (!clip(&x, &y, &w, &h)) return;
	for (i = x; i < x + w; i++) {
		rgb *p = &COLUMN(i)[AT(y + h - 1)];

		for (j = 0; j < h; j++) p[j] = p[j] >> 2 & 0x39e7;
	}
}

void gfx_frame(int x, int y, int w, int h, rgb c)
{
	gfx_fill(x, y, w, 1, c);
	gfx_fill(x, y + h - 1, w, 1, c);
	gfx_fill(x, y, 1, h, c);
	gfx_fill(x + w - 1, y, 1, h, c);
}

void gfx_box(int x, int y, int w, int h)
{
	gfx_shade(x, y, w, h);
	gfx_frame(x, y, w, h, C_GREY);
}

static void dot(int x, int y, rgb c)
{
	if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) COLUMN(x)[AT(y)] = c;
}

void gfx_line(int x1, int y1, int x2, int y2, rgb c)
{
	int dx = abs(x2 - x1), dy = -abs(y2 - y1), sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1, e = dx + dy;

	for (;;) {
		int e2 = 2 * e;

		dot(x1, y1, c);
		if (x1 == x2 && y1 == y2) break;
		if (e2 >= dy) e += dy, x1 += sx;
		if (e2 <= dx) e += dx, y1 += sy;
	}
}

int gfx_textn(const struct font *f, int x, int y, rgb c, const char *s, int n)
{
	int i, j;

	for (; *s && n-- > 0; s++, x += f->w) {
		unsigned g = (unsigned char)*s - 32;
		const uint16_t *rows = f->rows + (g < 96 ? g : '?' - 32) * f->h;

		if (g == 0) continue;
		for (i = 0; i < f->w; i++) {
			if (x + i < 0 || x + i >= SCREEN_W) continue;
			for (j = 0; j < f->h; j++)
				if (rows[j] >> (f->w - 1 - i) & 1 && y + j >= 0 && y + j < SCREEN_H)
					COLUMN(x + i)[AT(y + j)] = c;
		}
	}
	return x;
}

int gfx_text(const struct font *f, int x, int y, rgb c, const char *s)
{
	return gfx_textn(f, x, y, c, s, 1000);
}

int gfx_width(const struct font *f, const char *s) { return strlen(s) * f->w; }

void gfx_shadow(const struct font *f, int x, int y, rgb c, const char *s)
{
	gfx_text(f, x - 1, y, C_BLACK, s);
	gfx_text(f, x + 1, y, C_BLACK, s);
	gfx_text(f, x, y - 1, C_BLACK, s);
	gfx_text(f, x, y + 1, C_BLACK, s);
	gfx_text(f, x, y, c, s);
}

void gfx_center(const struct font *f, int x, int y, rgb c, const char *s)
{
	gfx_text(f, x - gfx_width(f, s) / 2, y, c, s);
}

void gfx_right(const struct font *f, int x, int y, rgb c, const char *s)
{
	gfx_text(f, x - gfx_width(f, s), y, c, s);
}

void gfx_logo(int x, int y)
{
	int i, j;

	for (i = 0; i < LOGO_W; i++) {
		rgb *p;

		if (x + i < 0 || x + i >= SCREEN_W || y < 0 || y + LOGO_H > SCREEN_H) continue;
		p = &COLUMN(x + i)[AT(y + LOGO_H - 1)];
		for (j = 0; j < LOGO_H; j++) p[j] = logo_palette[logo_pixels[i][j]];
	}
}

rgb gfx_scale(rgb c, int of256)
{
	int r = (c >> 11) * of256 >> 8, g = (c >> 5 & 63) * of256 >> 8, b = (c & 31) * of256 >> 8;

	return (r > 31 ? 31 : r) << 11 | (g > 63 ? 63 : g) << 5 | (b > 31 ? 31 : b);
}
