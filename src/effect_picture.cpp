/* The picture of the effect: what a click becomes, over 1.2 seconds. Trap shows its taps, the echoes of
   Grains climb or fall in pieces, a Hall gives a tail that swells and fades, and VocKeys and Water have bands. Whole numbers: levels count 32768 for 1. The code of the host has no floating point. */
#include "effect_slot.h"
#include "host_constants.h"
#include "moving.h"
#include "screens.h"

enum {
	KNOB_ONE = 128,
	LEFT = 12,
	COLUMNS = 296,
	MIDDLE = 57,			/* the text has the top 14 lines */
	LOCK_X = 276,
	HEIGHT = 41,			/* of the click, above and below the middle */
	OCTAVE = 12,
	ECHO_STEP_MIN = 3,
	TIME_LAST = 127,
	TIME_STEP_LAST = 97,		/* columns of the longest Time: 388 ms */
	CLIMB_BITS = 4,
	PIECES = 3,			/* of an echo of the grains */
	TAPS_SHOWN = 4,
	BANDS_SHOWN = 12,
	BAND_STEP = 22,
	PIECE_STEP = 4,
	SPREAD_PART = 12,
	WIDE_PART = 24,
	SEMITONE_CLIMB = 3,
	TAIL_STEP = 2,			/* columns of the tail drawn */
	TAIL_START = 6,
	DECAY_OPEN = 32,		/* the laws of the DSP for Decay (dsp/tank.cpp) */
	DECAY_HOLD = 112,
	RANDOM_FACTOR = 1103515245,	/* the generator of the C standard */
	RANDOM_ADD = 12345,
};

static int32_t times(int32_t a, int32_t b)
{
	return a * b >> LEVEL_BITS;
}

static int32_t least(int32_t a, int32_t b)
{
	return a < b ? a : b;
}

static void echo(const MainView *view, int x, int32_t level, int width, int color)
{
	int height = HEIGHT * level >> LEVEL_BITS, middle = view->y + MIDDLE;

	if (height < 0)
		lcd_fill_rect(view->display, view->x + LEFT + x, middle, width, -height + 1, color);
	else
		lcd_fill_rect(view->display, view->x + LEFT + x, middle - height, width, height + 1, color);
}

/* An echo that has climbed is cut at the edges of the picture. */
static void climbing_echo(const MainView *view, int x, int32_t level, int climb, int color, int width = 2)
{
	int height = HEIGHT * level >> LEVEL_BITS, top = -climb - height, bottom = -climb + height;

	top = top < -HEIGHT ? -HEIGHT : top;
	bottom = least(bottom, HEIGHT);
	if (top <= bottom && x >= 0 && x < COLUMNS)
		lcd_fill_rect(view->display, view->x + LEFT + x, view->y + MIDDLE + top, width, bottom - top + 1, color);
}

/* Spread: every other one up, the ones between down. */
static int apart(const int16_t *effect, int n)
{
	return n & 1 ? effect[EFFECT_SPREAD] / SPREAD_PART : -effect[EFFECT_SPREAD] / SPREAD_PART;
}

/* Trap: Walk moves the taps between two echoes, Damping makes all lower with time. Grains: Scatter throws the pieces about, Size
   makes them wide. */
static void climb_draw(const MainView *view, const int16_t *effect, int32_t wet, int step)
{
	int32_t gain = effect[EFFECT_FEEDBACK] * (LEVEL_ONE / KNOB_ONE);
	int climb = 0, by = 0, pieces = 1;
	const int walk = effect[EFFECT_SHIFT], other = effect[EFFECT_DAMPING];
	uint32_t random = 1;

	if (effect[EFFECT_TYPE] == EFFECT_GRAINS) {
		pieces = PIECES;
		by = (walk - EFFECT_CENTRE) * SEMITONE_CLIMB;
	} else {
		gain -= gain * other / (2 * KNOB_ONE);
	}
	for (int x = step; x < COLUMNS && wet != 0; x += step) {
		climb += by;
		for (int i = 0; i < pieces; i++) {
			random = random * RANDOM_FACTOR + RANDOM_ADD;
			climbing_echo(view, x + i * PIECE_STEP + (pieces == 1 ? 0 : static_cast<int>((random >> 24) * other) >> 10), wet / 2 >> i,
				      climb >> CLIMB_BITS, i == 0 ? COLOR_YELLOW : COLOR_GOLD,
				      pieces == 1 ? 2 : 1 + effect[EFFECT_SPREAD] / WIDE_PART);
		}
		/* Taps between the echoes of the last one. */
		for (int tap = 1; pieces == 1 && tap < TAPS_SHOWN; tap++)
			climbing_echo(view, x - (step * tap + (step * (tap & 1) * walk >> 7)) / TAPS_SHOWN - (tap & 1) * (2 + walk / 16), wet / 3, apart(effect, tap),
				      COLOR_GOLD);
		wet = times(wet, gain);
	}
}

/* The bands, moved by Formant. Pitch and Carrier make some of them lower, Decay makes them wide. Of Water those that play are moved by
   Bend, and what Shift makes lies beside them; Size makes them wide, and below Depth the sound stays dry. */
static void bands_draw(const MainView *view, const int16_t *effect, int32_t wet)
{
	const bool water = effect[EFFECT_TYPE] == EFFECT_WATER;
	const int wide = 1 + effect[water ? EFFECT_DAMPING : EFFECT_FEEDBACK] / WIDE_PART;

	for (int band = 0; band < BANDS_SHOWN; band++) {
		int x = band * BAND_STEP + effect[EFFECT_SHIFT] - EFFECT_CENTRE + BAND_STEP;

		const int uneven = water ? EFFECT_CENTRE : effect[EFFECT_DAMPING], pitch = water ? 0 : effect[EFFECT_TIME] - EFFECT_CENTRE;
		int32_t level = times(wet, LEVEL_ONE - ((band * 7 + pitch) & 15) * uneven * (LEVEL_ONE / 2560));

		if (water && band * 10 + 5 < effect[EFFECT_TIME] / 2) {
			climbing_echo(view, band * BAND_STEP + BAND_STEP, wet / 2, 0, COLOR_WHITE);
			continue;
		}
		if (water) {
			const int shift = effect[EFFECT_FEEDBACK] - EFFECT_CENTRE, beside = x + shift / 2;

			if (shift != 0)
				climbing_echo(view, beside, level / 2, 0, COLOR_WHITE);
			if ((band & 1) == 0)
				x = band * BAND_STEP + BAND_STEP;
		}
		climbing_echo(view, x, level, apart(effect, band), band & 1 ? COLOR_GOLD : COLOR_YELLOW, wide);
	}
}

/* Its lower half are the lows, which Low Cut takes away. The upper half are the highs, which Tone takes down or up. */
static void tail_draw(const MainView *view, const int16_t *effect, int32_t wet)
{
	uint32_t random = 1;
	int32_t swell = 0;
	/* the part of the level that a step takes away: less for a large tank, none at the end of Decay */
	const int decay = least(DECAY_HOLD, effect[EFFECT_FEEDBACK]), size = effect[EFFECT_TIME];
	const int shimmer = effect[EFFECT_SHIFT];

	int32_t loss = (DECAY_HOLD - decay) * (2 * KNOB_ONE - size) / DECAY_OPEN * 4;

	for (int x = TAIL_START; x < COLUMNS; x += TAIL_STEP) {
		random = random * RANDOM_FACTOR + RANDOM_ADD;
		swell += (LEVEL_ONE - swell) / (4 + size / 8);
		int32_t level = times(times(wet, swell), static_cast<int32_t>(random >> 17) / 2 + LEVEL_ONE / 2);
		bool high = static_cast<int32_t>(random >> 8 & 127) < shimmer;

		echo(view, x, level * (32 + effect[EFFECT_DAMPING] * 3 / 4) / KNOB_ONE, 1, high ? COLOR_WHITE : COLOR_YELLOW);
		echo(view, x, -level * (KNOB_ONE + 16 - effect[EFFECT_SPREAD]) / (KNOB_ONE + 16), 1, COLOR_GOLD);
		wet -= times(wet, loss);
	}
}

/* Columns from echo to echo, for so many semitones up. */
static int octave_step(int columns, int semitones)
{
	int octaves = (semitones + 8 * OCTAVE) / OCTAVE - 8, rest = semitones - octaves * OCTAVE;

	columns -= columns * rest / (2 * OCTAVE);	/* straight from octave to octave */
	columns = octaves > 0 ? columns >> octaves : columns << -octaves;
	return columns < ECHO_STEP_MIN ? ECHO_STEP_MIN : columns;
}

/* A dial with its modulation by an envelope: the first of the two of Time, one for each of the others. The picture does not
   follow LFOs: the host does not know exactly where they are. */
int effect_moved(const int16_t *params, int knob)
{
	const int source = SP_EFFECT + (knob == 1 ? 7 : 7 + 2 * knob);

	return params[source] < k::GRAPH_AMP_ENV ? params[SP_EFFECT + knob] : moved_value(params, SP_EFFECT + knob, source);
}

bool effect_picture_draw(MainView *view, int kind)
{
	if (kind != GRAPH_EFFECT)
		return false;
	const int16_t *params = part_records[part_state[k::SEL_PART]].params;
	int16_t effect[EFFECT_SPREAD + 1];

	effect[EFFECT_TYPE] = params[SP_EFFECT];
	for (int knob = 1; knob <= EFFECT_SPREAD; knob++)
		effect[knob] = effect_moved(params, knob);
	int type = effect[EFFECT_TYPE], mix = type == EFFECT_OFF ? 0 : effect[EFFECT_MIX];
	int32_t wet = least(2 * mix, KNOB_ONE) * (LEVEL_ONE / KNOB_ONE);

	lcd_fill_rect(view->display, view->x, view->y, view->width, view->height, COLOR_BLACK);
	lcd_draw_hline(view->display, view->x + LEFT, view->y + MIDDLE, COLUMNS, COLOR_RULE);
	if (type == EFFECT_HALL)
		tail_draw(view, effect, wet);
	else if (type > EFFECT_HALL)
		bands_draw(view, effect, wet);
	else if (type != EFFECT_OFF)
		climb_draw(view, effect, wet, octave_step(TIME_STEP_LAST, TIME_LAST - effect[EFFECT_TIME]));
	echo(view, 0, least(2 * (KNOB_ONE - mix), KNOB_ONE) * (LEVEL_ONE / KNOB_ONE), 2, COLOR_WHITE);
	if (params[SP_EFFECT_LOCK] != 0)
		lcd_draw_glyph_string(view->display, view->x + LOCK_X, view->y + 1, "LOCK", &font_default, COLOR_YELLOW, COLOR_BLACK);
	return true;
}
