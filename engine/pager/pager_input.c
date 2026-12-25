// pager_input.c - six buttons
//
// Whatever is pressed goes to the screen on top (pager_ui.c), or to the
// player whose turn it is (pager_play.c). A direction that is held repeats.
// No hardware in here: the tests press the same buttons.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include <linux/input-event-codes.h>

#include "pager.h"

#define REPEAT_MS 350           // a direction held this long repeats,
#define EVERY_MS  70            // this often

static int down[PB_COUNT], dead[PB_COUNT];      // dead: pressed in another life
static uint64_t since[PB_COUNT], again[PB_COUNT];

static void press(int b, int repeat)
{
	if (!ui_key(b, repeat)) play_key(b, repeat);
}

void pager_event(int code, int on)
{
	static const struct { short code, button; } keys[] = {
		{ KEY_UP, PB_UP }, { KEY_DOWN, PB_DOWN }, { KEY_LEFT, PB_LEFT }, { KEY_RIGHT, PB_RIGHT },
		{ BTN_SOUTH, PB_RED }, { BTN_EAST, PB_GREEN }, { KEY_POWER, PB_POWER },
		// a USB keyboard's
		{ KEY_SPACE, PB_RED }, { KEY_ESC, PB_RED }, { KEY_ENTER, PB_GREEN }, { KEY_TAB, PB_POWER },
	};
	unsigned i;

	for (i = 0; i < sizeof(keys) / sizeof(*keys); i++) {
		int b = keys[i].button;

		if (keys[i].code != code || down[b] == on) continue;
		down[b] = on;
		dead[b] = 0;
		if (on) {
			since[b] = backend_usec();
			again[b] = since[b] + REPEAT_MS * 1000;
			press(b, 0);
		}
	}
}

int input_held(int b)
{
	return down[b] && !dead[b] ? (int)((backend_usec() - since[b]) / 1000) + 1 : 0;
}

void input_forget(void)
{
	int b;

	for (b = 0; b < PB_COUNT; b++) dead[b] = down[b];
}

// Some events were lost. Rather a button too few than one that stays down.
void input_lost(void)
{
	int b;

	for (b = 0; b < PB_COUNT; b++) down[b] = 0;
}

void input_run(void)
{
	uint64_t now = backend_usec();
	int b;

	for (b = PB_UP; b <= PB_RIGHT; b++)
		if (down[b] && !dead[b] && now >= again[b]) {
			again[b] = now + EVERY_MS * 1000;
			press(b, 1);
		}
}
