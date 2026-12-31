/* The two LFO LEDs of the current part. In 1.11 they stand still in the Slow and Fast ranges and near the ends of the
   symmetry, and a symmetry changes the length of the cycle. */
#include "feature.h"
#include "app_task.h"
#include "lfo_led.h"
#include "moving.h"
#include "panel.h"
#include "system.h"

enum LfoShape { LFO_SINE, LFO_TRIANGLE, LFO_SQUARE, LFO_RANDOM, LFO_SAMPLE_HOLD };
enum LfoRange { LFO_NORMAL, LFO_SLOW, LFO_FAST };
enum {
	LFOS = 2,
	SLOW_DIVISOR = 10,
	FAST_FACTOR = 4,
	SYMMETRY_CENTER = 64,
	SYMMETRY_LIMIT = 58,		/* short of both ends, where a half of the cycle has no length */
	PHASE_TO_LEVEL_SHIFT = 23,	/* a cycle is 2^32 of phase and 512 of level */
	PHASE_TO_SINE_SHIFT = 24,	/* and 256 entries of the sine table */
	PHASE_TO_CONTROL_SHIFT = 25,	/* and 128 of the symmetry control */
	LED_BITS = 8,
	LED_MAX = (1 << LED_BITS) - 1,
};
constexpr uint32_t PHASE_HALF = 1u << 31;
constexpr float PHASE_CYCLE = 4294967296.0f;
constexpr float SINE_LEVEL = 127.5f;
constexpr uint32_t RANDOM_FACTOR = 1664525, RANDOM_STEP = 1013904223;	/* a linear congruential generator */

FEATURE_RAM static struct {
	uint32_t phase[LFOS];
	uint8_t level[LFOS];	/* 0 to LED_MAX */
	uint8_t cycles[LFOS];	/* counted, for the mark in the picture */
} leds;
FEATURE_RAM static uint32_t random_state;

/* The symmetry as -58 to 58 in the bytes 1.11 has a float in. The part view passes a negative parameter as its low byte
   plus 64, so only the low byte counts. */
static void symmetry_store(unsigned field, uint8_t control)
{
	int symmetry = control - SYMMETRY_CENTER;

	if (symmetry > SYMMETRY_LIMIT)
		symmetry = SYMMETRY_LIMIT;
	if (symmetry < -SYMMETRY_LIMIT)
		symmetry = -SYMMETRY_LIMIT;
	lfo_led_field<int32_t>(field) = symmetry;
}

void lfo_led_set_lfo1_symmetry(int32_t control)
{
	symmetry_store(k::LFO_STATE_LFO1_SYMMETRY, control);
}

void lfo_led_set_lfo2_symmetry(int32_t control)
{
	symmetry_store(k::LFO_STATE_LFO2_SYMMETRY, control);
}

/* The step of a millisecond. */
static uint32_t led_speed(unsigned base)
{
	unsigned range = lfo_led_field<uint16_t>(base + k::LFO_STATE_LFO1_RANGE);
	uint32_t step = static_cast<uint32_t>(lfo_led_field<float>(base + k::LFO_STATE_LFO1_RATE) * PHASE_CYCLE);

	return range == LFO_SLOW ? step / SLOW_DIVISOR : range != LFO_NORMAL ? step * FAST_FACTOR : step;
}

/* One step of an LFO. Of Sine and Triangle the symmetry makes one half of the cycle shorter and the other longer. */
static void led_step(unsigned lfo, unsigned base, int symmetry)
{
	uint32_t &phase = leds.phase[lfo];
	uint8_t &level = leds.level[lfo];
	unsigned shape = lfo_led_field<uint16_t>(base + k::LFO_STATE_LFO1_SHAPE);
	uint32_t old = phase;
	uint32_t step = led_speed(base);

	if (shape <= LFO_TRIANGLE)
		step = step / (SYMMETRY_CENTER + (old < PHASE_HALF ? -symmetry : symmetry)) * SYMMETRY_CENTER;
	phase = old + step;

	bool wrapped = phase < old;

	leds.cycles[lfo] += wrapped;

	switch (shape) {
	case LFO_SINE:
		level = static_cast<int>((lfo_sine_table[old >> PHASE_TO_SINE_SHIFT] + 1.0f) * SINE_LEVEL);
		break;
	case LFO_TRIANGLE:
		level = (old < PHASE_HALF ? old : ~old) >> PHASE_TO_LEVEL_SHIFT;
		break;
	case LFO_SQUARE:
		level = static_cast<int>(old >> PHASE_TO_CONTROL_SHIFT) >= SYMMETRY_CENTER + symmetry ? LED_MAX : 0;
		break;
	case LFO_RANDOM:
		if (old < PHASE_HALF && phase >= PHASE_HALF) {
			random_state = random_state * RANDOM_FACTOR + RANDOM_STEP;
			level = random_state >> (32 - LED_BITS);
		}
		break;
	case LFO_SAMPLE_HOLD:
		if (wrapped)
			level = leds.level[lfo ^ 1];
		break;
	}
	panel_led_set_level(LED_LFO1 + lfo, 1, ss_brightness.lfo_leds * level >> LED_BITS);
}

void lfo_leds_update()
{
	led_step(0, k::LFO_STATE_LFO1_SHAPE, lfo_led_field<int32_t>(k::LFO_STATE_LFO1_SYMMETRY));
	led_step(1, k::LFO_STATE_LFO2_SHAPE, lfo_led_field<int32_t>(k::LFO_STATE_LFO2_SYMMETRY));
}

int lfo_level(unsigned lfo)
{
	return leds.level[lfo] * (2 * LEVEL_ONE / LED_MAX) - LEVEL_ONE;
}

/* 1.11 draws 364 columns for a second, but at least a cycle. The mark goes through the whole cycles of the picture. */
int lfo_column(unsigned lfo)
{
	enum { COLUMNS = 300 };
	const uint32_t step = led_speed(lfo * k::LFO_STATE_LFO2_SHAPE) >> 4;
	uint32_t cycle = step < 1563368620u / (COLUMNS * 16) ? COLUMNS * 16 : 1563368620u / step;	/* 0.364 * 2^32, sixteenths */

	cycle += !cycle;
	return (leds.cycles[lfo] % (COLUMNS * 16 / cycle) * cycle + (cycle * (leds.phase[lfo] >> 16) >> 16)) >> 4;
}
