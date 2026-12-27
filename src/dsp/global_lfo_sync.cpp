/* The global LFO on MIDI clock. The host sends its tempo once a beat, cut to whole BPM. 1.11 only sets the phase step from
   it, so the LFO runs up to 1 % slow and drifts away from the clock. Here the beats themselves count: the LFO keeps its
   place in the bar. */
#include <math.h>
#include "global_lfo_sync.h"
#include "global_lfo.h"
#include "ram.h"

extern const float lfo_midi_sync_bars[29];

enum {
	BAR_INDEX_MASK = 31,
	TEMPO_HIGH_SHIFT = 5,
	MS_PER_MINUTE = 60000,
	BEATS_WRAP = 12288,	/* a multiple of every cycle length of lfo_midi_sync_bars */
};
static const float BLOCKS_PER_MS = 2.5f;	/* 16 samples at 40 kHz */
static const float BEATS_PER_BAR = 4.0f;
static const float BAR_STEP = 1e-4f;		/* 1 / (BEATS_PER_BAR * 2500 blocks a second) */
static const float CORRECTION = 0.5f;		/* share of a phase error that one beat takes away */

void global_lfo_start()
{
	global_lfo.prev_phase = 0;
	global_lfo.phase = 0;
	global_lfo.at_start = 1;
}

/* Distance from phase to target on the circle, -0.5 to 0.5. */
static float phase_error(float target, float phase)
{
	float error = target - phase;
	return error - rintf(error);
}

bool global_lfo_beat(uint8_t bar_and_tempo, uint8_t synced, uint8_t tempo_low)
{
	GlobalLfoState &g = global_lfo;
	int tempo = (bar_and_tempo >> TEMPO_HIGH_SHIFT) << 8 | tempo_low;
	float bars = lfo_midi_sync_bars[bar_and_tempo & BAR_INDEX_MASK];
	float cycles = 1.0f / (BEATS_PER_BAR * bars);	/* a beat */
	uint16_t now = uwTick;
	uint16_t ms = now - g.beat_ms;
	bool first = g.at_start;

	g.beat_ms = now;
	g.beats = first ? 0 : (g.beats + 1) % BEATS_WRAP;
	g.at_start = 0;
	g.synced = synced;
	g.sync_step = (float)tempo * (1.0f / 60.0f) / bars * BAR_STEP;

	/* A beat that does not fit the tempo (a clock that stopped or jumped) says nothing about the rate. */
	int off = ms * tempo - MS_PER_MINUTE;
	if (first || synced != 1 || off > MS_PER_MINUTE / 8 || off < -MS_PER_MINUTE / 8)
		return true;

	float target = g.beats * cycles;
	target -= floorf(target);
	float error = phase_error(target, g.phase);
	if (fabsf(error) > cycles) {
		/* Too far to catch up within a beat: the LFO was off or its length changed. */
		g.phase = target;
		error = 0;
	}
	g.sync_step = (cycles + CORRECTION * error) / (ms * BLOCKS_PER_MS);
	return true;
}
