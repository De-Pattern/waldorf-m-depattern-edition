/* Cloud: what both engines share. */
#pragma once
#include "warp_state.h"

namespace warp {

/* ---- Cloud ----
   Two grains of the wave fade into each other all the time. Each takes its wave from around the position in the wavetable,
   begins somewhere else in it, and can play an octave, an octave and a fifth, or two octaves higher. It runs on the phase of
   the note, so that the cloud stays in tune. */

constexpr uint32_t GRAIN_STEP = (uint32_t)(CYCLE / (80000 * 0.070f));	/* both grains take 70 to 140 ms: one begins every 35 to 70 ms */
constexpr float WAVES_AWAY = 20;
constexpr float SHIFT_MAX = 0.4f;		/* of a cycle: with more, two grains can cancel each other */

static inline uint32_t draw(uint32_t &generator) { return generator = generator * 1664525u + 1013904223u; }
static inline float draw_part(uint32_t &generator) { return from_fixed<32>(float_register(draw(generator) >> 1)) * 2; }

static inline void new_grain(Cloud::Grain &g, float a, uint32_t &generator)
{
	static const uint8_t higher[8] = { 2, 2, 2, 2, 4, 3, 4, 3 };
	float away = draw_part(generator) - draw_part(generator);
	g.waves = (int8_t)(away * a * WAVES_AWAY);
	g.shift = (uint32_t)((float)draw(generator) * a * SHIFT_MAX);
	g.ratio = draw_part(generator) < 0.6f * a ? higher[draw(generator) >> 29] : 1;
}

/* The start of a block of so many steps: a grain that is silent becomes a new one. Gives the step of the clock. */
static inline uint32_t cloud_step(Cloud &c, uint32_t step, int steps, bool start, float a, uint32_t &generator)
{
	if (start) {
		c.clock = QUARTER_CYCLE;
		new_grain(c.grain[0], a, generator);
		new_grain(c.grain[1], a, generator);
	}
	while (step > GRAIN_STEP)
		step >>= 1;
	uint32_t after = c.clock + step * (uint32_t)steps;
	if (after < c.clock)
		new_grain(c.grain[0], a, generator);
	else if ((after ^ c.clock) & HALF_CYCLE)
		new_grain(c.grain[1], a, generator);
	return step;
}

/* The level of a grain on its way from 0 to 1: up in 2 to 4 ms, then down, first fast and then in a nearly straight line. That
   keeps the grains apart without a click. With little amount the grains blend into each other. */
static inline float grain_level(uint32_t clock, float a)
{
	constexpr float UP = 0.03f, STRAIGHT = 0.4f, LOUDER = 1.25f;
	float t = 2 * from_fixed<32>(float_register(clock >> 1)), d = (1 - t) * (1 / (1 - UP));
	float sharp = t < UP ? t * (1 / UP) : d * (STRAIGHT + (1 - STRAIGHT) * d);
	float u = 2 * fminf(t, 1 - t), soft = u * u * (3 - 2 * u), s = fminf(4 * a, 1.0f);
	return soft + s * (LOUDER * sharp - soft);
}

static inline int near_wave(int wave, int away)
{
	constexpr int LAST = 60;		/* the last three of most wavetables are the same in all of them */
	int to = wave + away;
	return wave > LAST ? wave : to < 0 ? -to : to > LAST ? 2 * LAST - to : to;
}

}
