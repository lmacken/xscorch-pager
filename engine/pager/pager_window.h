// pager_window.h - what else the battlefield knows
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.
#ifndef PAGER_WINDOW_H
#define PAGER_WINDOW_H

#include "pager_gfx.h"

extern const rgb player_color[];
void window_above(void (*draw)(int x, int y, int player));      // shells that are too high to see

#endif
