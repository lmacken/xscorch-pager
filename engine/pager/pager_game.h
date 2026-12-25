// pager_game.h - what xscorch's own files, and only they and few others, take from the port
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.
#ifndef PAGER_GAME_H
#define PAGER_GAME_H

#include <stdint.h>

struct _sc_player;
struct _sc_config;
struct timeval;

// from the game
void menu_defaults(struct _sc_config *c);
void menu_check(struct _sc_config *c);
void pager_game_time(struct timeval *t);
void play_hurt(const struct _sc_player *p, int damage, int left);
void play_fired(const struct _sc_player *p);
unsigned long backend_seed(void);
extern int pager_volume;
extern unsigned char pager_vibration, pager_line;
void sound_fx(int fx);
enum { FX_TICK, FX_CLICK, FX_BUY, FX_SELL, FX_NO, FX_FIRE, FX_SMALL, FX_MEDIUM, FX_LARGE,
	FX_DIRT, FX_NAPALM, FX_SHIELD, FX_UP, FX_TURN, FX_COUNT };

// among the port's own
void shop_scores(void);
void shop_run(void);
void window_nothing_flies(void);
int play_speed(void);                           // how many times as fast as usual
void pager_dirty_soon(void);

#endif
