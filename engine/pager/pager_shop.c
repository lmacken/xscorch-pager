// pager_shop.c - the shop, what is asked before a round, and the scores after it
//
// In place of sgtk/sinventory-gtk.c, sautodef-gtk.c, slottery-gtk.c and
// send-gtk.c of xscorch.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 only; see COPYING.

#include <stdio.h>
#include <string.h>

#include <sai/sai.h>
#include <sgame/saccessory.h>
#include <sgame/sconfig.h>
#include <sgame/seconomy.h>
#include <sgame/sgame.h>
#include <sgame/sinventory.h>
#include <sgame/splayer.h>
#include <sgame/spreround.h>
#include <sgame/sshield.h>
#include <sgame/sstate.h>
#include <sgame/sweapon.h>
#include <sgame/swindow.h>

#include "pager.h"
#include "pager_gfx.h"
#include "pager_window.h"

#define C_PAGE RGB(8, 10, 24)

static const char *dollars(int n, int sign)
{
	static char s[2][20];
	static int which;

	which = !which;
	snprintf(s[which], sizeof(s[0]), "%s$%d", n < 0 ? "-" : sign ? "+" : "", n < 0 ? -n : n);
	return s[which];
}

static int humans(void)
{
	int i, n = 0;

	for (i = 0; i < game->numplayers; i++) n += game->players[i]->aitype == SC_AI_HUMAN;
	return n;
}

// a text in lines of so many letters
static int paragraph(const struct font *f, int x, int y, int cols, rgb c, const char *s)
{
	while (s && *s) {
		int n = strlen(s);

		if (n > cols) {
			for (n = cols; n > 0 && s[n] != ' '; n--) { }
			if (!n) n = cols;
		}
		gfx_textn(f, x, y, c, s, n);
		s += n;
		while (*s == ' ') s++;
		y += f->h + 1;
	}
	return y;
}

// ---- the shop ---------------------------------------------------------------------------------

static sc_player *buyer;
static int gear, at[2], top[2];                 // which of the two lists, and where in it
static int veiled;                              // the Pager is being passed on
static int spent;

struct ware { sc_weapon_info *w; sc_accessory_info *a; const char *name, *about; int price, bundle, have; };
#define WARES 80
static struct ware wares[WARES];
static int nwares;

static void stock(void)
{
	int i, n;

	nwares = 0;
	if (!gear) {
		sc_weapon_info *w = sc_weapon_first(game->weapons, SC_WEAPON_LIMIT_ALL);

		n = sc_weapon_count(game->weapons, SC_WEAPON_LIMIT_ALL);
		for (i = 0; i < n && w && nwares < WARES; i++, w = sc_weapon_next(game->weapons, w, SC_WEAPON_LIMIT_ALL))
			if (!SC_WEAPON_IS_INFINITE(w))
				wares[nwares++] = (struct ware){ w, NULL, w->name, w->description, w->price, w->bundle, w->inventories[buyer->index] };
	} else {
		sc_accessory_info *a = sc_accessory_first(game->accessories, SC_ACCESSORY_LIMIT_ALL);

		n = sc_accessory_count(game->accessories, SC_ACCESSORY_LIMIT_ALL);
		for (i = 0; i < n && a && nwares < WARES; i++, a = sc_accessory_next(game->accessories, a, SC_ACCESSORY_LIMIT_ALL))
			// (triggers do nothing for shells that do not tunnel)
			if (!SC_ACCESSORY_IS_INFINITE(a) && (!SC_ACCESSORY_IS_TRIGGER(a) || game->weapons->tunneling))
				wares[nwares++] = (struct ware){ NULL, a, a->name, a->description, a->price, a->bundle, a->inventories[buyer->index] };
	}
	// with nearly as many as one can have, there is only a part of the bundle (sinventory.c)
	for (i = 0; i < nwares; i++) {
		int room = SC_INVENTORY_MAX_ITEMS - wares[i].have;

		if (room <= 0 || room >= wares[i].bundle) continue;
		wares[i].price = wares[i].price / wares[i].bundle * room * SC_ECONOMY_SPLIT_MARKUP;
		wares[i].bundle = room;
	}
	if (at[gear] >= nwares) at[gear] = nwares ? nwares - 1 : 0;
}

static int can_buy(const struct ware *w)
{
	return w->w ? sc_inventory_can_buy_weapon(buyer, w->w, SC_INVENTORY_INFINITE)
	            : sc_inventory_can_buy_accessory(buyer, w->a, SC_INVENTORY_INFINITE);
}

static int can_sell(const struct ware *w)
{
	return w->w ? sc_inventory_can_sell_weapon(buyer, w->w) : sc_inventory_can_sell_accessory(buyer, w->a);
}

#define SHOP_ROWS 11

static void shop_draw(void)
{
	const struct font *f = &font_normal;
	int i, y, *t = &top[gear], sel = at[gear];
	char s[80];

	gfx_fill(0, 0, SCREEN_W, SCREEN_H, C_PAGE);
	if (veiled) {
		gfx_center(&font_normal, SCREEN_W / 2, 66, C_GREY, "Pass the Pager to");
		gfx_center(&font_big, SCREEN_W / 2, 90, player_color[buyer->index], buyer->name);
		gfx_center(&font_normal, SCREEN_W / 2, 130, C_GREEN, "Green: here I am");
		return;
	}
	gfx_text(&font_big, 12, 4, player_color[buyer->index], buyer->name);
	gfx_text(f, 150, 9, gear ? C_GREY : C_YELLOW, "Weapons");
	gfx_text(f, 220, 9, gear ? C_YELLOW : C_GREY, "Gear");
	gfx_right(&font_big, SCREEN_W - 12, 4, buyer->money < 0 ? C_RED : C_GREEN, dollars(buyer->money, 0));
	gfx_fill(12, 26, SCREEN_W - 24, 1, C_DARK);

	stock();
	if (sel < *t) *t = sel;
	if (sel >= *t + SHOP_ROWS) *t = sel - SHOP_ROWS + 1;
	for (i = *t, y = 32; i < nwares && i < *t + SHOP_ROWS; i++, y += f->h + 1) {
		const struct ware *w = &wares[i];
		int buy = can_buy(w);
		rgb c = i == sel ? C_YELLOW : buy ? C_WHITE : w->have ? C_GREY : C_DARK;

		if (i == sel) gfx_fill(8, y - 1, 296, f->h + 1, RGB(40, 70, 130));
		gfx_text(f, 12, y, c, w->name);
		snprintf(s, sizeof(s), "$%d", w->price);
		gfx_right(f, 248, y, i == sel ? C_YELLOW : buy ? C_GREEN : C_DARK, s);
		if (w->have) {
			snprintf(s, sizeof(s), "%d", w->have);
			gfx_right(f, 300, y, i == sel ? C_YELLOW : C_CYAN, s);
		}
	}
	if (*t) gfx_text(f, 306, 32, C_GREY, "^");
	if (*t + SHOP_ROWS < nwares) gfx_text(f, 306, 32 + (SHOP_ROWS - 1) * (f->h + 1), C_GREY, "v");

	gfx_fill(316, 32, 1, 154, C_DARK);
	if (nwares) {
		const struct ware *w = &wares[sel];

		y = paragraph(f, 324, 34, 18, C_ORANGE, w->name) + 4;
		y = paragraph(&font_small, 324, y, 25, C_WHITE, w->about) + 4;
		if (w->w && w->w->radius) {
			snprintf(s, sizeof(s), "%d dots wide", (int)(2 * w->w->radius * game->weapons->scaling));
			gfx_text(&font_small, 324, y, C_GREY, s);
		}
		if (w->a && w->a->shield) {
			snprintf(s, sizeof(s), "holds %d", w->a->shield);
			gfx_text(&font_small, 324, y, C_GREY, s);
		}
		snprintf(s, sizeof(s), "%d for $%d", w->bundle, w->price);
		gfx_text(f, 324, 156, can_buy(w) ? C_GREEN : C_RED, s);
		snprintf(s, sizeof(s), "you have %d", w->have);
		gfx_text(f, 324, 171, C_CYAN, s);
	}

	gfx_fill(12, 189, SCREEN_W - 24, 1, C_DARK);
	i = gfx_text(f, 12, 194, C_GREEN, "Green");
	i = gfx_text(f, i, 194, C_WHITE, "/Right: buy  Left: sell  ");
	i = gfx_text(f, i, 194, C_YELLOW, "Power");
	i = gfx_text(f, i, 194, C_WHITE, gear ? ": weapons" : ": gear");
	i = gfx_text(f, i + 16, 194, C_RED, "Red");
	gfx_text(f, i, 194, C_WHITE, ": done");
	snprintf(s, sizeof(s), "Round %d of %d", game->curround + 2, game->numrounds);
	gfx_text(&font_small, 12, 209, C_DARK, s);
}

static void shop_done(void)
{
	ui_close();
	sc_status_message(game->window, "");
	sc_game_set_state_asap(game->game, SC_STATE_INVENTORY_PL_DONE);
}

static void shop_key(int b, int repeat)
{
	int ok = 0;

	if (veiled) {
		if (b == PB_GREEN && !repeat) {
			veiled = 0;
			sound_fx(FX_CLICK);
		}
		return;
	}
	stock();
	switch (b) {
	case PB_UP:
	case PB_DOWN:
		if (nwares) at[gear] = (at[gear] + nwares + (b == PB_UP ? -1 : 1)) % nwares;
		sound_fx(FX_TICK);
		break;
	case PB_POWER:
		if (repeat) break;
		gear = !gear;
		sound_fx(FX_CLICK);
		break;
	case PB_GREEN:
	case PB_RIGHT:
		if (nwares && can_buy(&wares[at[gear]]))
			ok = wares[at[gear]].w ? sc_inventory_buy_weapon(buyer, wares[at[gear]].w)
				: sc_inventory_buy_accessory(buyer, wares[at[gear]].a);
		spent |= ok;
		if (ok || !repeat) sound_fx(ok ? FX_BUY : FX_NO);
		break;
	case PB_LEFT:
		if (nwares && can_sell(&wares[at[gear]]))
			ok = wares[at[gear]].w ? sc_inventory_sell_weapon(buyer, wares[at[gear]].w)
				: sc_inventory_sell_accessory(buyer, wares[at[gear]].a);
		if (ok || !repeat) sound_fx(ok ? FX_SELL : FX_NO);
		break;
	case PB_RED:
		if (repeat) break;
		sound_fx(FX_CLICK);
		if (spent) shop_done();
		else ui_ask("To battle", "Leave the shop without buying anything?", "yes", shop_done);
		break;
	}
}

static const struct screen shop_screen = { shop_key, shop_draw, 1, 0 };

void sc_window_inventory(sc_window *w, sc_player *p)
{
	(void)w;
	buyer = p;
	gear = spent = 0;
	at[0] = at[1] = top[0] = top[1] = 0;
	veiled = humans() > 1;
	input_forget();
	ui_open(&shop_screen);
}

// ---- auto defense: what it does by itself when the round begins ----------------------------------------

static sc_player *defended;
static int shield_at;
static unsigned char triggers;
static sc_accessory_info *shields[16];
static int nshields;

static const char *show_shield(int line)
{
	static char s[40];

	(void)line;
	if (!shield_at) return "none";
	snprintf(s, sizeof(s), "%s (%d)", shields[shield_at - 1]->name, shields[shield_at - 1]->inventories[defended->index]);
	return s;
}

static struct item defense_items[] = {
	{ I_INT, "Raise a shield", &shield_at, 0, 0, 1, .show = show_shield },
	{ I_BOOL, "Contact triggers", &triggers },
};
static struct list defense_list = { defense_items, 2, 0, 0 };

static void defense_draw(void)
{
	gfx_box(60, 40, 360, 104);
	gfx_text(&font_big, 74, 46, player_color[defended->index], defended->name);
	gfx_right(&font_normal, 406, 50, C_GREY, "Auto Defense");
	list_draw(&defense_list, 70, 78, 340, 2);
	gfx_text(&font_normal, 74, 122, C_GREEN, "Green");
	gfx_text(&font_normal, 74 + 48, 122, C_WHITE, "to battle");
}

static void defense_key(int b, int repeat)
{
	sc_auto_def_set set = { NULL, shield_at ? shields[shield_at - 1] : NULL, 0, triggers };

	if (b <= PB_RIGHT) {
		list_key(&defense_list, b, repeat);
		return;
	}
	if (repeat || b == PB_POWER) return;
	sound_fx(FX_CLICK);
	sc_autodef_activate(game, defended, &set);
	ui_close();
	sc_status_message(game->window, "");
	sc_game_set_state_asap(game->game, SC_STATE_AUTO_DEFENSE_LOOP);
}

static const struct screen defense_screen = { defense_key, defense_draw, 0, 0 };

void sc_window_auto_defense(sc_window *w, sc_player *p)
{
	int i, n = sc_accessory_count(game->accessories, SC_ACCESSORY_LIMIT_ALL);
	sc_accessory_info *a = sc_accessory_first(game->accessories, SC_ACCESSORY_LIMIT_ALL);

	(void)w;
	defended = p;
	nshields = shield_at = 0;
	for (i = 0; i < n && a && nshields < 16; i++, a = sc_accessory_next(game->accessories, a, SC_ACCESSORY_LIMIT_ALL))
		if (SC_ACCESSORY_IS_SHIELD(a) && a->inventories[p->index] > 0) shields[nshields++] = a;
	defense_items[0].max = nshields;
	for (i = 0; i < nshields; i++)
		if (shields[i] == sc_shield_find_best(game, p)) shield_at = i + 1;
	triggers = p->contacttriggers;
	defense_list.at = 0;
	input_forget();
	ui_open(&defense_screen);
}

// ---- the lottery -----------------------------------------------------------------------------------------------

static int show_stake;
static uint64_t opened;

static void lottery_draw(void)
{
	const sc_lottery *l = game->lottery;
	char s[80];

	gfx_box(80, 50, 320, 90);
	gfx_center(&font_big, SCREEN_W / 2, 56, C_YELLOW, "Lottery");
	snprintf(s, sizeof(s), "%s has won!", l->winner->name);
	gfx_center(&font_normal, SCREEN_W / 2, 84, player_color[l->winner->index], s);
	if (show_stake) {
		snprintf(s, sizeof(s), "%d x %s", l->stake->bundle, l->stake->name);
		gfx_center(&font_normal, SCREEN_W / 2, 100, C_WHITE, s);
	}
	gfx_center(&font_normal, SCREEN_W / 2, 120, C_GREEN, "Green");
}

static void lottery_key(int b, int repeat)
{
	if (repeat || (b != PB_GREEN && b != PB_RED)) return;
	sound_fx(FX_CLICK);
	ui_close();
	sc_game_set_state_asap(game->game, SC_STATE_TURN_BEGIN);
}

static const struct screen lottery_screen = { lottery_key, lottery_draw, 0, 0 };

void sc_window_lottery_result(sc_window *w, bool showstake)
{
	(void)w;
	show_stake = showstake;
	input_forget();
	opened = backend_usec();
	ui_open(&lottery_screen);
}

// ---- the scores ---------------------------------------------------------------------------------------------------

static int final;                               // the game is over, and not only a round
static int looking;                             // or neither: somebody wants to know

static void score_draw(void)
{
	static const struct { const char *s; int x; } heads[] = {
		{ "won", 214 }, { "kills", 262 }, { "self", 306 }, { "money", 386 }, { "round", 462 }
	};
	const sc_player *order[SC_MAX_PLAYERS];
	int i, j, y = 50, h = game->numplayers * 14;
	char s[80];

	for (i = 0; i < game->numplayers; i++) {
		const sc_player *p = game->players[i];

		for (j = i; j > 0; j--) {
			const sc_player *q = order[j - 1];

			if (q->numwins > p->numwins || (q->numwins == p->numwins && (q->kills - q->suicides > p->kills - p->suicides ||
			    (q->kills - q->suicides == p->kills - p->suicides && q->money >= p->money)))) break;
			order[j] = q;
		}
		order[j] = p;
	}
	gfx_box(6, 2, SCREEN_W - 12, 52 + h + 24);
	if (final) {
		snprintf(s, sizeof(s), "%s wins the game!", order[0]->name);
		gfx_center(&font_big, SCREEN_W / 2, 6, player_color[order[0]->index], s);
	} else {
		snprintf(s, sizeof(s), looking ? "Round %d of %d" : "End of round %d of %d", game->curround + 1, game->numrounds);
		gfx_center(&font_big, SCREEN_W / 2, 6, C_YELLOW, s);
	}
	for (i = 0; i < 5; i++) gfx_right(&font_small, heads[i].x, 34, C_GREY, heads[i].s);
	for (i = 0; i < game->numplayers; i++, y += 14) {
		const sc_player *p = order[i];
		int earned = p->money - p->oldmoney;
		rgb c = player_color[p->index];

		gfx_text(&font_normal, 14, y, c, p->name);
		gfx_text(&font_small, 100, y + 2, C_GREY, sc_ai_name(p->aitype));
		snprintf(s, sizeof(s), "%d", p->numwins);
		gfx_right(&font_normal, heads[0].x, y, C_WHITE, s);
		snprintf(s, sizeof(s), "%d", p->kills);
		gfx_right(&font_normal, heads[1].x, y, C_WHITE, s);
		snprintf(s, sizeof(s), "%d", p->suicides);
		gfx_right(&font_normal, heads[2].x, y, C_WHITE, s);
		gfx_right(&font_normal, heads[3].x, y, C_WHITE, dollars(p->money, 0));
		gfx_right(&font_normal, heads[4].x, y, earned < 0 ? C_RED : C_GREEN, dollars(earned, 1));
	}
	gfx_center(&font_normal, SCREEN_W / 2, y + 6, C_GREEN, "Green");
}

static void score_key(int b, int repeat)
{
	if (repeat || (b != PB_GREEN && b != PB_RED)) return;
	// (not by a button that was meant for the battle)
	if (!looking && backend_usec() - opened < 700000) return;
	sound_fx(FX_CLICK);
	ui_close();
	if (!looking) sc_game_unpause(game, game->game);
}

static const struct screen score_screen = { score_key, score_draw, 0, 1 };

static void score_open(int over, int look)
{
	final = over;
	looking = look;
	opened = backend_usec();
	input_forget();
	ui_open(&score_screen);
}

void shop_scores(void) { score_open(0, 1); }
void sc_window_paint_end_round(sc_window *w) { (void)w; score_open(0, 0); }
void sc_window_paint_end_game(sc_window *w) { (void)w; score_open(1, 0); }

// the tests: with nobody there to press a button, these go on by themselves
void shop_run(void)
{
	if (pager_autoplay && ui_depth() && backend_usec() - opened > 1500000) ui_key(PB_GREEN, 0);
}
