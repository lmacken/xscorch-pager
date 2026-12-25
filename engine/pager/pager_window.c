// pager_window.c - the battlefield (in place of xscorch's GTK window)
//
// As there, two pictures are kept: the land by itself, and the scene, which is
// the land with tanks, shells and explosions on it. The game says what has
// changed. Both are held the way the land and the panel are, in columns from
// the bottom up, so that a part of a column is one piece of memory.
//
// Follows sgtk/spaint-gtk.c, scolor-gtk.c, sexplosion-gtk.c and sspill-gtk.c of
// xscorch 0.2.1: Copyright (C) 2000-2004 Justin David Smith and Jacob Luna
// Lundberg.
// Changes for the Pager: Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 only; see COPYING.

#include <stdio.h>
#include <string.h>

#include <sgame/scolor.h>
#include <sgame/sconfig.h>
#include <sgame/sgame.h>
#include <sgame/sland.h>
#include <sgame/sphysics.h>
#include <sgame/splayer.h>
#include <sgame/sshield.h>
#include <sgame/saccessory.h>
#include <sgame/stankpro.h>
#include <sgame/sweapon.h>
#include <sgame/swindow.h>
#include <sutil/sfractal.h>
#include <sutil/srand.h>

#include "pager.h"
#include "pager_gfx.h"
#include "pager_window.h"

static rgb land[FIELD_W][FIELD_H], scene[FIELD_W][FIELD_H];
static rgb gradient[SC_NUM_GRADIENTS][SC_MAX_GRADIENT_SIZE];

const rgb player_color[SC_MAX_PLAYERS] = {
	RGB(255, 50, 50), RGB(255, 255, 50), RGB(165, 165, 165), RGB(50, 255, 255), RGB(90, 130, 255),
	RGB(255, 80, 255), RGB(255, 255, 255), RGB(50, 255, 50), RGB(190, 190, 255), RGB(255, 130, 30),
};
#define C_NAPALM RGB(255, 102, 26)

// ---- colours -------------------------------------------------------------------------------

// As many steps as the panel has colours for, so that the game's dithering
// between one step and the next is seen.
static void make_gradient(int which, const double *from, const double *to)
{
	int i, n = 0;

	for (i = 0; i < 256; i++) {
		double t = i / 256.0;
		rgb c = RGB((int)((from[0] + (to[0] - from[0]) * t) * 255), (int)((from[1] + (to[1] - from[1]) * t) * 255),
			(int)((from[2] + (to[2] - from[2]) * t) * 255));

		if (n < SC_MAX_GRADIENT_SIZE && (!n || gradient[which][n - 1] != c)) gradient[which][n++] = c;
	}
	game->colors->gradsize[which] = n;
}

void window_init(void)
{
	static const double colors[SC_NUM_GRADIENTS][2][3] = {
		[SC_GRAD_GROUND]          = { { 0, .47, 0 }, { 0, .72, 0 } },
		[SC_GRAD_NIGHT_SKY]       = { { 0, 0, .05 }, { 0, 0, .45 } },
		[SC_GRAD_FIRE_SKY]        = { { 1, .75, .25 }, { .37, 0, 0 } },
		[SC_GRAD_EXPLOSION]       = { { 1, .9, .3 }, { .55, 0, 0 } },
		[SC_GRAD_FUNKY_EXPLOSION] = { { .9, .5, 0 }, { .5, .1, 0 } },
		[SC_GRAD_MAGNETIC]        = { { 0, 0, 0 }, { 1, .5, 0 } },
		[SC_GRAD_SHIELD]          = { { 0, 0, 0 }, { 1, 1, 1 } },
		[SC_GRAD_FORCE]           = { { 0, 0, 0 }, { 1, 0, 1 } },
		[SC_GRAD_FLAMES]          = { { .4, 0, 0 }, { 1, .55, 0 } },
	};
	int i;

	for (i = 0; i < SC_NUM_GRADIENTS; i++) make_gradient(i, colors[i][0], colors[i][1]);
	sc_color_gradient_init(game, game->colors);
}

static rgb land_color(int l)
{
	int i = SC_LAND_GET_COLOR(l);

	switch (SC_LAND_GET_TYPE(l)) {
	case SC_LAND_GROUND:    return gradient[SC_GRAD_GROUND][i & 127];
	case SC_LAND_NIGHT_SKY: return gradient[SC_GRAD_NIGHT_SKY][i & 127];
	case SC_LAND_FIRE_SKY:  return gradient[SC_GRAD_FIRE_SKY][i & 127];
	case SC_LAND_SMOKE:     return gfx_scale(player_color[i % SC_MAX_PLAYERS], 150);
	case SC_LAND_OBJECT:    return C_WHITE;
	}
	return C_BLACK;
}

// ---- what is drawn is cut to a circle, or not -----------------------------------------------------

static int round_x, round_y, round_r = -1;

static int half_width(int r, int d)             // of a disc, d away from its centre
{
	int w = 0;

	if (d < 0) d = -d;
	if (d > r) return -1;
	while (w < r && (w + 1) * (w + 1) + d * d <= r * r + r) w++;
	return w;
}

// from the middle of the disc, the short way round when the walls let one through
static int round_dx(int x)
{
	int d = abs(x - round_x);

	return game->land->flags & SC_LAND_WRAP_X && d > FIELD_W / 2 ? abs(FIELD_W - d) : d;
}

static void dot(int x, int y, rgb c)
{
	if (!sc_land_translate_x(game->land, &x) || y < 0 || y >= FIELD_H) return;
	if (round_r >= 0 && SQR(round_dx(x)) + SQR(y - round_y) > round_r * round_r + round_r) return;
	scene[x][y] = c;
}

static void line(int x1, int y1, int x2, int y2, rgb c)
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

static void circle(int cx, int cy, int r, rgb c)
{
	int x = r, y = 0, e = 1 - r;

	while (x >= y) {
		dot(cx + x, cy + y, c); dot(cx - x, cy + y, c); dot(cx + x, cy - y, c); dot(cx - x, cy - y, c);
		dot(cx + y, cy + x, c); dot(cx - y, cy + x, c); dot(cx + y, cy - x, c); dot(cx - y, cy - x, c);
		y++;
		if (e < 0) e += 2 * y + 1;
		else x--, e += 2 * (y - x) + 1;
	}
}

// ---- tanks ----------------------------------------------------------------------------------------------

static void draw_tank(const sc_player *p)
{
	rgb color = player_color[p->index];
	const unsigned char *data = p->tank->data;
	int r = p->tank->radius, cx, cy, tx, ty;

	if (p->shield != NULL) {
		int g = SC_ACCESSORY_SHIELD_IS_FORCE(p->shield->info) ? SC_GRAD_FORCE
			: SC_ACCESSORY_SHIELD_IS_MAGNETIC(p->shield->info) ? SC_GRAD_MAGNETIC : SC_GRAD_SHIELD;
		int n = game->colors->gradsize[g];
		int i = (int)((long long)n * p->shield->life / (p->shield->info->shield + 1));

		// (never quite dark: a shield that is there is seen)
		if (i < n / 4) i = n / 4;
		if (i >= n) i = n - 1;
		circle(p->x, p->y, r, gradient[g][i]);
		if (!SC_SHIELD_IS_WEAK(p->shield)) circle(p->x, p->y, r + 1, gradient[g][i]);
		if (SC_SHIELD_IS_STRONG(p->shield)) circle(p->x, p->y, r + 2, gradient[g][i]);
	}

	// the barrel, two dots wide, and the body over its end
	tx = p->x + (int)rint(p->tank->turretradius * cos(p->turret * M_PI / 180));
	ty = p->y + (int)rint(p->tank->turretradius * sin(p->turret * M_PI / 180));
	if (abs(tx - p->x) > abs(ty - p->y)) line(p->x, p->y + 1, tx, ty + 1, gfx_scale(color, 200));
	else line(p->x + 1, p->y, tx + 1, ty, gfx_scale(color, 200));
	line(p->x, p->y, tx, ty, color);

	for (cy = r; cy >= 0; cy--)
		for (cx = -r; cx <= r; cx++, data++)
			if (*data != SC_TANK_PROFILE_CLEAR)
				dot(p->x + cx, p->y + cy, gfx_scale(color, 160 + 96 * cy / (r / 2 + 1)));
}

static int tank_reach(const sc_player *p) { return p->tank->turretradius + 1; }

static void draw_tanks(int x1, int y1, int x2, int y2)
{
	int i;

	for (i = game->numplayers - 1; i >= 0; i--) {
		const sc_player *p = game->players[i];
		int r = tank_reach(p), a, b;

		if (p->dead || p->y - r > y2 || p->y + r < y1) continue;
		a = p->x - r;
		b = p->x + r;
		if (!sc_land_translate_x_range(game->land, &a, &b)) continue;
		if ((a <= x2 && b >= x1) || (sc_land_overlap_x(game->land, &a, &b) && a <= x2 && b >= x1))
			draw_tank(p);
	}
}

// ---- what the game asks for ---------------------------------------------------------------------------------

// The arcs of a funky bomb that are to be seen (further down).
#define MAX_ARCS 16384
static struct { const sc_trajectory *tr; short x, y; } arcs[MAX_ARCS];
static int narcs;

void sc_window_paint(sc_window *w, int x1, int y1, int x2, int y2, int flags)
{
	int x, y, a, b;

	if (x1 > x2) x = x1, x1 = x2, x2 = x;
	if (y1 > y2) y = y1, y1 = y2, y2 = y;
	pager_dirty();
	if (flags & SC_REDRAW_LAND && x2 - x1 >= FIELD_W - 1 && y2 - y1 >= FIELD_H - 1 && round_r < 0) narcs = 0;
	if (!sc_land_translate_x_range(game->land, &x1, &x2)) return;
	a = x1;
	b = x2;
	if (sc_land_overlap_x(game->land, &a, &b)) sc_window_paint(w, a, y1, b, y2, flags);

	if (x1 < 0) x1 = 0;
	if (y1 < 0) y1 = 0;
	if (x2 >= FIELD_W) x2 = FIELD_W - 1;
	if (y2 >= FIELD_H) y2 = FIELD_H - 1;
	if (x1 > x2 || y1 > y2) return;
	if (flags & SC_REGENERATE_LAND)
		for (x = x1; x <= x2; x++) {
			const int *l = SC_LAND_XY(game->land, x, 0);

			for (y = y1; y <= y2; y++) land[x][y] = land_color(l[y]);
		}
	if (flags & SC_REDRAW_LAND)
		for (x = x1; x <= x2; x++) {
			a = y1;
			b = y2;
			if (round_r >= 0) {
				int h = half_width(round_r, round_dx(x));

				if (h < 0) continue;
				if (a < round_y - h) a = round_y - h;
				if (b > round_y + h) b = round_y + h;
				if (a > b) continue;
			}
			memcpy(&scene[x][a], &land[x][a], (b - a + 1) * sizeof(rgb));
		}
	if (flags & SC_REDRAW_TANKS) draw_tanks(x1, y1, x2, y2);
}

void sc_window_paint_circular(sc_window *w, int x, int y, int r, int flags)
{
	if (r < 0) return;
	round_x = x;
	round_y = y;
	round_r = r;
	sc_window_paint(w, x - r, y - r, x + r, y + r, flags);
	round_r = -1;
}

void sc_window_undraw_tank(sc_window *w, const sc_player *p)
{
	int r = tank_reach(p);

	sc_window_paint(w, p->x - r, p->y - r, p->x + r, p->y + r, SC_REDRAW_LAND);
}

void sc_window_draw_tank(sc_window *w, const sc_player *p)
{
	int r = tank_reach(p);

	sc_window_paint(w, p->x - r, p->y - r, p->x + r, p->y + r, SC_REDRAW_TANKS);
}

void sc_window_redraw_tank(sc_window *w, const sc_player *p)
{
	int r = tank_reach(p);

	sc_window_paint(w, p->x - r, p->y - r, p->x + r, p->y + r, SC_REDRAW_LAND | SC_REDRAW_TANKS);
}

void sc_window_paint_blank(sc_window *w)
{
	(void)w;
	memset(scene, 0, sizeof(scene));
	pager_dirty();
}

// ---- shells ---------------------------------------------------------------------------------------------------

// Shells fly higher than the screen is. Those are shown at its upper edge.
#define MAX_ABOVE 32
static struct { const sc_weapon *w; int x, y; } above[MAX_ABOVE];
static uint64_t shell_at;                       // when there last was one

void sc_window_undraw_weapon(sc_window *w, const sc_weapon *wp)
{
	int size = game->weapons->bombiconsize, i;
	int x = (int)rint(wp->tr->curx) - (size >> 1), y = (int)rint(wp->tr->cury) - (size >> 1);

	for (i = 0; i < MAX_ABOVE; i++)
		if (above[i].w == wp) above[i].w = NULL;
	sc_window_paint(w, x, y - size + 1, x + size - 1, y, SC_REDRAW_LAND | SC_REDRAW_TANKS);
}

void sc_window_draw_weapon(sc_window *w, const sc_weapon *wp)
{
	int size = game->weapons->bombiconsize, i, j;
	int x = (int)rint(wp->tr->curx) - (size >> 1), y = (int)rint(wp->tr->cury) - (size >> 1);

	(void)w;
	pager_dirty();
	if (shell_at != pager_clock()) {
		// the pitch goes with the height, as a shell's does that comes down
		int h = y < 0 ? 0 : y > 500 ? 500 : y;

		sound_whistle(SC_TRAJ_IS_FLYING(wp->tr) ? 1000 + h * 5 : 1000);
		shell_at = pager_clock();
	}
	if (y - size + 1 >= FIELD_H) {
		if (!sc_land_translate_x(game->land, &x)) return;
		for (i = 0; i < MAX_ABOVE && above[i].w; i++) { }
		if (i < MAX_ABOVE) {
			above[i].w = wp;
			above[i].x = x;
			above[i].y = y;
		}
		return;
	}
	for (i = 0; i < size; i++)
		for (j = 0; j < size; j++) dot(x + i, y - j, C_WHITE);
}

void window_nothing_flies(void)
{
	memset(above, 0, sizeof(above));
	narcs = 0;
	sound_whistle(0);
	shell_at = 0;
}

void window_above(void (*draw)(int x, int y, int player))
{
	int i;

	for (i = 0; i < MAX_ABOVE; i++)
		if (above[i].w) draw(above[i].x, above[i].y, above[i].w->playerid);
}

// A funky bomb's shells may fly another way the next time that is worked out, so
// what was drawn is remembered.
static sc_trajectory_result draw_arc(sc_config *c, sc_trajectory *tr, void *data)
{
	int x = rint(tr->curx), y = rint(tr->cury);

	(void)data;
	if (narcs < MAX_ARCS && sc_land_translate_xy(c->land, &x, &y)) {
		arcs[narcs].tr = tr;
		arcs[narcs].x = x;
		arcs[narcs++].y = y;
		dot(x, y, player_color[tr->victim]);
	}
	return SC_TRAJ_CONTINUE;
}

void sc_window_draw_arc(sc_window *w, sc_trajectory *tr, int playerid)
{
	sc_traj_reinitialize(tr);
	tr->victim = playerid;
	sc_traj_run(game, tr, SC_TRAJ_IGNORE_TANK | SC_TRAJ_IGNORE_LAND, draw_arc, w);
	pager_dirty();
}

void sc_window_clear_arc(sc_window *w, sc_trajectory *tr)
{
	int i, n = 0;

	for (i = 0; i < narcs; i++)
		if (arcs[i].tr == tr) sc_window_paint(w, arcs[i].x, arcs[i].y, arcs[i].x, arcs[i].y, SC_REDRAW_LAND | SC_REDRAW_TANKS);
		else arcs[n++] = arcs[i];
	narcs = n;
}

// The smoke that a player's last shot left goes when the next is fired.
void window_clear_trail(int player)
{
	const int *index = sc_land_sky_index(game);
	int flag = sc_land_sky_flag(game), x, y, any = 0;

	for (x = 0; x < FIELD_W; x++) {
		int *l = SC_LAND_XY(game->land, x, 0);

		for (y = 0; y < FIELD_H; y++)
			if (l[y] == (SC_LAND_SMOKE | player)) {
				l[y] = flag | sc_color_gradient_index(game->graphics.gfxdither, index, y);
				any = 1;
			}
	}
	if (any) sc_window_paint(game->window, 0, 0, FIELD_W - 1, FIELD_H - 1, SC_REGENERATE_LAND | SC_PAINT_EVERYTHING);
}

// ---- explosions ---------------------------------------------------------------------------------------------------

// The game asks for one by its size and kind, and then to have more and more
// of it shown. A few are kept: the parts of one weapon are mostly alike.
#define EXPLOSIONS 6
static struct { int r, type; rgb *image; } cache[EXPLOSIONS];
static int shake;                               // how far, in quarters of a dot
static uint64_t shake_at;

static rgb *make_explosion(int r, int type)
{
	int size = 2 * r + 1, x, y, fsize = 0, funky = type == SC_EXPLOSION_SPIDER;
	const rgb *grad = gradient[funky ? SC_GRAD_FUNKY_EXPLOSION : SC_GRAD_EXPLOSION];
	int n = game->colors->gradsize[funky ? SC_GRAD_FUNKY_EXPLOSION : SC_GRAD_EXPLOSION];
	rgb *image = malloc(size * size * sizeof(rgb)), *d = image;
	unsigned char *fractal = type == SC_EXPLOSION_PLASMA ? sc_fractal_create(&fsize, size) : NULL;

	if (image)
		for (x = -r; x <= r; x++)
			for (y = -r; y <= r; y++) {
				int d2 = x * x + y * y, i;

				if (d2 > r * r + r) i = n - 1;
				else if (fractal) i = fractal[(y + r) * fsize + x + r] * n / 256;
				// (a funky one falls off with the distance and not with its
				// square: a square root for each dot, which it is small enough for)
				else if (funky) i = (int)(sqrtf(d2) * n / (r + 1));
				else i = d2 * n / (r * r + 2 * r + 1);
				*d++ = grad[i >= n ? n - 1 : i];
			}
	free(fractal);
	return image;
}

int sc_expl_cache_new(sc_window *w, int r, sc_explosion_type type)
{
	static int next;
	int i;

	(void)w;
	if (r < 0) r = 0;
	sound_fx(r < 26 ? FX_SMALL : r < 56 ? FX_MEDIUM : FX_LARGE);
	if (r >= 28) {
		shake = r / 7 > 12 ? 12 : r / 7;
		shake_at = pager_clock();
	}
	for (i = 0; i < EXPLOSIONS; i++)
		if (cache[i].image && cache[i].r == r && cache[i].type == (int)type) return i;
	i = next;
	next = (next + 1) % EXPLOSIONS;
	free(cache[i].image);
	cache[i].image = make_explosion(r, type);
	cache[i].r = r;
	cache[i].type = type;
	return i;
}

void sc_expl_cache_draw(sc_window *w, int id, int cx, int cy, int r)
{
	int full = cache[id].r, x;

	(void)w;
	if (!cache[id].image) return;
	if (r > full) r = full;
	for (x = -r; x <= r; x++) {
		int h = half_width(r, x), a = cy - h, b = cy + h;

		if (cx + x < 0 || cx + x >= FIELD_W || h < 0) continue;
		if (a < 0) a = 0;
		if (b >= FIELD_H) b = FIELD_H - 1;
		if (a <= b)
			memcpy(&scene[cx + x][a], cache[id].image + (x + full) * (2 * full + 1) + a - cy + full,
				(b - a + 1) * sizeof(rgb));
	}
	pager_dirty();
}

// ---- napalm ----------------------------------------------------------------------------------------------------------

#define FLAME_R 9

// A tongue of fire: two arcs that meet above, and which way it leans is chance.
static void draw_flame(int cx, int cy)
{
	int n = game->colors->gradsize[SC_GRAD_FLAMES], r = FLAME_R / 2 + sys_lrand(FLAME_R / 2) + 1;
	int lean = 0, x, y;

	for (y = 0; y < 2 * r; y++) {
		int from = r > y ? r - y : y - r;       // the middle, where it is widest
		int half = (r * r - from * from) * 5 / (9 * r);

		switch (sys_lrand(5)) {
		case 0: lean++; break;
		case 1: lean--; break;
		}
		for (x = -half; x <= half; x++) {
			int dim = (half ? abs(x) * 256 / (half + 1) : 0) / 2 + y * 256 / (2 * r) / 2;

			dot(cx + x + lean, cy + y, gradient[SC_GRAD_FLAMES][(n - 1) * (256 - dim) / 256]);
		}
	}
}

void sc_window_draw_napalm_frame(sc_window *w, const int *xs, const int *ys, int size)
{
	int i, x, y;

	(void)w;
	if (!xs || !ys) return;
	for (i = 0; i < size; i++) {
		x = xs[i];
		y = ys[i];
		if (sc_land_translate_xy(game->land, &x, &y)) dot(x, y, C_NAPALM);
	}
	sound_fx(FX_NAPALM);
	pager_dirty();
}

void sc_window_draw_napalm_final(sc_window *w, const int *xs, const int *ys, int size)
{
	static short top[FIELD_W];
	int i, x, y;

	(void)w;
	if (!xs || !ys) return;
	memset(top, -1, sizeof(top));
	for (i = 0; i < size; i++) {
		x = xs[i];
		y = ys[i];
		if (sc_land_translate_xy(game->land, &x, &y) && y > top[x]) top[x] = y;
	}
	for (x = 0; x < FIELD_W; x++)
		if (top[x] >= 0 && sys_lrand(1000) < 25) draw_flame(x, top[x]);
	sound_fx(FX_NAPALM);
	pager_dirty();
}

void sc_window_clear_napalm(sc_window *w, const int *xs, const int *ys, int size)
{
	int i, x1 = FIELD_W, x2 = 0, y1 = FIELD_H, y2 = 0;

	if (!xs || !ys) return;
	for (i = 0; i < size; i++) {
		if (xs[i] < x1) x1 = xs[i];
		if (xs[i] > x2) x2 = xs[i];
		if (ys[i] < y1) y1 = ys[i];
		if (ys[i] > y2) y2 = ys[i];
	}
	// (a flame leans by a dot a line at the most)
	if (x1 <= x2)
		sc_window_paint(w, x1 - 4 * FLAME_R, y1, x2 + 4 * FLAME_R, y2 + 2 * FLAME_R + 2, SC_REDRAW_LAND | SC_REDRAW_TANKS);
}

// A shield is the darker the weaker it is. (Not while it is being hit: that
// would paint over the explosion.)
void window_shields(void)
{
	static int seen[SC_MAX_PLAYERS];
	int i;

	for (i = 0; i < game->numplayers; i++) {
		const sc_player *p = game->players[i];
		int life = p->shield ? p->shield->life : 0;

		if (seen[i] == life) continue;
		seen[i] = life;
		if (!p->dead) sc_window_redraw_tank(game->window, p);
	}
}

// For the tests: when all is at rest, painting everything anew must not change a
// dot. If it does, something was left behind. (The sky an explosion leaves is
// dithered anew, and also just outside of what is painted then: a shade more or
// less does not count.)
static int differ(rgb a, rgb b)
{
	return abs((a >> 11) - (b >> 11)) > 2 || abs((a >> 5 & 63) - (b >> 5 & 63)) > 4 || abs((a & 31) - (b & 31)) > 2;
}

void window_check(void)
{
	static rgb was[FIELD_W][FIELD_H];
	int x, y, n = 0, ax = 0, ay = 0;

	memcpy(was, scene, sizeof(was));
	sc_window_paint(game->window, 0, 0, FIELD_W - 1, FIELD_H - 1, SC_PAINT_EVERYTHING);
	for (x = 0; x < FIELD_W; x++)
		for (y = 0; y < FIELD_H; y++)
			if (differ(was[x][y], scene[x][y]) && !n++) ax = x, ay = y;
	if (n) printf("left behind: %d dots, one at %d,%d\n", n, ax, ay);
}

// ---- into the picture ----------------------------------------------------------------------------------------------------

void window_run(void)
{
	// (in a menu the clock stands still, and so does the shell)
	if (shell_at && (ui_stops() || pager_clock() - shell_at > 80000)) {
		sound_whistle(0);
		shell_at = 0;
	}
	if (shake) pager_dirty();
}

void window_draw(void)
{
	panel_image *to = backend_frame();
	int x, dx = 0;

	if (shake) {
		int step = (int)((pager_clock() - shake_at) / 40000), d = shake - step;

		if (d <= 0) shake = 0;
		else dx = (step & 1 ? d + 3 : -d - 3) / 4;
	}
	for (x = 0; x < FIELD_W; x++) {
		int from = x + dx;

		if (from < 0) from = 0;
		if (from >= FIELD_W) from = FIELD_W - 1;
		memcpy(&(*to)[x][BAR_H], scene[from], sizeof(scene[0]));
	}
}

// ---- the rest of what xscorch wants from a window ----------------------------------------------------------------------------

sc_window *sc_window_new(sc_config *c, int argc, char **argv)
{
	static sc_window w;

	(void)c, (void)argc, (void)argv;
	return &w;
}

void sc_window_free(sc_window **w) { *w = NULL; }
void sc_window_run(sc_window *w) { (void)w; }
void sc_window_idle(sc_window *w) { (void)w; }
void sc_window_update(sc_window *w) { (void)w; }
void sc_window_resize(sc_window *w) { (void)w; }
void sc_chat_window_update(sc_window *w, const char *msg) { (void)w, (void)msg; }
void sc_window_message(sc_window *w, const char *title, const char *msg)
{
	(void)w;
	ui_say(title, msg);
}
