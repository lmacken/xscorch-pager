// pager_main.c - the start, the loop, and the clock that the game runs by
//
//   --seed N          the same battles every time
//   --auto            computers only, and nobody has to press a button
//   --play            begin a game at once
//   --stay            Quit does nothing
//   --check           say when an old picture is not quite gone from the field
//   --players N, --rounds N, --cash N, --arms N, --walls N, --turns N,
//   --land N, --blast PCT, --talk PCT, --interleave 1    in place of the settings
//   --ai TYPE,..      who plays, by xscorch's numbers (sai/sai.h; 0 a human)
//   and those of the backend.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 only; see COPYING.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include <sai/sai.h>
#include <sgame/scffile.h>
#include <sgame/saccessory.h>
#include <sgame/sconfig.h>
#include <sgame/seconomy.h>
#include <sgame/sgame.h>
#include <sgame/sland.h>
#include <sgame/sphysics.h>
#include <sgame/splayer.h>
#include <sgame/sstate.h>
#include <sgame/stankpro.h>
#include <sgame/sweapon.h>
#include <sgame/swindow.h>
#include <sutil/srand.h>

#include "pager.h"
#include "pager_gfx.h"

sc_config *game;
int pager_quit, pager_autoplay;

// ---- time ---------------------------------------------------------------------------------

static uint64_t clock_us;                       // the game's: stands still in a menu
static int stopped;

uint64_t pager_clock(void) { return clock_us; }
void pager_stop_clock(int stop) { stopped = stop; }

void pager_game_time(struct timeval *t)
{
	t->tv_sec = 1000 + clock_us / 1000000;
	t->tv_usec = clock_us % 1000000;
}

static void run_clock(void)
{
	static uint64_t last;
	uint64_t now = backend_usec(), d = now - last;

	last = now;
	// (a computer that thinks for a while does not make what follows a rush)
	if (d > 60000) d = 60000;
	if (!stopped) clock_us += play_speed() * d;
}

// ---- pictures --------------------------------------------------------------------------------

#define FRAME_US 24000
#define SOON_US  140000
static int dirty = 1, soon;
static uint64_t shown_at;

void pager_dirty(void) { dirty = 1; }
void pager_dirty_soon(void) { soon = 1; }

static void show(void)
{
	window_draw();
	play_bar();
	play_overlay();
	ui_draw();
	backend_present();
	shown_at = backend_usec();
	dirty = soon = 0;
}

// ---- for logs and tests --------------------------------------------------------------------------

const char *pager_state(void)
{
	static char s[600];
	int i, n;

	if (!game || !game->game) return "starting";
	n = snprintf(s, sizeof(s), "state %06x round %d/%d turn %d screens %d", game->game->state, game->curround + 1,
		game->numrounds, game->game->curplayer, ui_depth());
	for (i = 0; i < game->numplayers && n < (int)sizeof(s) - 40; i++) {
		const sc_player *p = game->players[i];

		n += snprintf(s + n, sizeof(s) - n, " %d:%d,%d,%d,$%d,%d/%d", i, p->x, p->y,
			p->dead ? 0 : p->life / (p->tank ? p->tank->hardness : 1), p->money, p->turret, p->power);
	}
	return s;
}

void pager_save(void) { sc_config_file_save(game); }

// ---- start and end -----------------------------------------------------------------------------------

static int option(const char *name, const char *value)
{
	static const struct { const char *name; int which; } opts[] = {
		{ "--seed", 0 }, { "--players", 1 }, { "--rounds", 2 }, { "--cash", 3 }, { "--arms", 4 }, { "--walls", 5 },
		{ "--turns", 6 }, { "--land", 7 }, { "--blast", 8 }, { "--ai", 9 }, { "--talk", 10 }, { "--interleave", 11 },
	};
	int i, v = atoi(value), n = sizeof(opts) / sizeof(*opts);

	for (i = 0; i < n && strcmp(name, opts[i].name); i++) { }
	switch (i < n ? opts[i].which : -1) {
	case 0: srand(v); game_randomize(v); break;
	case 1: game->numplayers = v < 2 ? 2 : v > SC_MAX_PLAYERS ? SC_MAX_PLAYERS : v; break;
	case 2: game->numrounds = v; break;
	case 3: game->economics->initialcash = v; break;
	case 4: game->weapons->armslevel = game->accessories->armslevel = v; break;
	case 5: game->physics->walls = v; break;
	case 6: game->options.mode = v; break;
	case 7: game->land->generator = v; break;
	case 8: game->weapons->scaling = v / 200.0; break;
	case 9:
		for (i = 0; i < SC_MAX_PLAYERS && value; i++) {
			game->players[i]->aitype = atoi(value);
			value = strchr(value, ',');
			if (value) value++;
		}
		break;
	case 10: game->options.talkprob = v; break;
	case 11: game->options.interleave = v; break;
	default: return 0;
	}
	return 1;
}

int main(int argc, char **argv)
{
	int i, was, play = 0, stay = 0, check = 0;

	argc = backend_args(argc, argv);
	game = sc_config_new(&argc, &argv);
	if (!game) return 1;
	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--auto")) pager_autoplay = 1;
		else if (!strcmp(argv[i], "--play")) play = 1;
		else if (!strcmp(argv[i], "--stay")) stay = 1;
		else if (!strcmp(argv[i], "--check")) check = 1;
		else if (i + 1 < argc && option(argv[i], argv[i + 1])) i++;
		else {
			fprintf(stderr, "xscorch: unknown option: %s\n", argv[i]);
			return 2;
		}
	}
	backend_init();
	window_init();
	sound_init();
	game->window = sc_window_new(game, argc, argv);
	sc_land_generate(game, game->land);
	for (i = 0; i < SC_MAX_PLAYERS && pager_autoplay; i++)
		if (game->players[i]->aitype == SC_AI_HUMAN) game->players[i]->aitype = SC_AI_CHOOSER;
	if (pager_autoplay || play) sc_game_set_state_asap(game->game, SC_STATE_GAME_BEGIN);

	while (!pager_quit) {
		backend_poll();
		input_run();
		run_clock();
		// (several may be due: some last no time at all)
		for (i = 4 * play_speed(); i > 0 && !stopped; i--) {
			was = game->game->state;
			sc_state_run(game, game->game);
			if (game->game->state == was) continue;
			if (game->game->state == SC_STATE_TURN_PL_IDLE || game->game->state == SC_STATE_RUN_TALK) window_shields();
			if (check && game->game->state == SC_STATE_RUN_TALK) window_check();
		}
		play_run();
		shop_run();
		window_run();
		if (backend_usec() - shown_at >= (dirty ? FRAME_US : SOON_US) && (dirty || soon)) show();
		else backend_sleep(4000);
		if (stay) pager_quit = 0;
	}
	pager_save();
	sound_exit();
	backend_exit();
	return 0;
}
