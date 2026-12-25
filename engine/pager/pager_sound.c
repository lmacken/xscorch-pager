// pager_sound.c - effects and tunes for the Pager's buzzer (in place of ssound.c)
//
// xscorch comes with no sounds: it plays music files that one has oneself.
// What is heard here is made up when the program starts.
//
// A piezo buzzer has no bass: next to nothing comes out of it below 1 kHz, and
// it is loud between 2 and 4. The end of the chain is the one that the Doom
// port found: a clipper, which turns what is too low to hear into harmonics
// that are not, a high-pass at 1 kHz, 12 dB more around 2.7 kHz, and a soft
// limit at full scale. Integers only: the processor has no floating point.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include <ssound/ssound.h>

#include "pager.h"

int pager_volume = 3;
unsigned char pager_vibration = 1;
unsigned char pager_line = 1;          // the dots that show where the gun points

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static int news;                                // since the last wait
static int ready;

// ---- the effects ----------------------------------------------------------------------------

static struct { int16_t *s; int n; } effects[FX_COUNT];
static uint32_t noise_state = 1;

static int noise(void)                          // -32768 .. 32767
{
	noise_state ^= noise_state << 13;
	noise_state ^= noise_state >> 17;
	noise_state ^= noise_state << 5;
	return (int16_t)noise_state;
}

static int16_t *room(int fx, int ms)
{
	effects[fx].n = ms * SND_RATE / 1000;
	return effects[fx].s = calloc(effects[fx].n + 1, sizeof(int16_t));
}

// a square wave that slides from one pitch to the other and dies away
static void beep(int16_t *s, int ms, int from, int to, int loud)
{
	int n = ms * SND_RATE / 1000, i;
	uint32_t phase = 0;

	for (i = 0; i < n; i++) {
		int hz = from + (to - from) * i / n;

		phase += (uint32_t)hz * (uint32_t)(0x100000000LL / SND_RATE);
		s[i] += (phase >> 31 ? loud : -loud) * (n - i) / n;
	}
}

// Noise that gets lower as it dies away: a new value every few samples, and
// ever fewer of them. The clipper makes a crack of its beginning.
static void blast(int16_t *s, int ms, int high, int low, int loud)
{
	int n = ms * SND_RATE / 1000, i, left = 0, v = 0;

	for (i = 0; i < n; i++) {
		long long e = n - i;

		if (--left <= 0) {
			left = high + (low - high) * i / n;
			v = noise();
		}
		s[i] += (int)((long long)v * loud / 32768 * e / n * e / n);
	}
}

static void make_effects(void)
{
	int16_t *s;
	int i;

	beep(room(FX_TICK, 9), 9, 2400, 2000, 5000);
	beep(room(FX_CLICK, 25), 25, 1800, 2600, 7000);
	s = room(FX_BUY, 110);
	beep(s, 50, 1568, 1568, 7000);
	beep(s + 50 * SND_RATE / 1000, 60, 2349, 2349, 7000);
	s = room(FX_SELL, 110);
	beep(s, 50, 2349, 2349, 7000);
	beep(s + 50 * SND_RATE / 1000, 60, 1568, 1568, 7000);
	beep(room(FX_NO, 90), 90, 1100, 900, 7000);
	s = room(FX_FIRE, 170);
	blast(s, 170, 1, 6, 26000);
	beep(s, 90, 3200, 900, 7000);
	blast(room(FX_SMALL, 420), 420, 2, 14, 30000);
	blast(room(FX_MEDIUM, 850), 850, 3, 22, 32000);
	s = room(FX_LARGE, 1900);
	blast(s, 1900, 4, 30, 32000);
	blast(s + 300 * SND_RATE / 1000, 1500, 9, 40, 20000);
	blast(room(FX_DIRT, 260), 260, 4, 9, 9000);
	s = room(FX_NAPALM, 130);
	for (i = 0; i < effects[FX_NAPALM].n; i++)
		if (noise() > 30500) {
			int j, v = noise() / 3;

			for (j = 0; j < 12 && i + j < effects[FX_NAPALM].n; j++) s[i + j] += (j & 2 ? -v : v) * (12 - j) / 12;
		}
	s = room(FX_SHIELD, 200);
	beep(s, 200, 3000, 2700, 5000);
	beep(s, 200, 3190, 2800, 5000);
	s = room(FX_UP, 180);
	for (i = 0; i < 3; i++) {
		static const int hz[3] = { 1318, 1760, 2637 };
		beep(s + i * 60 * SND_RATE / 1000, 60, hz[i], hz[i], 7000);
	}
	s = room(FX_TURN, 260);
	beep(s, 110, 1760, 1760, 6000);
	beep(s + 110 * SND_RATE / 1000, 150, 2637, 2637, 6000);
}

// ---- tunes ------------------------------------------------------------------------------------

// A letter is a note, with # after it if it is sharp, then the octave, then how
// many sixteenths it lasts. - is a rest.
static const char *const tunes[] = {
	[SC_MUSIC_PRELUDE] =
		"a6:4 -:2 a6:1 a6:1 c7:4 b6:2 a6:2 e6:4 -:2 e6:2 g6:4 a6:4 "
		"a6:4 -:2 a6:1 a6:1 d7:4 c7:2 b6:2 a6:2 g#6:2 b6:2 e7:2 a6:8",
	[SC_MUSIC_INVENTORY] = "c7:1 e7:1 g7:2 -:1 e7:1 g7:4",
	[SC_MUSIC_ROUND] = "g6:2 c7:1 c7:1 c7:2 g6:2 e7:2 c7:2 g7:6",
	[SC_MUSIC_ENDROUND] = "e7:2 d7:2 c7:2 g6:2 a6:2 b6:2 c7:6",
	[SC_MUSIC_ENDGAME] =
		"c7:3 c7:1 c7:2 e7:2 g7:4 e7:2 g7:6 f7:3 f7:1 f7:2 e7:2 d7:4 g6:4 "
		"c7:3 c7:1 c7:2 e7:2 g7:4 a7:2 g7:6 b6:2 c7:2 d7:2 c7:10",
};
#define SIXTEENTH (SND_RATE * 95 / 1000)

static const char *tune;                        // what is left of it
static int note_hz, note_left, note_len;

static void next_note(void)
{
	static const int semitone[7] = { 9, 11, 0, 2, 4, 5, 7 };        // a to g
	static const int octave7[12] = { 2093, 2217, 2349, 2489, 2637, 2794, 2960, 3136, 3322, 3520, 3729, 3951 };
	int n = 0, sharp = 0, octave = 7;
	char c;

	while (*tune == ' ') tune++;
	if (!*tune) {
		tune = NULL;
		return;
	}
	c = *tune++;
	if (c != '-') {
		if (*tune == '#') sharp = 1, tune++;
		octave = *tune++ - '0';
	}
	if (*tune == ':') tune++;
	while (*tune >= '0' && *tune <= '9') n = n * 10 + *tune++ - '0';
	note_hz = c == '-' ? 0 : octave7[(semitone[c - 'a'] + sharp) % 12] >> (7 - octave);
	note_len = note_left = n * SIXTEENTH;
}

// ---- shaping ---------------------------------------------------------------------------------------

#define SHIFT    13             // the filters' coefficients are Q13
#define FX_CLIP  28000

typedef struct { int32_t b0, b1, b2, a1, a2, x1, x2, y1, y2; } biquad;

// RBJ cookbook filters for 16 kHz, worked out beforehand:
//   high-pass, 1000 Hz, Q 0.7071
//   peaking,   2700 Hz, Q 1.41, +12 dB
static biquad highpass = { 6202, -12404, 6202, -11913, 4703, 0, 0, 0, 0 };
static biquad boost = { 11470, -6931, 2714, -6931, 5992, 0, 0, 0, 0 };

static inline int32_t run(biquad *q, int32_t x)
{
	int64_t acc = (int64_t)q->b0 * x + (int64_t)q->b1 * q->x1 + (int64_t)q->b2 * q->x2
	            - (int64_t)q->a1 * q->y1 - (int64_t)q->a2 * q->y2;
	int32_t y = (int32_t)(acc >> SHIFT);

	q->x2 = q->x1; q->x1 = x;
	q->y2 = q->y1; q->y1 = y;
	return y;
}

// ---- the mixer ----------------------------------------------------------------------------------------

#define VOICES 6
static struct { int fx, at; } voices[VOICES];   // at: 0 is a free one, else a sample's number + 1
static int whistle_to, whistle_hz, whistle_level;
static uint32_t whistle_phase, tune_phase;

static int32_t sine(uint32_t phase)             // -32768 .. 32767, near enough
{
	int32_t x = (int32_t)phase >> 16, y;            // a parabola for each half

	y = x < 0 ? -x : x;
	return (x * (32768 - y)) >> 13;
}

int pager_sound_period(int16_t *out)
{
	static const int levels[5] = { 0, 30, 80, 160, 256 };
	static int32_t acc[SND_PERIOD];
	static int tail;                // periods until the filters have rung out
	int level = levels[pager_volume < 0 ? 0 : pager_volume > 4 ? 4 : pager_volume], i, v, any = 0;

	memset(acc, 0, sizeof(acc));
	pthread_mutex_lock(&lock);
	for (v = 0; v < VOICES; v++) {
		const int16_t *s = effects[voices[v].fx].s + voices[v].at - 1;
		int n = effects[voices[v].fx].n - voices[v].at + 1;

		if (!voices[v].at) continue;
		if (n > SND_PERIOD) n = SND_PERIOD;
		for (i = 0; i < n; i++) acc[i] += s[i];
		voices[v].at += n;
		if (n < SND_PERIOD) voices[v].at = 0;
		any = 1;
	}
	if (any)
		for (i = 0; i < SND_PERIOD; i++) {
			int32_t y = acc[i] * 5 / 2;

			acc[i] = y > FX_CLIP ? FX_CLIP : y < -FX_CLIP ? -FX_CLIP : y;
		}

	// the shell: it comes and goes softly, and glides from one pitch to the next
	if (whistle_to || whistle_level) {
		if (whistle_to) whistle_hz += (whistle_to - whistle_hz) / 4;
		for (i = 0; i < SND_PERIOD; i++) {
			whistle_level += whistle_to ? (whistle_level < 256) : -(whistle_level > 0);
			whistle_phase += (uint32_t)whistle_hz * (uint32_t)(0x100000000LL / SND_RATE);
			acc[i] += sine(whistle_phase) * whistle_level >> 11;
		}
		any = 1;
	}
	while (tune && note_left <= 0) next_note();
	if (tune || note_left > 0) {
		for (i = 0; i < SND_PERIOD; i++) {
			if (note_left <= 0) break;
			tune_phase += (uint32_t)note_hz * (uint32_t)(0x100000000LL / SND_RATE);
			if (note_hz) acc[i] += (tune_phase >> 30 ? -2600 : 7800) * (note_left / 8) / (note_len / 8 + 1);
			note_left--;
		}
		any = 1;
	}
	pthread_mutex_unlock(&lock);

	if (!level) any = 0;
	if (any) tail = 3;
	else if (tail) tail--;
	if (!tail) {
		memset(out, 0, SND_PERIOD * 2);
		return 0;
	}
	for (i = 0; i < SND_PERIOD; i++) {
		int32_t y = run(&boost, run(&highpass, acc[i]));

		if (y > 23000) {
			y = 23000 + (y - 23000) / 4;
			if (y > 32767) y = 32767;
		} else if (y < -23000) {
			y = -23000 + (y + 23000) / 4;
			if (y < -32767) y = -32767;
		}
		out[i] = y * level >> 8;
	}
	return 1;
}

void pager_sound_wait(void)
{
	pthread_mutex_lock(&lock);
	while (!news) pthread_cond_wait(&wake, &lock);
	news = 0;
	pthread_mutex_unlock(&lock);
}

// ---- what the game calls ----------------------------------------------------------------------------------

#define LOCK   pthread_mutex_lock(&lock)
#define UNLOCK news = 1; pthread_cond_signal(&wake); pthread_mutex_unlock(&lock)

void sound_init(void)
{
	make_effects();
	ready = backend_sound_init() == 0;
}

void sound_exit(void)
{
	if (ready) backend_sound_exit();
	ready = 0;
}

void sound_fx(int fx)
{
	static uint64_t last[FX_COUNT];
	uint64_t now = backend_usec();
	int v, best = 0;

	if (!ready || !pager_volume) return;
	// (a cluster bomb's parts go off together: once is enough)
	if (last[fx] && now - last[fx] < 70000 && fx != FX_BUY && fx != FX_SELL) return;
	last[fx] = now;
	LOCK;
	for (v = 0; v < VOICES; v++) {
		if (!voices[v].at) { best = v; break; }
		if (voices[v].at > voices[best].at) best = v;   // else the one that is furthest on
	}
	voices[best].fx = fx;
	voices[best].at = 1;
	UNLOCK;
}

void sound_whistle(int hz)
{
	if (!ready) return;
	LOCK;
	if (hz && !whistle_level) whistle_hz = hz;
	whistle_to = hz;
	UNLOCK;
}

void sc_sound_start(sc_sound *s, sc_sound_music id)
{
	(void)s;
	if (!ready) return;
	LOCK;
	tune = tunes[id];
	note_left = 0;
	UNLOCK;
}

void sc_sound_init(void) { }
sc_sound *sc_sound_new(int enable, int hqmixer) { (void)enable, (void)hqmixer; return NULL; }
void sc_sound_config(sc_sound **s, int enable, int hqmixer) { (void)s, (void)enable, (void)hqmixer; }
void sc_sound_free(sc_sound **s) { (void)s; }
void sc_sound_update(sc_sound *s) { (void)s; }
void sc_sound_stop(sc_sound *s) { (void)s; }
void sc_sound_pause(sc_sound *s) { (void)s; }
void sc_sound_unpause(sc_sound *s) { (void)s; }
