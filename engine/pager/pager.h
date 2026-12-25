// pager.h - xscorch on the WiFi Pineapple Pager: who does what
//
//   pager_main.c      start, the loop, the clock that the game runs by
//   pager_gfx.c       drawing: boxes, text, the title
//   pager_window.c    the battlefield, in place of the GTK window
//   pager_ui.c        screens on top of it, and lists to choose from
//   pager_menu.c      the main menu and the settings
//   pager_shop.c      the shop, the prompts before a round, the scores after it
//   pager_play.c      a player's turn: aiming, the menu, the status bar
//   pager_input.c     buttons, held and repeated
//   pager_sound.c     effects and tunes for a buzzer
//   pager_game.h      what the game's own files call
//   and one of two backends:
//   pager_device.c    the Pager's panel, buttons, buzzer and motor
//   pager_headless.c  none of them, and a clock of its own: for the tests
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.
#ifndef PAGER_H
#define PAGER_H

#include <stdint.h>

#include "pager_game.h"

// The panel is 222x480 in RGB565, and mounted on its side: it is looked at as
// 480x222. A row of it is a column as seen, from the bottom up.
#define PANEL_W 222
#define PANEL_H 480
#define SCREEN_W PANEL_H
#define SCREEN_H PANEL_W

// The battlefield is as wide as the screen, with the status bar under it.
#define BAR_H   22
#define FIELD_W SCREEN_W
#define FIELD_H (SCREEN_H - BAR_H)

typedef uint16_t panel_image[PANEL_H][PANEL_W];

enum { PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_RED, PB_GREEN, PB_POWER, PB_COUNT };

struct _sc_config;
struct _sc_player;

// ---- a backend -----------------------------------------------------------------------

int backend_args(int argc, char **argv);        // takes its own options out
void backend_init(void);
void backend_exit(void);                        // also from a signal: system calls only
uint64_t backend_usec(void);
void backend_sleep(unsigned usec);
void backend_poll(void);                        // calls pager_event
panel_image *backend_frame(void);               // to draw into
void backend_present(void);                     // show that
void backend_vibrate(int ms);
int backend_sound_init(void);                   // starts asking for periods
void backend_sound_exit(void);

// ---- what it calls --------------------------------------------------------------------

void pager_event(int code, int on);             // Linux's number for a key
const char *pager_state(void);                  // where the game is, for logs and tests

#define SND_RATE   16000        // every sample is an interrupt: no more than needed
#define SND_PERIOD 128          // samples, 8 ms
int pager_sound_period(int16_t *out);           // 0: there is nothing to hear
void pager_sound_wait(void);                    // until there may be again

// ---- the loop (pager_main.c) ------------------------------------------------------------

extern struct _sc_config *game;
extern int pager_quit;
extern int pager_autoplay;                      // the tests: computers only, no prompts
void pager_dirty(void);                         // there is something new to show
uint64_t pager_clock(void);                     // microseconds of game time
void pager_stop_clock(int stop);
void pager_save(void);                          // the settings

// ---- buttons (pager_input.c) --------------------------------------------------------------

void input_run(void);                           // repeats what is held
int input_held(int button);                     // for how many ms, or 0
void input_forget(void);                        // what is down now counts no more
void input_lost(void);

// ---- screens (pager_ui.c) -------------------------------------------------------------------

struct screen {
	void (*key)(int button, int repeat);
	void (*draw)(void);
	int covers;                             // nothing under it is seen
	int stops;                              // the game waits
};
void ui_open(const struct screen *s);
void ui_close(void);
int ui_depth(void);
int ui_stops(void);
int ui_key(int button, int repeat);             // 0: nobody wanted it
void ui_draw(void);
void ui_ask(const char *title, const char *line, const char *yes, void (*go)(void));
void ui_say(const char *title, const char *line);

// a line of a list, and how it is changed
struct item {
	enum { I_ACTION, I_BOOL, I_INT, I_DOUBLE, I_CHOICE, I_NOTE } kind;
	const char *label;
	void *value;                    // unsigned char, int, double; or for I_CHOICE:
	int min, max, step;             // (I_DOUBLE: in hundredths)
	const char **names;             // what there is to choose from,
	const unsigned int *types;      // and what is stored for it
	void (*go)(int line);           // Green, or after a change
	const char *(*show)(int line);  // instead of the value
	const char *help;
	uint16_t color;                 // of the label, or 0
};
struct list { const struct item *items; int n, at, top; };
void list_key(struct list *l, int button, int repeat);
void list_draw(struct list *l, int x, int y, int w, int rows);
const char *list_help(const struct list *l);

// ---- the parts ---------------------------------------------------------------------------------

void menu_open(void);                           // the main menu
void window_init(void);
void window_draw(void);                         // the battlefield into the picture
void window_clear_trail(int player);
void window_run(void);                          // what moves by itself
void window_shields(void);
void window_check(void);
void play_key(int button, int repeat);
void play_run(void);
void play_bar(void);
void play_overlay(void);
int play_aiming(void);                          // somebody at the buttons has the turn
const char *play_weapon_count(const struct _sc_player *p);

// ---- sound (pager_sound.c; sound_fx is in pager_game.h) ---------------------------------------------

void sound_init(void);
void sound_exit(void);
void sound_whistle(int hz);                     // a shell in the air; 0: none

#endif
