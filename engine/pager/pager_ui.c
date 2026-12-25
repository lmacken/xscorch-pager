// pager_ui.c - screens on top of the battlefield, and lists to choose from
//
//   In every screen: the D-pad chooses and changes, Green takes, Red goes back.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include <stdio.h>
#include <string.h>

#include "pager.h"
#include "pager_gfx.h"

// ---- the pile ----------------------------------------------------------------------------

static const struct screen *pile[8];
static int depth;

void ui_open(const struct screen *s)
{
	if (depth < (int)(sizeof(pile) / sizeof(*pile))) pile[depth++] = s;
	pager_stop_clock(ui_stops());
	pager_dirty();
}

void ui_close(void)
{
	if (depth) depth--;
	pager_stop_clock(ui_stops());
	pager_dirty();
}

int ui_depth(void) { return depth; }

int ui_stops(void)
{
	int i;

	for (i = 0; i < depth; i++)
		if (pile[i]->stops) return 1;
	return 0;
}

int ui_key(int b, int repeat)
{
	if (!depth) return 0;
	pile[depth - 1]->key(b, repeat);
	pager_dirty();
	return 1;
}

void ui_draw(void)
{
	int i, from = 0;

	for (i = 0; i < depth; i++)
		if (pile[i]->covers) from = i;
	for (i = from; i < depth; i++) pile[i]->draw();
}

// ---- a question, and something to be told ---------------------------------------------------

static struct { char title[60], line[200], yes[24]; void (*go)(void); } ask;

// Breaks a text between words, and draws it. How many lines it was.
static int wrapped(const struct font *f, int x, int y, int cols, rgb c, const char *s)
{
	int lines = 0;

	while (*s) {
		int n = strlen(s);

		if (n > cols) {
			for (n = cols; n > 0 && s[n] != ' '; n--) { }
			if (!n) n = cols;
		}
		gfx_textn(f, x, y + lines * (f->h + 1), c, s, n);
		s += n;
		while (*s == ' ') s++;
		lines++;
	}
	return lines;
}

static void ask_draw(void)
{
	int w = 360, x = (SCREEN_W - w) / 2, y = 56;

	gfx_box(x, y, w, 104);
	gfx_center(&font_big, SCREEN_W / 2, y + 8, C_YELLOW, ask.title);
	wrapped(&font_normal, x + 14, y + 36, (w - 28) / 8, C_WHITE, ask.line);
	if (ask.go) {
		gfx_text(&font_normal, x + 14, y + 84, C_GREEN, "Green");
		gfx_text(&font_normal, x + 14 + 48, y + 84, C_WHITE, ask.yes);
		gfx_right(&font_normal, x + w - 14 - 40, y + 84, C_RED, "Red");
		gfx_right(&font_normal, x + w - 14, y + 84, C_WHITE, "back");
	} else {
		gfx_text(&font_normal, x + 14, y + 84, C_GREEN, "Green");
		gfx_text(&font_normal, x + 14 + 48, y + 84, C_WHITE, "OK");
	}
}

static void ask_key(int b, int repeat)
{
	if (repeat || (b != PB_GREEN && b != PB_RED)) return;
	sound_fx(FX_CLICK);
	ui_close();
	if (b == PB_GREEN && ask.go) ask.go();
}

static const struct screen ask_screen = { ask_key, ask_draw, 0, 1 };

void ui_ask(const char *title, const char *line, const char *yes, void (*go)(void))
{
	snprintf(ask.title, sizeof(ask.title), "%s", title);
	snprintf(ask.line, sizeof(ask.line), "%s", line);
	snprintf(ask.yes, sizeof(ask.yes), "%s", yes ? yes : "");
	ask.go = go;
	ui_open(&ask_screen);
}

void ui_say(const char *title, const char *line) { ui_ask(title, line, NULL, NULL); }

// ---- lists ---------------------------------------------------------------------------------------

static int choice_at(const struct item *it)
{
	int i;

	for (i = 0; it->names[i]; i++)
		if (it->types[i] == *(unsigned int *)it->value) return i;
	return 0;
}

static int choices(const struct item *it)
{
	int n = 0;

	while (it->names[n]) n++;
	return n;
}

static int number(const struct item *it)
{
	if (it->kind != I_DOUBLE) return *(int *)it->value;
	return (int)(*(double *)it->value * 100 + (*(double *)it->value < 0 ? -.5 : .5));
}

static int change(const struct item *it, int by)
{
	int v, n;

	switch (it->kind) {
	case I_BOOL:
		*(unsigned char *)it->value = !*(unsigned char *)it->value;
		return 1;
	case I_CHOICE:
		n = choices(it);
		*(unsigned int *)it->value = it->types[(choice_at(it) + n + by) % n];
		return 1;
	case I_INT:
	case I_DOUBLE:
		v = number(it);
		n = v + by * it->step;
		if (n > it->max) n = it->max;
		if (n < it->min) n = it->min;
		if (n == v) return 0;
		if (it->kind == I_INT) *(int *)it->value = n;
		else *(double *)it->value = n / 100.0;
		return 1;
	default:
		return 0;
	}
}

static void step(struct list *l, int by)
{
	int i;

	for (i = 0; i < l->n; i++) {
		l->at = (l->at + l->n + by) % l->n;
		if (l->items[l->at].kind != I_NOTE) return;
	}
}

void list_key(struct list *l, int b, int repeat)
{
	const struct item *it;

	if (l->at >= l->n) l->at = l->n - 1;
	it = &l->items[l->at];
	switch (b) {
	case PB_UP:
	case PB_DOWN:
		step(l, b == PB_UP ? -1 : 1);
		sound_fx(FX_TICK);
		break;
	case PB_LEFT:
	case PB_RIGHT:
		if (it->kind == I_ACTION) break;
		if (change(it, b == PB_LEFT ? -1 : 1)) {
			sound_fx(FX_TICK);
			if (it->go) it->go(l->at);
		} else if (!repeat) sound_fx(FX_NO);
		break;
	case PB_GREEN:
		if (repeat) break;
		sound_fx(FX_CLICK);
		if (it->kind == I_ACTION) it->go(l->at);
		else if (it->kind == I_BOOL || it->kind == I_CHOICE) {
			change(it, 1);
			if (it->go) it->go(l->at);
		}
		break;
	}
}

void list_draw(struct list *l, int x, int y, int w, int rows)
{
	const struct font *f = &font_normal;
	int h = f->h + 1, i;

	if (l->at < l->top) l->top = l->at;
	if (l->at >= l->top + rows) l->top = l->at - rows + 1;
	if (l->top > l->n - rows) l->top = l->n - rows;
	if (l->top < 0) l->top = 0;
	for (i = l->top; i < l->n && i < l->top + rows; i++, y += h) {
		const struct item *it = &l->items[i];
		int on = i == l->at;
		char buf[40];
		const char *v = buf;

		if (on) gfx_fill(x, y - 1, w, h, RGB(40, 70, 130));
		gfx_text(f, x + 4, y, it->kind == I_NOTE ? C_GREY : it->color ? it->color : on ? C_YELLOW : C_WHITE, it->label);
		if (it->show) v = it->show(i);
		else switch (it->kind) {
		case I_BOOL: v = *(unsigned char *)it->value ? "yes" : "no"; break;
		case I_CHOICE: v = it->names[choice_at(it)]; break;
		case I_INT: snprintf(buf, sizeof(buf), "%d", number(it)); break;
		case I_DOUBLE: snprintf(buf, sizeof(buf), "%d.%02d", number(it) / 100, number(it) % 100); break;
		default: v = "";
		}
		if (it->kind != I_ACTION && it->kind != I_NOTE && on) {
			int end = x + w - 4;

			gfx_right(f, end, y, C_YELLOW, ">");
			gfx_right(f, end - 12, y, C_YELLOW, v);
			gfx_right(f, end - 16 - gfx_width(f, v), y, C_YELLOW, "<");
		} else
			gfx_right(f, x + w - (it->kind == I_ACTION ? 4 : 16), y, on ? C_YELLOW : C_CYAN, v);
	}
	if (l->top > 0) gfx_text(f, x + w - 8, y - rows * h, C_GREY, "^");
	if (l->top + rows < l->n) gfx_text(f, x + w - 8, y - h, C_GREY, "v");
}

const char *list_help(const struct list *l)
{
	return l->items[l->at].help ? l->items[l->at].help : "";
}
