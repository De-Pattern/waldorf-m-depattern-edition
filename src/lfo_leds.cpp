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
	LEVEL_MAX = (1 << LED_BITS) - 1,
};
constexpr uint32_t PHASE_HALF = 1u << 31;
constexpr float PHASE_CYCLE = 4294967296.0f;
constexpr float SINE_LEVEL = 127.5f;
constexpr uint32_t RANDOM_FACTOR = 1664525, RANDOM_STEP = 1013904223;	/* a linear congruential generator */

FEATURE_RAM static struct {
	uint32_t phase;
	uint8_t level;		/* 0 to LEVEL_MAX */
	uint8_t cycles;
} leds[LFOS];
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

/* The phase of a millisecond, without symmetry. */
static uint32_t led_speed(unsigned base)
{
	unsigned range = lfo_led_field<uint16_t>(base + k::LFO_STATE_LFO1_RANGE);
	uint32_t step = static_cast<uint32_t>(lfo_led_field<float>(base + k::LFO_STATE_LFO1_RATE) * PHASE_CYCLE);

	return range == LFO_SLOW ? step / SLOW_DIVISOR : range != LFO_NORMAL ? step * FAST_FACTOR : step;
}

/* One step of an LFO. Of Sine and Triangle the symmetry makes one half of the cycle shorter and the other longer. */
static void led_step(unsigned lfo, unsigned base, int symmetry)
{
	auto &led = leds[lfo];
	unsigned shape = lfo_led_field<uint16_t>(base + k::LFO_STATE_LFO1_SHAPE);
	uint32_t old = led.phase;
	uint32_t step = led_speed(base);

	if (shape <= LFO_TRIANGLE)
		step = step / (SYMMETRY_CENTER + (old < PHASE_HALF ? -symmetry : symmetry)) * SYMMETRY_CENTER;
	led.phase = old + step;

	bool wrapped = led.phase < old;

	led.cycles += wrapped;

	switch (shape) {
	case LFO_SINE:
		led.level = static_cast<int>((lfo_sine_table[old >> PHASE_TO_SINE_SHIFT] + 1.0f) * SINE_LEVEL);
		break;
	case LFO_TRIANGLE:
		led.level = (old < PHASE_HALF ? old : ~old) >> PHASE_TO_LEVEL_SHIFT;
		break;
	case LFO_SQUARE:
		led.level = static_cast<int>(old >> PHASE_TO_CONTROL_SHIFT) >= SYMMETRY_CENTER + symmetry ? LEVEL_MAX : 0;
		break;
	case LFO_RANDOM:
		if (old < PHASE_HALF && led.phase >= PHASE_HALF) {
			random_state = random_state * RANDOM_FACTOR + RANDOM_STEP;
			led.level = random_state >> (32 - LED_BITS);
		}
		break;
	case LFO_SAMPLE_HOLD:
		if (wrapped)
			led.level = leds[lfo ^ 1].level;
		break;
	}
	panel_led_set_level(LED_LFO1 + lfo, 1, ss_brightness.lfo_leds * led.level >> LED_BITS);
}

void lfo_leds_update()
{
	led_step(0, k::LFO_STATE_LFO1_SHAPE, lfo_led_field<int32_t>(k::LFO_STATE_LFO1_SYMMETRY));
	led_step(1, k::LFO_STATE_LFO2_SHAPE, lfo_led_field<int32_t>(k::LFO_STATE_LFO2_SYMMETRY));
}

/* 1.11 draws 364 columns for a second, but at least a cycle. The mark goes through the whole cycles of the picture. */
int lfo_column(unsigned lfo)
{
	enum { COLUMNS = 300 * 16 };		/* in sixteenths */
	constexpr uint32_t SECOND = 1563368620;	/* 0.364 * 2^32: 364 columns are 1000 steps */
	const unsigned base = lfo * k::LFO_STATE_LFO2_SHAPE;
	const auto &led = leds[lfo];
	const uint32_t step = led_speed(base) >> 4;
	uint32_t cycle = step < SECOND / COLUMNS ? COLUMNS : SECOND / step;
	int at = led.phase >> 16;

	cycle += !cycle;
	if (lfo_led_field<uint16_t>(base + k::LFO_STATE_LFO1_SHAPE) <= LFO_TRIANGLE) {	/* the halves take different times */
		const int symmetry = lfo_led_field<int32_t>(lfo ? k::LFO_STATE_LFO2_SYMMETRY : k::LFO_STATE_LFO1_SYMMETRY);

		at += (at < 0x8000 ? -at : at - 0x10000) * symmetry / SYMMETRY_CENTER;
	}
	return (led.cycles % (COLUMNS / cycle) * cycle + (cycle * at >> 16)) >> 4;
}
