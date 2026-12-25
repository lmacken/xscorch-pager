// pager_play.c - a player's turn: aiming, the menu, the status bar
//
//   D-pad          left and right turn the barrel, up and down set the power:
//                  a tap for one step, held for more and more
//   Red            fire
//   Green          choose a weapon; held while the computers play: faster
//                  (once no human player has a tank left it is fast anyway)
//   Power          menu: shield, battery, driving, sound, scores, quit
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 only; see COPYING.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <sai/sai.h>
#include <sgame/saccessory.h>
#include <sgame/sconfig.h>
#include <sgame/sexplosion.h>
#include <sgame/sgame.h>
#include <sgame/sland.h>
#include <sgame/sphysics.h>
#include <sgame/splayer.h>
#include <sgame/sshield.h>
#include <sgame/sstate.h>
#include <sgame/stankpro.h>
#include <sgame/sweapon.h>
#include <sgame/swindow.h>

#include "pager.h"
#include "pager_game.h"
#include "pager_gfx.h"
#include "pager_window.h"

static const sc_player *shown;                  // whose values are in the status bar
static struct { const sc_player *p; char s[160]; } talk;
static char message[120];
static const char *in_flight;                   // the name of the weapon, not of the next one

static int has_turn(void) { return game->game->state == SC_STATE_TURN_PL_IDLE; }

static sc_player *aiming(void)
{
	sc_player *p = has_turn() ? game->plorder[game->game->curplayer] : NULL;

	return p && p->aitype == SC_AI_HUMAN && !p->dead ? p : NULL;
}

int play_aiming(void) { return aiming() != NULL && !ui_depth(); }

static int humans(void)
{
	int i, n = 0;

	for (i = 0; i < game->numplayers; i++) n += game->players[i]->aitype == SC_AI_HUMAN;
	return n;
}

static int life(const sc_player *p)             // of 100
{
	long max = SC_PLAYER_MAX_LIFE * (long)p->tank->hardness;
	int v = (int)((p->life * 100LL + max - 1) / max);

	return v < 0 ? 0 : v > 100 ? 100 : v;
}

// ---- what the game says ------------------------------------------------------------------------

void sc_status_update(sc_window *w, const sc_player *p)
{
	shown = p;
	pager_dirty();
	// (this is where the game counts on it that the barrel is seen to turn)
	if (SC_STATE_IS_ROUND(game->game)) sc_window_redraw_tank(w, p);
}

void sc_status_message(sc_window *w, const char *msg)
{
	(void)w;
	talk.p = NULL;
	snprintf(message, sizeof(message), "%s", msg);
	pager_dirty();
}

void sc_status_player_message(sc_window *w, const sc_player *p, const char *msg)
{
	(void)w;
	// (what a computer is doing is seen, and need not be said)
	if (!strncmp(msg, "AI player", 9) || !strcmp(msg, "Inventory")) msg = "";
	message[0] = '\0';
	talk.p = *msg ? p : NULL;
	snprintf(talk.s, sizeof(talk.s), "%s", msg);
	pager_dirty();
}

void sc_status_setup(sc_window *w) { (void)w; }
void sc_status_suspend(sc_window *w) { (void)w; }
void sc_status_resume(sc_window *w) { (void)w; }

// ---- weapons -------------------------------------------------------------------------------------

const char *play_weapon_count(const sc_player *p)
{
	static char s[12];

	if (!p->selweapon || SC_WEAPON_IS_INFINITE(p->selweapon)) return "";
	snprintf(s, sizeof(s), "%d", p->selweapon->inventories[p->index]);
	return s;
}

static sc_weapon_info *arms[80];
static int narms, arm_at, arm_top;
#define ARM_ROWS 11

static void arms_draw(void)
{
	const sc_player *p = aiming();
	const struct font *f = &font_normal;
	int i, x, y = 6;
	char s[12];

	if (!p) return;
	x = p->x < SCREEN_W / 2 ? SCREEN_W - 208 : 4;
	gfx_box(x, 2, 204, (narms < ARM_ROWS ? narms : ARM_ROWS) * 14 + 8);
	if (arm_at < arm_top) arm_top = arm_at;
	if (arm_at >= arm_top + ARM_ROWS) arm_top = arm_at - ARM_ROWS + 1;
	for (i = arm_top; i < narms && i < arm_top + ARM_ROWS; i++, y += 14) {
		if (i == arm_at) gfx_fill(x + 2, y - 1, 200, 14, RGB(40, 70, 130));
		gfx_text(f, x + 6, y, i == arm_at ? C_YELLOW : C_WHITE, arms[i]->name);
		if (SC_WEAPON_IS_INFINITE(arms[i])) continue;
		snprintf(s, sizeof(s), "%d", arms[i]->inventories[p->index]);
		gfx_right(f, x + 190, y, i == arm_at ? C_YELLOW : C_CYAN, s);
	}
	if (arm_top) gfx_text(f, x + 193, 6, C_GREY, "^");
	if (arm_top + ARM_ROWS < narms) gfx_text(f, x + 193, 6 + (ARM_ROWS - 1) * 14, C_GREY, "v");
	if (arms[arm_at]->description) {
		gfx_shade(0, FIELD_H - 14, SCREEN_W, 14);
		gfx_center(&font_small, SCREEN_W / 2, FIELD_H - 12, C_WHITE, arms[arm_at]->description);
	}
}

static void arms_key(int b, int repeat)
{
	sc_player *p = aiming();

	if (!p || ((b == PB_GREEN || b == PB_RED) && !repeat)) {
		sound_fx(FX_CLICK);
		ui_close();
	} else if (b == PB_UP || b == PB_DOWN) {
		arm_at = (arm_at + narms + (b == PB_UP ? -1 : 1)) % narms;
		sc_player_set_weapon(game, p, arms[arm_at]);
		sound_fx(FX_TICK);
	}
}

static const struct screen arms_screen = { arms_key, arms_draw, 0, 0 };

static void open_arms(const sc_player *p)
{
	int i, n = sc_weapon_count(game->weapons, SC_WEAPON_LIMIT_ALL);
	sc_weapon_info *w = sc_weapon_first(game->weapons, SC_WEAPON_LIMIT_ALL);

	for (i = narms = arm_at = 0; i < n && w && narms < 80; i++, w = sc_weapon_next(game->weapons, w, SC_WEAPON_LIMIT_ALL))
		if (!SC_WEAPON_IS_NULL(w) && w->inventories[p->index] > 0) {
			if (w == p->selweapon) arm_at = narms;
			arms[narms++] = w;
		}
	if (narms) ui_open(&arms_screen);
	else sound_fx(FX_NO);
}

// ---- driving --------------------------------------------------------------------------------------------

static uint64_t drove_at;

static int fuel(const sc_player *p)
{
	return sc_player_total_fuel(game->accessories, p);
}

static void drive_draw(void)
{
	const sc_player *p = aiming();
	char s[60];

	if (!p) return;
	gfx_box(SCREEN_W / 2 - 130, 4, 260, 38);
	snprintf(s, sizeof(s), "Fuel %d", fuel(p));
	gfx_center(&font_normal, SCREEN_W / 2, 8, fuel(p) ? C_YELLOW : C_RED, s);
	gfx_center(&font_small, SCREEN_W / 2, 26, C_WHITE, "left, right: drive    Green: that will do");
}

static void drive_key(int b, int repeat)
{
	if (repeat || b == PB_UP || b == PB_DOWN) return;
	if (b == PB_LEFT || b == PB_RIGHT) drove_at = 0;
	else {
		sound_fx(FX_CLICK);
		ui_close();
	}
}

static const struct screen drive_screen = { drive_key, drive_draw, 0, 0 };
static int driving;

static void drive(sc_player *p)
{
	int by = input_held(PB_RIGHT) ? 1 : input_held(PB_LEFT) ? -1 : 0;
	uint64_t now = backend_usec();

	if (!by || now - drove_at < 40000) return;
	if (sc_player_move(game, p, by)) sound_fx(FX_TICK);
	else if (!drove_at) sound_fx(FX_NO);
	drove_at = now;
	pager_dirty();
}

// ---- the menu ----------------------------------------------------------------------------------------------

static struct item menu_items[12];
static struct list menu_list = { menu_items, 0, 0, 0 };

static const char *show_shield(int line)
{
	static char s[40];
	const sc_player *p = aiming();

	(void)line;
	if (!p || !p->selshield) return "none";
	snprintf(s, sizeof(s), "%s (%d)", p->selshield->name, p->selshield->inventories[p->index]);
	return s;
}

static const char *show_battery(int line)
{
	static char s[12];
	const sc_player *p = aiming();

	(void)line;
	snprintf(s, sizeof(s), "%d", p ? sc_player_battery_count(game, p) : 0);
	return s;
}

static const char *show_triggers(int line)
{
	static char s[20];
	const sc_player *p = aiming();

	(void)line;
	if (!p) return "";
	snprintf(s, sizeof(s), "%s (%d)", p->contacttriggers ? "on" : "off", sc_player_contact_trigger_count(game, p));
	return s;
}

static const char *show_fuel(int line)
{
	static char s[12];
	const sc_player *p = aiming();

	(void)line;
	snprintf(s, sizeof(s), "%d", p ? fuel(p) : 0);
	return s;
}

static const char *show_volume(int line)
{
	static const char *const s[] = { "off", "soft", "medium", "loud", "very loud" };

	(void)line;
	return s[pager_volume];
}

static void menu_fill(void);

static void do_shield(int line)
{
	sc_player *p = aiming();

	(void)line;
	if (p && sc_player_activate_shield(game, p)) {
		sound_fx(FX_UP);
		sc_window_redraw_tank(game->window, p);
	} else sound_fx(FX_NO);
	menu_fill();
}

static void do_next_shield(int line)
{
	sc_player *p = aiming();

	(void)line;
	if (p) sc_player_advance_shield(game, p, SC_PLAYER_SHIELD_DEFAULTS);
}

static void do_battery(int line)
{
	sc_player *p = aiming();

	(void)line;
	sound_fx(p && sc_player_activate_battery(game, p) ? FX_UP : FX_NO);
}

static void do_triggers(int line)
{
	sc_player *p = aiming();

	(void)line;
	if (p) sc_player_toggle_contact_triggers(game, p);
}

static void do_drive(int line)
{
	(void)line;
	ui_close();
	drove_at = 0;
	ui_open(&drive_screen);
	driving = 1;
}

static void do_scores(int line)
{
	(void)line;
	ui_close();
	shop_scores();
}

static void try_volume(int line) { (void)line; sound_fx(FX_MEDIUM); }
static void try_motor(int line) { (void)line; if (pager_vibration) backend_vibrate(200); }

// The round is left where it is, with whatever is in the air.
static void forget(void)
{
	sc_game *g = game->game;
	int i;

	sc_expl_free_chain(&g->expl_init);
	sc_expl_free_chain(&g->expl_draw);
	sc_expl_free_chain(&g->expl_clear_init);
	sc_expl_free_chain(&g->expl_clear);
	sc_expl_free_chain(&g->expl_done);
	for (i = 0; i < SC_MAX_PLAYERS; i++) {
		sc_weapon_free_chain(&game->players[i]->weapons);
		game->players[i]->armed = false;
	}
	window_nothing_flies();
	talk.p = shown = NULL;
	message[0] = '\0';
	while (ui_depth()) ui_close();
}

static void leave(void)
{
	forget();
	sc_game_set_state_asap(game->game, SC_STATE_PRELUDE_BEGIN);
}

// those who are left have won it
static void end_round(int line)
{
	(void)line;
	forget();
	sc_game_set_state_asap(game->game, SC_STATE_ROUND_END);
}

static int only_computers(void);
static void quit(void) { pager_quit = 1; }
static void ask_leave(int line) { (void)line; ui_ask("Main menu", "Give up this game?", "yes", leave); }
static void ask_quit(int line) { (void)line; ui_ask("Quit", "Leave the game? This battle is not saved.", "yes", quit); }

static void menu_fill(void)
{
	sc_player *p = aiming();
	int n = 0;

	if (p) {
		if (!p->selshield || p->selshield->inventories[p->index] <= 0)
			sc_player_advance_shield(game, p, SC_PLAYER_SHIELD_DEFAULTS);
		if (p->selshield && SC_ACCESSORY_IS_SHIELD(p->selshield) && p->selshield->inventories[p->index] > 0) {
			menu_items[n++] = (struct item){ I_ACTION, "Raise the shield", .go = do_shield, .show = show_shield };
			menu_items[n++] = (struct item){ I_ACTION, "Another shield", .go = do_next_shield };
		}
		if (sc_player_battery_count(game, p) > 0)
			menu_items[n++] = (struct item){ I_ACTION, "Use a battery", .go = do_battery, .show = show_battery };
		if (sc_player_contact_trigger_count(game, p) > 0)
			menu_items[n++] = (struct item){ I_ACTION, "Contact triggers", .go = do_triggers, .show = show_triggers };
		if (p->tank->mobile && fuel(p) > 0)
			menu_items[n++] = (struct item){ I_ACTION, "Drive", .go = do_drive, .show = show_fuel };
	}
	if (only_computers()) menu_items[n++] = (struct item){ I_ACTION, "End this round", .go = end_round };
	menu_items[n++] = (struct item){ I_ACTION, "Scores", .go = do_scores };
	menu_items[n++] = (struct item){ I_INT, "Sound", &pager_volume, 0, 4, 1, .go = try_volume, .show = show_volume };
	menu_items[n++] = (struct item){ I_BOOL, "Vibration", &pager_vibration, .go = try_motor };
	menu_items[n++] = (struct item){ I_BOOL, "Aiming line", &pager_line };
	menu_items[n++] = (struct item){ I_ACTION, "Main menu", .go = ask_leave };
	menu_items[n++] = (struct item){ I_ACTION, "Quit", .go = ask_quit };
	menu_list.n = n;
	if (menu_list.at >= n) menu_list.at = n - 1;
}

static void menu_draw(void)
{
	int h = menu_list.n * 14 + 10, y = (FIELD_H - h) / 2;

	gfx_box(70, y, 340, h);
	list_draw(&menu_list, 74, y + 6, 332, menu_list.n);
}

static void menu_key(int b, int repeat)
{
	if (b != PB_RED && b != PB_POWER) list_key(&menu_list, b, repeat);
	else if (!repeat) {
		sound_fx(FX_CLICK);
		pager_save();
		ui_close();
	}
}

static const struct screen menu_screen = { menu_key, menu_draw, 0, 1 };

// ---- the turn ------------------------------------------------------------------------------------------------

static uint64_t turn_at;
static const sc_player *had_turn;
static uint64_t aimed_at;
static int touched;                             // the player has begun to aim in this turn

void play_key(int b, int repeat)
{
	sc_player *p = aiming();

	if (repeat) return;
	if (b == PB_POWER && SC_STATE_IS_ROUND(game->game)) {
		menu_list.at = 0;
		menu_fill();
		sound_fx(FX_CLICK);
		ui_open(&menu_screen);
		return;
	}
	if (!p) return;
	touched |= b <= PB_RIGHT;
	switch (b) {
	case PB_LEFT:  sc_player_advance_turret(game, p, 1); break;
	case PB_RIGHT: sc_player_advance_turret(game, p, -1); break;
	case PB_UP:    sc_player_advance_power(game, p, 1); break;
	case PB_DOWN:  sc_player_advance_power(game, p, -1); break;
	case PB_GREEN: sound_fx(FX_CLICK); open_arms(p); return;
	case PB_RED:
		// (not by a press that was meant for what was there before)
		if (backend_usec() - turn_at < 300000) return;
		if (SC_WEAPON_IS_NULL(p->selweapon)) { sound_fx(FX_NO); return; }
		sc_status_message(game->window, "");
		sc_game_set_state_asap(game->game, SC_STATE_TURN_PL_DONE);
		return;
	}
	sound_fx(FX_TICK);
}

// Held: after a moment one step after the other, and then in strides.
static void aim(sc_player *p)
{
	uint64_t now = backend_usec();
	int b, n;

	if (now - aimed_at < 40000) return;
	aimed_at = now;
	for (b = PB_UP; b <= PB_RIGHT; b++) {
		int ms = input_held(b);

		if (ms < 300) continue;
		if (b <= PB_DOWN) {
			n = ms < 800 ? 2 : ms < 1600 ? 6 : 14;
			sc_player_advance_power(game, p, b == PB_UP ? n : -n);
		} else {
			n = ms < 1200 ? 1 : 2;
			sc_player_advance_turret(game, p, b == PB_LEFT ? n : -n);
		}
		sound_fx(FX_TICK);
	}
}

void play_run(void)
{
	sc_player *p = aiming();

	if (has_turn()) in_flight = NULL;
	if (p != had_turn) {
		had_turn = p;
		if (p) {
			turn_at = backend_usec();
			touched = 0;
			input_forget();
			sound_fx(FX_TURN);
		}
		pager_dirty();
	}
	if (p && !ui_depth()) aim(p);
	if (driving && p && ui_depth() == 1) drive(p);
	if (!ui_depth()) driving = 0;
	// the mark over the tank moves, and then makes way for the pointer
	if (p && (!pager_line || backend_usec() - turn_at < 3000000)) pager_dirty_soon();
}

// Nobody at the buttons has a tank left, and somebody had one: they may want
// to see how it ends, but not for long.
static int only_computers(void)
{
	int i, n = 0;

	for (i = 0; i < game->numplayers; i++) {
		if (game->players[i]->aitype != SC_AI_HUMAN) continue;
		if (!game->players[i]->dead) return 0;
		n++;
	}
	return n > 0 && SC_STATE_IS_ROUND(game->game);
}

int play_speed(void)
{
	if (aiming() || ui_depth() || !SC_STATE_IS_ROUND(game->game)) return 1;
	return (only_computers() ? 3 : 1) * (input_held(PB_GREEN) > 150 ? 4 : 1);
}

// ---- what is hit, and fired ---------------------------------------------------------------------------------------

void play_hurt(const sc_player *p, int damage, int left)
{
	int part = damage * SC_TANK_NORMAL_HARDNESS / (SC_PLAYER_MAX_LIFE / 100 * p->tank->hardness);  // of 100

	if (pager_vibration && p->aitype == SC_AI_HUMAN && damage > 0)
		backend_vibrate(left <= 0 ? 700 : 100 + 5 * (part > 80 ? 80 : part));
}

void play_fired(const sc_player *p)
{
	in_flight = p->selweapon ? p->selweapon->name : NULL;
	window_clear_trail(p->index);
	sound_fx(FX_FIRE);
}

// ---- the status bar ---------------------------------------------------------------------------------------------------

static void wind_arrow(int x, int y)            // around x
{
	double most = game->physics->maxwind;
	double now = most > 0 ? game->physics->curwind / most : 0;
	int i, d = now < 0 ? -1 : 1, w = (int)(now * 26), percent = (int)(now * 100 * d);
	char s[12];

	if (!percent) {
		gfx_center(&font_small, x, y, C_GREY, "no wind");
		return;
	}
	if (!w) w = d;
	gfx_fill(w < 0 ? x + w : x - w, y + 4, 2 * w * d + 1, 2, C_CYAN);
	for (i = 0; i < 5; i++) gfx_fill(x + w - d * i, y + 5 - i, 1, 2 * i, C_CYAN);
	snprintf(s, sizeof(s), "%d", percent);
	gfx_center(&font_small, x, y + 9, C_CYAN, s);
}

void play_bar(void)
{
	const struct font *f = &font_normal;
	const sc_player *p = shown;
	int y = FIELD_H, x, n;
	char s[40];

	gfx_fill(0, y, SCREEN_W, BAR_H, RGB(24, 24, 32));
	gfx_fill(0, y, SCREEN_W, 1, C_DARK);
	if (!p || !SC_STATE_IS_ROUND(game->game)) return;

	gfx_textn(f, 4, y + 3, player_color[p->index], p->name, 10);
	gfx_fill(4, y + 17, 80, 3, C_DARK);
	n = life(p);
	gfx_fill(4, y + 17, 80 * n / 100, 3, n > 50 ? C_GREEN : n > 25 ? C_ORANGE : C_RED);
	if (p->shield) {
		n = (int)(80LL * p->shield->life / (p->shield->info->shield + 1)) + 1;
		gfx_fill(4, y + 15, n, 2, SC_ACCESSORY_SHIELD_IS_FORCE(p->shield->info) ? RGB(255, 80, 255)
			: SC_ACCESSORY_SHIELD_IS_MAGNETIC(p->shield->info) ? C_ORANGE : C_WHITE);
	}

	n = p->turret > 90 ? 180 - p->turret : p->turret;
	snprintf(s, sizeof(s), "%c%2d" DEGREE "%c", p->turret > 90 ? '<' : ' ', n, p->turret < 90 ? '>' : ' ');
	gfx_text(f, 92, y + 5, C_WHITE, s);

	snprintf(s, sizeof(s), "%d", p->power);
	gfx_right(f, 176, y + 3, C_WHITE, s);
	gfx_text(&font_small, 180, y + 5, C_GREY, "power");
	gfx_fill(142, y + 17, 68, 3, C_DARK);
	gfx_fill(142, y + 17, 68 * p->power / SC_PLAYER_MAX_POWER, 3, C_ORANGE);

	if (in_flight && !has_turn()) gfx_text(f, 222, y + 5, C_YELLOW, in_flight);
	else if (p->selweapon) {
		x = gfx_text(f, 222, y + 5, C_YELLOW, p->selweapon->name);
		if (!SC_WEAPON_IS_INFINITE(p->selweapon)) gfx_text(f, x + 8, y + 5, C_CYAN, play_weapon_count(p));
	}
	wind_arrow(448, y + 2);
}

// ---- over the battlefield ------------------------------------------------------------------------------------------------

static void mark_above(int x, int y, int player)
{
	char s[12];
	int i;

	for (i = 0; i < 6; i++) gfx_fill(x - i, 1 + i, 2 * i + 1, 1, player_color[player]);
	snprintf(s, sizeof(s), "%d", y - FIELD_H);
	gfx_shadow(&font_small, x - gfx_width(&font_small, s) / 2, 9, C_WHITE, s);
}

static void speech(const sc_player *p, const char *s, rgb c)
{
	const struct font *f = &font_normal;
	int cols = 26, lines = 0, width = 0, x, y;
	const char *from[8];
	int len[8];

	while (*s && lines < 8) {
		int n = strlen(s);

		if (n > cols) {
			for (n = cols; n > 0 && s[n] != ' '; n--) { }
			if (!n) n = cols;
		}
		from[lines] = s;
		len[lines++] = n;
		if (n > width) width = n;
		for (s += n; *s == ' '; s++) { }
	}
	width *= f->w;
	x = p->x - width / 2;
	if (x > SCREEN_W - width - 4) x = SCREEN_W - width - 4;
	if (x < 4) x = 4;
	y = FIELD_H - p->y - 24 - lines * 14;
	if (y < 4) y = 4;
	gfx_shade(x - 3, y - 2, width + 6, lines * 14 + 2);
	for (int i = 0; i < lines; i++) gfx_textn(f, x, y + i * 14, c, from[i], len[i]);
}

// The barrel is a few dots long. This goes on from its end, longer for more
// power, and straight on: what gravity and wind make of it is for the player.
static void pointer(const sc_player *p)
{
	double c = cos(p->turret * M_PI / 180), s = sin(p->turret * M_PI / 180);
	int i, n = 4 + p->power * 8 / SC_PLAYER_MAX_POWER;

	for (i = 0; i < n; i++) {
		int d = p->tank->turretradius + 4 + 6 * i;
		int x = p->x + (int)rint(d * c), y = FIELD_H - 1 - p->y - (int)rint(d * s);

		if (y < 1 || y > FIELD_H - 3) continue;
		gfx_fill(x - 1, y - 1, 4, 4, C_BLACK);
		gfx_fill(x, y, 2, 2, C_WHITE);
	}
}

void play_overlay(void)
{
	const sc_player *p = aiming();
	int i, y;

	if (SC_STATE_IS_ROUND(game->game)) {
		for (i = 0; i < game->numplayers; i++) {
			const sc_player *q = game->players[i];
			int n = life(q);

			if (q->dead || n >= 100) continue;
			y = FIELD_H - q->y - q->tank->turretradius - 7;
			gfx_fill(q->x - 10, y - 1, 21, 4, C_BLACK);
			gfx_fill(q->x - 9, y, 19 * n / 100 + (n > 0), 2, n > 50 ? C_GREEN : n > 25 ? C_ORANGE : C_RED);
		}
		window_above(mark_above);
	}
	if (p) {
		int ms = (int)((backend_usec() - turn_at) / 1000), up = ms / 150 % 4;

		// whose turn it is, and then where the gun points
		if (pager_line && (touched || ms >= 2500)) pointer(p);
		else {
			if (up == 3) up = 1;
			y = FIELD_H - p->y - p->tank->turretradius - 18 - up;
			if (y < 2) y = 2;
			for (i = 0; i < 6; i++) gfx_fill(p->x - 5 + i, y + i, 11 - 2 * i, 1, player_color[p->index]);
		}
		if (ms < 2500 && !ui_depth()) {
			char s[60];

			snprintf(s, sizeof(s), humans() > 1 ? "%s, your turn" : "Your turn", p->name);
			gfx_shadow(&font_big, SCREEN_W / 2 - gfx_width(&font_big, s) / 2, 10, player_color[p->index], s);
		}
	}
	if (talk.p) speech(talk.p, talk.s, player_color[talk.p->index]);
	if (message[0]) gfx_shadow(&font_normal, SCREEN_W / 2 - gfx_width(&font_normal, message) / 2, 6, C_WHITE, message);
	if (play_speed() > 1) gfx_shadow(&font_big, SCREEN_W - 28, 4, C_YELLOW, ">>");
}
