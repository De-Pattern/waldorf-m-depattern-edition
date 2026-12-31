/* The picture of a warp: a cycle of a sine as the mode and the amount of the sound change it, over the plain cycle.
   The laws are those of the DSP in whole numbers: phases, amounts and other parts of a whole count 65536 for 1, samples
   32768. The code of the host has no floating point. */
#include <stdio.h>
#include <string.h>
#include "host_constants.h"
#include "screens.h"
#include "sound.h"
#include "moving.h"
#include "warp.h"
#include "warp_page.h"

enum {
	ONE = 1 << 16,
	HALF = ONE / 2,
	SAMPLE_BITS = 15,
	SAMPLE_ONE = 1 << SAMPLE_BITS,
	SYNC_RANGE = 15,		/* Sync goes up to 16 waves in a cycle */
	BEND_MAX = ONE * 8 / 10,
	ASYM_MAX = ONE * 4 / 10,	/* the way of the middle of the wave to either side */
	MIRROR_FIRST = ONE / 20,
	STEP_BITS = 10,			/* the steps of Quantize count 1024 for 1 */
	STEP_ONE = 1 << STEP_BITS,
	QUANTIZE_FIRST = 2,
	QUANTIZE_RANGE = 1022,
	FM_CYCLES = 8,			/* the modulator moves the phase by up to this */
	COLUMNS = 300,
	LEFT = 10,
	RIGHT = LEFT + COLUMNS,
	MIDDLE = 57,			/* the text has the top 14 lines */
	HEIGHT = 41,			/* of a full sample above and below the middle */
	GLYPH_WIDTH = 8,
	AMOUNT_MAX = 127,		/* the whole amount */
	AMOUNT_CENTRE = 64,
	PWM_WIDTH_MIN = ONE / 128,
};

static int32_t part_of(int32_t x, int32_t whole)
{
	return static_cast<int64_t>(x) * whole >> 16;
}

/* The amount of the law: 0 to 1, for the modes with a centre -1 to 1. */
static int32_t law_amount(int mode, int amount)
{
	if (mode != WARP_BEND_BOTH && mode != WARP_ASYM_BOTH)
		return amount * ONE / AMOUNT_MAX;
	amount -= AMOUNT_CENTRE;
	return amount * ONE / (amount > 0 ? AMOUNT_MAX - AMOUNT_CENTRE : AMOUNT_CENTRE);
}

static int32_t pwm_width(int32_t a)
{
	return a < ONE - PWM_WIDTH_MIN ? ONE - a : PWM_WIDTH_MIN;
}

/* A parabola, bent towards the sine: at most 0.1 % off. */
static int32_t sine(uint32_t phase)
{
	enum { LINEAR = SAMPLE_ONE * 775 / 1000, SQUARE = SAMPLE_ONE - LINEAR };
	int32_t x = phase % HALF, y = x * (HALF - x) >> (SAMPLE_BITS - 2);

	y = y * (LINEAR + (y * SQUARE >> SAMPLE_BITS)) >> SAMPLE_BITS;
	return phase & HALF ? -y : y;
}

/* From 0 to 1 in two straight lines that meet at (at, 1/2). */
static uint32_t knee(uint32_t at, uint32_t phase)
{
	return phase < at ? phase * HALF / at : HALF + (phase - at) * HALF / (ONE - at);
}

/* s / (s + k (1 - s)) over the first half of the cycle and mirrored over the second, k = (1 + turn) / (1 - turn). */
static uint32_t bend(int32_t turn, uint32_t phase)
{
	uint32_t s = phase < HALF ? phase : ONE - phase;
	uint32_t part = s * ((ONE - turn) / 2), rest = (HALF - s) * ((ONE + turn) / 2);
	uint32_t bent = part / ((part + rest) / HALF);

	return phase < HALF ? bent : ONE - bent;
}

static uint32_t sync_ratio(int32_t a)
{
	return ONE + SYNC_RANGE * part_of(part_of(a, a), a);
}

static uint32_t quantize_steps(int32_t a)
{
	int32_t left = ONE - a, squared = part_of(left, left);

	return QUANTIZE_FIRST * STEP_ONE + (QUANTIZE_RANGE * part_of(part_of(squared, squared), left) >> (16 - STEP_BITS));
}

/* The nearest of the steps. */
static uint32_t quantize(uint32_t steps, uint32_t phase)
{
	int32_t over = ((static_cast<uint64_t>(phase) * steps >> STEP_BITS) + HALF) % ONE;

	return phase + (HALF - over) * STEP_ONE / static_cast<int32_t>(steps);
}

static int32_t window(int mode, uint32_t phase)
{
	uint32_t edge = phase < HALF ? phase : ONE - phase;

	if (mode == WARP_SYNC_WINDOW)
		return sine(phase / 2);
	return mode == WARP_SYNC || edge >= ONE / 4 ? SAMPLE_ONE : sine(edge);
}

/* A sample of the warped sine. The other oscillator plays a sine an octave higher; AM and RM are drawn to fit the view. */
static int32_t warped(int mode, int32_t a, uint32_t phase, int32_t noise)
{
	int32_t plain = sine(phase), other = mode == WARP_FM_NOISE ? noise : sine(2 * phase);
	int32_t shift = mode == WARP_BEND_MINUS || mode == WARP_ASYM_MINUS ? -a : a, width = pwm_width(a);
	int32_t depth = 2 * part_of(other, a), full;

	switch (mode) {
	case WARP_SYNC:
	case WARP_SYNC_HALF:
	case WARP_SYNC_WINDOW:
		return sine(static_cast<uint64_t>(phase) * sync_ratio(a) >> 16) * window(mode, phase) >> SAMPLE_BITS;
	case WARP_BEND_PLUS:
	case WARP_BEND_MINUS:
	case WARP_BEND_BOTH:
		return sine(bend(part_of(BEND_MAX, shift), phase));
	case WARP_PWM:
		return static_cast<int32_t>(phase) < width ? sine((phase << 16) / width) : 0;
	case WARP_ASYM_PLUS:
	case WARP_ASYM_MINUS:
	case WARP_ASYM_BOTH:
		return sine(knee(HALF - part_of(ASYM_MAX, shift), phase));
	case WARP_FLIP:
		return (static_cast<int32_t>(phase) < 2 * a) != (static_cast<int32_t>(phase) < 2 * a - ONE) ? -plain : plain;
	case WARP_MIRROR:
		return sine(knee(MIRROR_FIRST + part_of(ONE - 2 * MIRROR_FIRST, a), 2 * (phase < HALF ? phase : ONE - phase)));
	case WARP_QUANTIZE:
		return sine(quantize(quantize_steps(a), phase));
	case WARP_FM:
	case WARP_FM_NOISE:
		a = part_of(a, a);
		return sine(phase + part_of(other, part_of(a, a)) * (FM_CYCLES * ONE / SAMPLE_ONE));
	case WARP_MASK:
		return sine(phase ^ warp_mask((a * WARP_MASK_MAX + HALF) >> 16) << (15 - WARP_MASK_BITS));
	case WARP_PD: {
		int32_t way = (phase + ONE / 4) % HALF - ONE / 4, rest = way < 0 ? -ONE / 4 : ONE / 4;
		int32_t slow = ONE - part_of(ONE - ONE / WARP_PD_SLOPE, a);
		way = way * (way < 0 ? -4 : 4) >= slow ? rest : (way << 14) / (slow >> 2);
		return sine(((phase + ONE / 4) & HALF) + way);
	}
	case WARP_CLOUD: {
		/* Eight grains: each falls on its way, and some play higher. */
		enum { GRAIN_BITS = 13, HIGHER = 0x6d39 };
		const int32_t way = phase & ((1 << GRAIN_BITS) - 1), higher = HIGHER >> (phase >> GRAIN_BITS) * 2 & 3;
		return sine(phase * (1 + ((higher * a + HALF) >> 16))) * (SAMPLE_ONE - part_of(way * 4, a)) >> SAMPLE_BITS;
	}
	case WARP_AM:
	case WARP_RM:
		full = SAMPLE_ONE + (mode == WARP_AM ? a : a / 2);
		depth += SAMPLE_ONE - (mode == WARP_AM ? 0 : a / 2);
		return plain * (depth / 4) / (full / 4);
	}
	return plain;
}

static void column(LcdBus *lcd, int x, int middle, int from, int to, int color)
{
	int top = from > to ? from : to, bottom = from > to ? to : from;

	lcd_draw_vline(lcd, x, middle - top, top - bottom + 1, color);
}

void warp_unit_text(int mode, int amount, char *out)
{
	int32_t a = law_amount(mode, amount);
	uint32_t ratio = sync_ratio(a), steps = quantize_steps(a), tenths = (steps * 10 + STEP_ONE / 2) >> STEP_BITS;

	*out = 0;
	if (mode >= WARP_SYNC && mode <= WARP_SYNC_WINDOW)
		snprintf(out, UNIT_TEXT_SIZE, "x%i.%02i", static_cast<int>(ratio >> 16), static_cast<int>(ratio % ONE * 100 >> 16));
	else if (mode == WARP_PWM)
		snprintf(out, UNIT_TEXT_SIZE, "%i%%", static_cast<int>((pwm_width(a) * 100 + HALF) >> 16));
	else if (mode == WARP_QUANTIZE && a == 0)
		return;		/* the plain wave */
	else if (mode == WARP_QUANTIZE && tenths < 1000)
		snprintf(out, UNIT_TEXT_SIZE, "%i.%i steps", static_cast<int>(tenths / 10), static_cast<int>(tenths % 10));
	else if (mode == WARP_QUANTIZE)
		snprintf(out, UNIT_TEXT_SIZE, "%i steps", static_cast<int>(steps >> STEP_BITS));
}

bool warp_picture_draw(MainView *view, int kind)
{
	if (kind < GRAPH_WARP1)
		return false;
	int oscillator = kind - GRAPH_WARP1;
	const int16_t *params = part_records[part_state[k::SEL_PART]].params;
	int mode = params[SP_WAVE1_WARP + oscillator];
	int amount = moved_value(params, SP_WAVE1_METAPARAM + oscillator * (SP_WAVE2_METAPARAM - SP_WAVE1_METAPARAM), SP_WAVE1_METAPARAM + 1 + oscillator * (SP_WAVE2_METAPARAM - SP_WAVE1_METAPARAM));
	int32_t a = law_amount(mode, amount);
	int middle = view->y + MIDDLE, last = 0, last_plain = 0;
	uint32_t random = 1;
	char text[UNIT_TEXT_SIZE];

	lcd_fill_rect(view->display, view->x, view->y, view->width, view->height, COLOR_BLACK);
	for (int i = 0; i < COLUMNS; i++) {
		uint32_t phase = (i * ONE + HALF) / COLUMNS;

		random = random * 1103515245 + 12345;	/* the generator of the C standard */
		int plain = HEIGHT * sine(phase) >> SAMPLE_BITS;
		int sample = HEIGHT * warped(mode, a, phase, static_cast<int32_t>(random) >> 16) >> SAMPLE_BITS;

		column(view->display, LEFT + i, middle, 0, sample, COLOR_GOLD);
		column(view->display, LEFT + i, middle, last_plain, plain, COLOR_RULE);
		column(view->display, LEFT + i, middle, last, sample, COLOR_YELLOW);
		last = sample;
		last_plain = plain;
	}
	warp_unit_text(mode, amount, text);
	lcd_draw_glyph_string(view->display, RIGHT - GLYPH_WIDTH * strlen(text), view->y + 1, text, &font_default, COLOR_YELLOW, 0);
	return true;
}
