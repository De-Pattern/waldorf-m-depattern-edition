/* The picture of the effect: what a click becomes, over 1.2 seconds. Carter shows its taps, the echoes of
   Grains climb or fall in pieces, a Hall gives a tail that swells and fades, and the Vocoder has bands. Whole numbers: levels count 32768 for 1. The code of the host has no floating point. */
#include "effect_slot.h"
#include "host_constants.h"
#include "screens.h"

enum {
	LEVEL_BITS = 15,
	LEVEL_ONE = 1 << LEVEL_BITS,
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
static void climbing_echo(const MainView *view, int x, int32_t level, int climb, int color)
{
	int height = HEIGHT * level >> LEVEL_BITS, top = -climb - height, bottom = -climb + height;

	top = top < -HEIGHT ? -HEIGHT : top;
	bottom = least(bottom, HEIGHT);
	if (top <= bottom && x < COLUMNS)
		lcd_fill_rect(view->display, view->x + LEFT + x, view->y + MIDDLE + top, 2, bottom - top + 1, color);
}

static void climb_draw(const MainView *view, const int16_t *effect, int32_t wet, int step)
{
	int32_t gain = effect[EFFECT_FEEDBACK] * (LEVEL_ONE / KNOB_ONE);
	int climb = 0, by = 0, pieces = 1;

	if (effect[EFFECT_TYPE] == EFFECT_GRAINS) {
		pieces = PIECES;
		by = (effect[EFFECT_SHIFT] - EFFECT_CENTRE) * SEMITONE_CLIMB;
	}
	for (int x = step; x < COLUMNS && wet != 0; x += step) {
		climb += by;
		for (int i = 0; i < pieces; i++)
			climbing_echo(view, x + i * PIECE_STEP, wet / 2 >> i, climb >> CLIMB_BITS, i == 0 ? COLOR_YELLOW : COLOR_GOLD);
		/* Taps between the echoes of the last one. */
		for (int tap = 1; pieces == 1 && tap < TAPS_SHOWN; tap++)
			climbing_echo(view, x - step * tap / TAPS_SHOWN - (tap & 1) * 2, wet / 3, 0, COLOR_GOLD);
		wet = times(wet, gain);
	}
}

/* The bands, moved by Formant, and the drops of Water, which climb with Bend. */
static void bands_draw(const MainView *view, const int16_t *effect, int32_t wet)
{
	for (int band = 0; band < BANDS_SHOWN; band++) {
		int x = band * BAND_STEP + effect[EFFECT_SHIFT] - EFFECT_CENTRE + BAND_STEP;

		int32_t level = times(wet, LEVEL_ONE - (band * 7 & 15) * (LEVEL_ONE / 20));

		if (effect[EFFECT_TYPE] == EFFECT_WATER) {
			const int bubble = effect[EFFECT_FEEDBACK];

			x = band * BAND_STEP + BAND_STEP;
			for (int drop = 1; drop <= 3; drop++)	/* smaller and smaller */
				if ((band * 5 + drop * 3) % 16 * 8 < bubble)
					climbing_echo(view, x + drop * PIECE_STEP, times(wet, LEVEL_ONE / 8) / drop,
						      drop * (effect[EFFECT_SHIFT] - EFFECT_CENTRE) / 6, COLOR_WHITE);
			level = times(level, LEVEL_ONE - bubble * (LEVEL_ONE / 200));
		}
		climbing_echo(view, x < 0 ? COLUMNS : x, level, 0, band & 1 ? COLOR_GOLD : COLOR_YELLOW);
	}
}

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

		echo(view, x, level, 1, high ? COLOR_WHITE : COLOR_YELLOW);
		echo(view, x, -level, 1, COLOR_GOLD);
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

bool effect_picture_draw(MainView *view, int kind)
{
	if (kind != GRAPH_EFFECT)
		return false;
	const int16_t *effect = &part_records[part_state[k::SEL_PART]].params[SP_EFFECT];
	int type = effect[EFFECT_TYPE], mix = type == EFFECT_OFF ? 0 : effect[EFFECT_MIX];
	int32_t wet = least(2 * mix, KNOB_ONE) * (LEVEL_ONE / KNOB_ONE);

	lcd_fill_rect(view->display, view->x, view->y, view->width, view->height, COLOR_BLACK);
	lcd_draw_hline(view->display, view->x + LEFT, view->y + MIDDLE, COLUMNS, COLOR_RULE);
	if (type == EFFECT_HALL)
		tail_draw(view, effect, wet);
	else if (type >= EFFECT_VOCODER)
		bands_draw(view, effect, wet);
	else if (type != EFFECT_OFF)
		climb_draw(view, effect, wet, octave_step(TIME_STEP_LAST, TIME_LAST - effect[EFFECT_TIME]));
	echo(view, 0, least(2 * (KNOB_ONE - mix), KNOB_ONE) * (LEVEL_ONE / KNOB_ONE), 2, COLOR_WHITE);
	if (effect[SP_EFFECT_LOCK - SP_EFFECT] != 0)
		lcd_draw_glyph_string(view->display, view->x + LOCK_X, view->y + 1, "LOCK", &font_default, COLOR_YELLOW, COLOR_BLACK);
	return true;
}
