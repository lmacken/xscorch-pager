// pager_gfx.h - drawing into the picture that is shown next
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.
#ifndef PAGER_GFX_H
#define PAGER_GFX_H

#include <stdint.h>

typedef uint16_t rgb;
#define RGB(r, g, b) ((rgb)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))

#define C_BLACK  RGB(0, 0, 0)
#define C_WHITE  RGB(255, 255, 255)
#define C_GREY   RGB(150, 150, 150)
#define C_DARK   RGB(70, 70, 70)
#define C_YELLOW RGB(255, 226, 60)
#define C_ORANGE RGB(255, 140, 20)
#define C_RED    RGB(230, 40, 30)
#define C_GREEN  RGB(70, 210, 70)
#define C_CYAN   RGB(110, 220, 255)

struct font { int w, h; const uint16_t *rows; };
extern const struct font font_small, font_normal, font_big;
#define DEGREE "\x7f"

#define LOGO_W 310
#define LOGO_H 210
extern const uint16_t logo_palette[];
extern const uint8_t logo_pixels[LOGO_W][LOGO_H];

// Where 0, 0 is the top left corner of the screen. All of it is clipped.
void gfx_fill(int x, int y, int w, int h, rgb c);
void gfx_shade(int x, int y, int w, int h);             // darker, what is there
void gfx_frame(int x, int y, int w, int h, rgb c);      // one pixel wide
void gfx_box(int x, int y, int w, int h);               // to write on
void gfx_line(int x1, int y1, int x2, int y2, rgb c);
int gfx_text(const struct font *f, int x, int y, rgb c, const char *s);        // where it ends
int gfx_textn(const struct font *f, int x, int y, rgb c, const char *s, int n);
void gfx_shadow(const struct font *f, int x, int y, rgb c, const char *s);      // readable on anything
void gfx_center(const struct font *f, int x, int y, rgb c, const char *s);
void gfx_right(const struct font *f, int x, int y, rgb c, const char *s);
int gfx_width(const struct font *f, const char *s);
void gfx_logo(int x, int y);
rgb gfx_scale(rgb c, int of256);

#endif
