// pager_menu.c - the main menu and the settings
//
// The settings are xscorch's (sgtk/smainmenu-gtk.c and the dialogs it opens),
// without those that do nothing in it yet and those that a small screen has no
// use for. They are kept in the file "settings/config" beside the program.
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
#include <sgame/sland.h>
#include <sgame/sphysics.h>
#include <sgame/splayer.h>
#include <sgame/sregistry.h>
#include <sgame/sstate.h>
#include <sgame/stankpro.h>
#include <sgame/sweapon.h>
#include <sgame/swindow.h>

#include "pager.h"
#include "pager_gfx.h"
#include "pager_window.h"

#define COUNT(a) ((int)(sizeof(a) / sizeof(*(a))))

// xscorch grew up on a field of 800x600. For one of 480x200, explosions are half
// as wide, and things fall faster, so that a shot at full power still goes well
// past the other end of the field.
#define BLAST   0.5
#define GRAVITY 0.83
#define WIND    0.08

// ---- the settings when there is no file -------------------------------------------------------

void menu_defaults(sc_config *c)
{
	static const char *const names[SC_MAX_PLAYERS] = {
		"You", "Newton", "Kepler", "Hooke", "Pascal", "Euler", "Gauss", "Galileo", "Noether", "Curie"
	};
	static const sc_ai_type types[SC_MAX_PLAYERS] = {
		SC_AI_HUMAN, SC_AI_SHOOTER, SC_AI_CHOOSER, SC_AI_MORON, SC_AI_SPREADER,
		SC_AI_SHOOTER, SC_AI_CHOOSER, SC_AI_CALCULATER, SC_AI_SPREADER, SC_AI_ANNIHILATER
	};
	int i;

	c->numplayers = 4;
	c->numrounds = 5;
	for (i = 0; i < SC_MAX_PLAYERS; i++) {
		snprintf(c->players[i]->name, SC_PLAYER_NAME_LENGTH, "%s", names[i]);
		c->players[i]->aitype = types[i];
		c->players[i]->tank = sc_tank_profile_lookup(c->tanks, 0);
	}

	c->options.mode = SC_CONFIG_MODE_SEQUENTIAL;
	c->options.team = SC_CONFIG_TEAM_NONE;
	c->options.order = SC_CONFIG_ORDER_RANDOM;
	c->options.talk = SC_CONFIG_TALK_ALL;
	c->options.talkprob = 20;
	c->options.interleave = false;
	c->graphics.gfxdither = true;
	c->graphics.gfxanimate = true;
	c->graphics.gfxfast = false;
	c->graphics.gfxcompfast = false;

	c->weapons->armslevel = c->accessories->armslevel = SC_ARMS_LEVEL_DEF;
	c->weapons->uselessitems = c->accessories->uselessitems = false;
	c->weapons->bombiconsize = 3;
	c->weapons->tunneling = false;
	c->weapons->scaling = BLAST;
	c->weapons->tracepaths = true;

	c->economics->interestrate = SC_ECONOMY_DEF_INTEREST;
	c->economics->dynamicinterest = false;
	c->economics->initialcash = SC_ECONOMY_DEF_CASH;
	c->economics->computersbuy = true;
	c->economics->computersaggressive = false;
	c->economics->freemarket = false;
	c->economics->lottery = false;
	c->economics->debts = false;
	c->economics->scoringname[0] = '\0';

	c->physics->airviscosity = 0;
	c->physics->gravity = GRAVITY;
	c->physics->damping = SC_TRAJ_TUNNEL_DAMPING;
	c->physics->maxwind = WIND;
	c->physics->suspenddirt = 0;
	c->physics->tanksfall = 100;
	c->physics->dynamicwind = true;
	c->physics->bordersextend = SC_PHYSICS_BORDERS_DEF;
	c->physics->walls = SC_WALL_NONE;

	c->land->sky = SC_SKY_RANDOM;
	c->land->hostileenv = false;
	c->land->bumpiness = SC_LAND_BUMPINESS_DEF;
	c->land->generator = SC_LAND_GEN_RANDOM;

	c->aicontrol->humantargets = false;
	c->aicontrol->allowoffsets = true;
	c->aicontrol->alwaysoffset = false;
	c->aicontrol->enablescan = true;
	c->aicontrol->nobudget = false;

	pager_volume = 3;
	pager_vibration = 1;
	pager_line = 1;
}

// what was read from the file, which somebody may have written by hand
void menu_check(sc_config *c)
{
#define IN(v, least, most) if (!((v) >= (least))) (v) = (least); else if ((v) > (most)) (v) = (most)
	int i;

	IN(c->numplayers, 2, SC_MAX_PLAYERS);
	IN(c->numrounds, 1, 99);
	for (i = 0; i < SC_MAX_PLAYERS; i++) {
		char *n = c->players[i]->name;

		if (c->players[i]->aitype == SC_AI_NETWORK) c->players[i]->aitype = SC_AI_SHOOTER;
		if (!*n) snprintf(n, SC_PLAYER_NAME_LENGTH, "Player %d", i + 1);
		for (; *n; n++) if (*n < 32 || *n > 126) *n = '?';
	}
	IN(c->options.talkprob, 0, 100);
	IN(c->weapons->armslevel, 0, SC_ARMS_LEVEL_MAX);
	IN(c->weapons->bombiconsize, 1, 6);
	IN(c->weapons->scaling, BLAST / 4, BLAST * 2);
	c->accessories->armslevel = c->weapons->armslevel;
	c->accessories->uselessitems = c->weapons->uselessitems;
	IN(c->economics->interestrate, 0, 1);
	if (*c->economics->scoringname && !sc_scoring_lookup_by_name(c->economics, c->economics->scoringname))
		c->economics->scoringname[0] = '\0';
	IN(c->economics->initialcash, 0, 10000000);
	// (as far as the menu goes: what it can set has to be there the next time)
	IN(c->physics->gravity, GRAVITY / 4, GRAVITY * 3);
	IN(c->physics->maxwind, 0, WIND * 5);
	IN(c->physics->airviscosity, 0, SC_PHYSICS_VISCOUS_MAX);
	IN(c->physics->damping, 0, 1);
	if (c->physics->walls == SC_WALL_RANDOM) c->physics->walls = SC_WALL_NONE;
	c->physics->bordersextend = SC_PHYSICS_BORDERS_DEF;     // (it is in no menu, and once was saved wrong)
	IN(c->land->bumpiness, 0, 100);
	IN(pager_volume, 0, 4);
	pager_vibration = !!pager_vibration;
	pager_line = !!pager_line;
#undef IN
}

// ---- a page of settings ------------------------------------------------------------------------------

static const struct page { const char *title; struct list *list; } *page;

static void page_draw(void)
{
	gfx_fill(0, 0, SCREEN_W, SCREEN_H, RGB(8, 10, 24));
	gfx_text(&font_big, 12, 6, C_ORANGE, page->title);
	gfx_fill(12, 28, SCREEN_W - 24, 1, C_DARK);
	list_draw(page->list, 12, 34, SCREEN_W - 24, 11);
	gfx_fill(12, 190, SCREEN_W - 24, 1, C_DARK);
	gfx_text(&font_small, 16, 194, C_GREY, list_help(page->list));
	gfx_text(&font_small, 16, 207, C_DARK, "D-pad: choose and change    Green: take    Red: back");
}

static void page_key(int b, int repeat)
{
	if (b != PB_RED) list_key(page->list, b, repeat);
	else if (!repeat) {
		sound_fx(FX_CLICK);
		pager_save();
		ui_close();
	}
}

static const struct screen page_screen = { page_key, page_draw, 1, 0 };

static void open_page(const struct page *p)
{
	page = p;
	p->list->at = p->list->top = 0;
	ui_open(&page_screen);
}

// ---- a name, letter by letter ---------------------------------------------------------------------------

#define NAME_LEN 10
static const char letters[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-!";
static char name[NAME_LEN + 1];
static int name_at, who;

static void name_draw(void)
{
	int x = SCREEN_W / 2 - NAME_LEN * 10, y = 90;

	gfx_fill(x - 40, y - 40, NAME_LEN * 20 + 80, 110, RGB(8, 10, 24));
	gfx_frame(x - 40, y - 40, NAME_LEN * 20 + 80, 110, C_GREY);
	gfx_center(&font_normal, SCREEN_W / 2, y - 32, C_GREY, "Name");
	for (int i = 0; i < NAME_LEN; i++) {
		if (i == name_at) gfx_fill(x + i * 20 - 2, y - 2, 18, 26, RGB(40, 70, 130));
		gfx_textn(&font_big, x + i * 20 + 2, y, i == name_at ? C_YELLOW : C_WHITE, name + i, 1);
		gfx_fill(x + i * 20, y + 22, 14, 1, C_GREY);
	}
	gfx_center(&font_small, SCREEN_W / 2, y + 36, C_GREY, "up, down: the letter   left, right: which");
	gfx_center(&font_small, SCREEN_W / 2, y + 50, C_GREY, "Green: done   Red: as it was");
}

static void name_key(int b, int repeat)
{
	const char *at = strchr(letters, name[name_at]);
	int n = COUNT(letters) - 1, i = at ? (int)(at - letters) : 0;

	switch (b) {
	case PB_UP:    name[name_at] = letters[(i + 1) % n]; break;
	case PB_DOWN:  name[name_at] = letters[(i + n - 1) % n]; break;
	case PB_LEFT:  if (name_at) name_at--; break;
	case PB_RIGHT: if (name_at < NAME_LEN - 1) name_at++; break;
	case PB_GREEN:
	case PB_RED:
		if (repeat) return;
		if (b == PB_GREEN) {
			for (i = NAME_LEN; i > 0 && name[i - 1] == ' '; i--) { }
			if (i) snprintf(game->players[who]->name, SC_PLAYER_NAME_LENGTH, "%.*s", i, name);
		}
		ui_close();
		break;
	}
	sound_fx(b <= PB_RIGHT ? FX_TICK : FX_CLICK);
}

static const struct screen name_screen = { name_key, name_draw, 0, 0 };

static void edit_name(int line)
{
	(void)line;
	snprintf(name, sizeof(name), "%-*.*s", NAME_LEN, NAME_LEN, game->players[who]->name);
	name_at = 0;
	ui_open(&name_screen);
}

// ---- one player --------------------------------------------------------------------------------------------

static unsigned int ai_type;
static int tank_at;

static const char *show_name(int line) { (void)line; return game->players[who]->name; }
static const char *show_tank(int line) { (void)line; return game->players[who]->tank->name; }

static void set_player(int line)
{
	(void)line;
	game->players[who]->aitype = ai_type;
	game->players[who]->tank = sc_tank_profile_lookup(game->tanks, tank_at);
}

static struct item one_items[] = {
	{ I_ACTION, "Name", .go = edit_name, .show = show_name, .help = "Green: write another" },
	{ I_CHOICE, "Played by", &ai_type, .go = set_player,
		.help = "Human, or a computer: from Moron up to Annihilater" },
	{ I_INT, "Tank", &tank_at, 0, 0, 1, .go = set_player, .show = show_tank },
};
static struct list one_list = { one_items, COUNT(one_items), 0, 0 };

static void one_draw(void)
{
	const sc_player *p = game->players[who];
	const sc_tank_profile *t = p->tank;
	char s[60];
	int x, y;

	gfx_fill(0, 0, SCREEN_W, SCREEN_H, RGB(8, 10, 24));
	gfx_text(&font_big, 12, 6, player_color[who], p->name);
	gfx_fill(12, 28, SCREEN_W - 24, 1, C_DARK);
	list_draw(&one_list, 12, 34, SCREEN_W - 24, 3);
	for (y = 0; y <= t->radius; y++)
		for (x = 0; x < 2 * t->radius + 1; x++)
			if (t->data[y * (2 * t->radius + 1) + x] != SC_TANK_PROFILE_CLEAR)
				gfx_fill(40 + x * 5, 100 + y * 5, 5, 5, player_color[who]);
	snprintf(s, sizeof(s), "armor %d %%", t->hardness);
	gfx_text(&font_normal, 190, 106, C_WHITE, s);
	snprintf(s, sizeof(s), t->mobile ? "drives, %d %% as far on its fuel" : "cannot drive", t->efficiency);
	gfx_text(&font_normal, 190, 122, C_WHITE, s);
	gfx_text(&font_small, 16, 194, C_GREY, list_help(&one_list));
	gfx_text(&font_small, 16, 207, C_DARK, "D-pad: choose and change    Green: take    Red: back");
}

static void one_key(int b, int repeat)
{
	if (b != PB_RED) list_key(&one_list, b, repeat);
	else if (!repeat) {
		sound_fx(FX_CLICK);
		ui_close();
	}
}

static const struct screen one_screen = { one_key, one_draw, 1, 0 };

// ---- all of them ---------------------------------------------------------------------------------------------

#define FIRST 2                         // lines before the first player's
static struct item players_items[FIRST + SC_MAX_PLAYERS];
static struct list players_list = { players_items, 0, 0, 0 };
static const struct page players_page = { "Players", &players_list };

static const char *show_player(int line)
{
	static char s[60];
	const sc_player *p = game->players[line - FIRST];

	snprintf(s, sizeof(s), "%s, %s", sc_ai_name(p->aitype), p->tank->name);
	return s;
}

static void open_player(int line)
{
	who = line - FIRST;
	ai_type = game->players[who]->aitype;
	tank_at = sc_tank_profile_index_of(game->tanks, game->players[who]->tank);
	one_items[2].max = sc_tank_profile_size(game->tanks) - 1;
	one_list.at = one_list.top = 0;
	ui_open(&one_screen);
}

static void set_count(int line)
{
	(void)line;
	players_list.n = FIRST + game->numplayers;
}

static void open_players(int line)
{
	int i;

	players_items[0] = (struct item){ I_INT, "How many", &game->numplayers, 2, SC_MAX_PLAYERS, 1, .go = set_count,
		.help = "Up to ten, and any of them by hand: pass the Pager round" };
	players_items[1] = (struct item){ I_INT, "Rounds", &game->numrounds, 1, 50, 1 };
	for (i = 0; i < SC_MAX_PLAYERS; i++)
		players_items[FIRST + i] = (struct item){ I_ACTION, game->players[i]->name, .go = open_player,
			.show = show_player, .help = "Green: name, who plays, and which tank", .color = player_color[i] };
	set_count(line);
	open_page(&players_page);
}

// ---- the other pages --------------------------------------------------------------------------------------------

static int blast, gravity, wind, scoring;       // percent of what is usual; which one
static const char *scoring_names[16];
static unsigned int scoring_types[16];

static const char *percent(int line);
static void set_battle(int line)
{
	(void)line;
	game->weapons->scaling = BLAST * blast / 100;
	game->accessories->armslevel = game->weapons->armslevel;
	game->accessories->uselessitems = game->weapons->uselessitems;
}

static void set_world(int line)
{
	(void)line;
	game->physics->gravity = GRAVITY * gravity / 100;
	game->physics->maxwind = WIND * wind / 100;
}

static void set_scoring(int line)
{
	(void)line;
	snprintf(game->economics->scoringname, SC_ECONOMY_MAX_NAME_LEN, "%s", scoring_names[scoring]);
}

static const char *wall_names[SC_WALL_RANDOM + 2];
static unsigned int wall_types[SC_WALL_RANDOM + 2];
static const char *turn_names[] = { "one by one", "all at once", NULL };
static const char *order_names[] = { "random", "losers first", "winners first", "in rotation", NULL };
static const char *talk_names[] = { "nobody", "computers", "everybody", NULL };

static struct item battle_items[12], world_items[12], money_items[8], ai_items[6], pager_items[4];
static struct list battle_list = { battle_items }, world_list = { world_items }, money_list = { money_items },
	ai_list = { ai_items }, pager_list = { pager_items };
static const struct page battle_page = { "Battle", &battle_list }, world_page = { "World", &world_list },
	money_page = { "Money", &money_list }, ai_page = { "Computers", &ai_list }, pager_page = { "Pager", &pager_list };

static const char *percent(int line)
{
	static char s[20];

	snprintf(s, sizeof(s), "%d %%", *(int *)page->list->items[line].value);
	return s;
}

static const char *cash(int line)
{
	static char s[20];

	(void)line;
	snprintf(s, sizeof(s), "$%d", game->economics->initialcash);
	return s;
}

static const char *show_volume(int line)
{
	static const char *const s[] = { "off", "soft", "medium", "loud", "very loud" };

	(void)line;
	return s[pager_volume];
}

static void try_volume(int line) { (void)line; sound_fx(FX_MEDIUM); }
static void try_motor(int line) { (void)line; if (pager_vibration) backend_vibrate(200); }

static void all_new(void)
{
	menu_defaults(game);
	pager_save();
	while (ui_depth()) ui_close();
	menu_open();
}

static void ask_new(int line)
{
	(void)line;
	ui_ask("All settings", "All settings back to what they were at first, the players too?", "yes", all_new);
}

static int add(struct list *l, struct item it)
{
	((struct item *)l->items)[l->n++] = it;
	return l->n;
}

static void fill_pages(void)
{
	sc_config *c = game;
	sc_scoring_info *info;
	int i, walls;

	battle_list.n = world_list.n = money_list.n = ai_list.n = pager_list.n = 0;
	blast = (int)(c->weapons->scaling / BLAST * 100 + .5);
	gravity = (int)(c->physics->gravity / GRAVITY * 100 + .5);
	wind = (int)(c->physics->maxwind / WIND * 100 + .5);

	add(&battle_list, (struct item){ I_CHOICE, "Turns", &c->options.mode, .names = turn_names, .types = sc_config_mode_types(),
		.help = "All at once: everybody aims, and then all shells fly together" });
	add(&battle_list, (struct item){ I_CHOICE, "Who begins", &c->options.order, .names = order_names, .types = sc_config_order_types() });
	add(&battle_list, (struct item){ I_INT, "Arms level", &c->weapons->armslevel, 0, SC_ARMS_LEVEL_MAX, 1, .go = set_battle,
		.help = "The higher, the more there is in the shop" });
	add(&battle_list, (struct item){ I_INT, "Explosions", &blast, 25, 200, 25, .go = set_battle, .show = percent });
	add(&battle_list, (struct item){ I_BOOL, "Trails", &c->weapons->tracepaths,
		.help = "Smoke where a shell flew stays until that player's next shot" });
	add(&battle_list, (struct item){ I_BOOL, "Shells tunnel", &c->weapons->tunneling,
		.help = "Without a contact trigger, shells go on through dirt" });
	add(&battle_list, (struct item){ I_BOOL, "Useless things", &c->weapons->uselessitems, .go = set_battle,
		.help = "The shop has those as well" });
	add(&battle_list, (struct item){ I_CHOICE, "Who talks", &c->options.talk, .names = talk_names, .types = sc_config_talk_types() });
	add(&battle_list, (struct item){ I_INT, "How often", &c->options.talkprob, 0, 100, 5, .show = percent });

	add(&world_list, (struct item){ I_CHOICE, "Land", &c->land->generator, .names = sc_land_generator_names(), .types = sc_land_generator_types() });
	add(&world_list, (struct item){ I_DOUBLE, "Bumps", &c->land->bumpiness, 0, 10000, 500 });
	add(&world_list, (struct item){ I_CHOICE, "Sky", &c->land->sky, .names = sc_land_sky_names(), .types = sc_land_sky_types() });
	// (all but "random", which xscorch never got to: it is the same as none)
	for (i = walls = 0; sc_physics_wall_names()[i] && walls < COUNT(wall_names) - 1; i++) {
		if (sc_physics_wall_types()[i] == SC_WALL_RANDOM) continue;
		wall_names[walls] = sc_physics_wall_names()[i];
		wall_types[walls++] = sc_physics_wall_types()[i];
	}
	wall_names[walls] = NULL;
	add(&world_list, (struct item){ I_CHOICE, "Walls", &c->physics->walls, .names = wall_names, .types = wall_types,
		.help = "None: shells fly out and may come back. Wraparound: in on the other side" });
	add(&world_list, (struct item){ I_INT, "Gravity", &gravity, 25, 300, 25, .go = set_world, .show = percent });
	add(&world_list, (struct item){ I_DOUBLE, "Air", &c->physics->airviscosity, 0, 20, 1, .help = "What slows a shell down" });
	add(&world_list, (struct item){ I_INT, "Wind, at most", &wind, 0, 500, 25, .go = set_world, .show = percent });
	add(&world_list, (struct item){ I_BOOL, "Wind changes", &c->physics->dynamicwind, .help = "From turn to turn, and not only from round to round" });

	add(&money_list, (struct item){ I_INT, "To begin with", &c->economics->initialcash, 0, SC_ECONOMY_MAX_CASH, 10000, .show = cash });
	add(&money_list, (struct item){ I_DOUBLE, "Interest", &c->economics->interestrate, 0, 30, 1, .help = "On what is not spent, each round" });
	add(&money_list, (struct item){ I_BOOL, "Interest changes", &c->economics->dynamicinterest });
	scoring = 0;
	for (info = sc_registry_find_first(c->economics->registry, c->economics->registryclass, SC_REGISTRY_FORWARD, SC_REGISTRY_TEST_NULL, 0);
	     info && scoring < COUNT(scoring_names) - 1;
	     info = sc_registry_find_next(c->economics->registry, c->economics->registryclass, info->ident, SC_REGISTRY_FORWARD, SC_REGISTRY_TEST_NULL, 0)) {
		scoring_types[scoring] = scoring;
		scoring_names[scoring++] = info->name;
	}
	scoring_names[scoring] = NULL;
	while (scoring > 0 && strcmp(scoring_names[scoring - 1], c->economics->scoringname)) scoring--;
	if (scoring) scoring--;
	if (scoring_names[0])
		add(&money_list, (struct item){ I_CHOICE, "Scoring", &scoring, .names = scoring_names, .types = scoring_types, .go = set_scoring,
			.help = "What there is for a hit, a kill, and being the last" });
	add(&money_list, (struct item){ I_BOOL, "Debts remain", &c->economics->debts, .help = "Or else, whoever owes money begins the next round with none" });
	add(&money_list, (struct item){ I_BOOL, "Lottery", &c->economics->lottery, .help = "Each round, somebody wins a weapon" });
	add(&money_list, (struct item){ I_BOOL, "Computers buy", &c->economics->computersbuy });
	add(&money_list, (struct item){ I_BOOL, "... all they can", &c->economics->computersaggressive });

	add(&ai_list, (struct item){ I_BOOL, "After humans first", &c->aicontrol->humantargets });
	add(&ai_list, (struct item){ I_BOOL, "Aim beside shields", &c->aicontrol->allowoffsets });
	add(&ai_list, (struct item){ I_BOOL, "... always", &c->aicontrol->alwaysoffset });
	add(&ai_list, (struct item){ I_BOOL, "Try shots out", &c->aicontrol->enablescan, .help = "The better ones look for a better shot before they fire" });
	add(&ai_list, (struct item){ I_BOOL, "Rich", &c->aicontrol->nobudget, .help = "They spend without a thought" });

	add(&pager_list, (struct item){ I_INT, "Sound", &pager_volume, 0, 4, 1, .go = try_volume, .show = show_volume });
	add(&pager_list, (struct item){ I_BOOL, "Vibration", &pager_vibration, .go = try_motor, .help = "When your tank is hit" });
	add(&pager_list, (struct item){ I_BOOL, "Aiming line", &pager_line, .help = "Dots that show where your gun points" });
	add(&pager_list, (struct item){ I_ACTION, "All settings as new", .go = ask_new });
}

// ---- the main menu --------------------------------------------------------------------------------------------------

static void play(int line)
{
	(void)line;
	if (!sc_config_okay_to_begin(game)) return;
	pager_save();
	while (ui_depth()) ui_close();
	sc_game_set_state_now(game, game->game, SC_STATE_GAME_BEGIN);
}

static void open_battle(int line) { (void)line; open_page(&battle_page); }
static void open_world(int line) { (void)line; open_page(&world_page); }
static void open_money(int line) { (void)line; open_page(&money_page); }
static void open_ai(int line) { (void)line; open_page(&ai_page); }
static void open_pager(int line) { (void)line; open_page(&pager_page); }
static void quit(void) { pager_quit = 1; }
static void ask_quit(int line)
{
	(void)line;
	ui_ask("Quit", "Leave the game?", "yes", quit);
}

static const struct item main_items[] = {
	{ I_ACTION, "Play", .go = play },
	{ I_ACTION, "Players", .go = open_players },
	{ I_ACTION, "Battle", .go = open_battle },
	{ I_ACTION, "World", .go = open_world },
	{ I_ACTION, "Money", .go = open_money },
	{ I_ACTION, "Computers", .go = open_ai },
	{ I_ACTION, "Pager", .go = open_pager },
	{ I_ACTION, "Quit", .go = ask_quit },
};
static struct list main_list = { main_items, COUNT(main_items), 0, 0 };

static void main_draw(void)
{
	gfx_fill(0, 0, SCREEN_W, SCREEN_H, C_BLACK);
	gfx_logo(SCREEN_W - LOGO_W, 6);
	list_draw(&main_list, 10, 34, 148, COUNT(main_items));
	gfx_text(&font_small, 14, 176, C_GREY, "D-pad  choose");
	gfx_text(&font_small, 14, 188, C_GREEN, "Green");
	gfx_text(&font_small, 14 + 42, 188, C_GREY, "take");
	gfx_text(&font_small, 14, 200, C_RED, "Red");
	gfx_text(&font_small, 14 + 42, 200, C_GREY, "back");
}

static void main_key(int b, int repeat)
{
	if (b != PB_RED) list_key(&main_list, b, repeat);
	else if (!repeat) ask_quit(0);
}

static const struct screen main_screen = { main_key, main_draw, 1, 0 };

void menu_open(void)
{
	one_items[1].names = sc_ai_names_nonet();
	one_items[1].types = sc_ai_types_nonet();
	fill_pages();
	main_list.at = 0;
	ui_open(&main_screen);
}

void sc_window_main_menu(sc_window *w)
{
	(void)w;
	while (ui_depth()) ui_close();
	sc_window_paint_blank(w);
	menu_open();
}
