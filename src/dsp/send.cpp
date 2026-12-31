#include "send.h"
#include <math.h>
#include "fastmath.h"
#include "sample_format.h"

namespace send {

using shared::BLOCK;
constexpr float FILTER_TOP = 0.8f;		/* the most that a pole goes in a sample */

FilterSettings filter_settings(float hz, float resonance)
{
	const float part = fminf(1 - fastpow2(hz * (-2 * 3.14159265f * 1.442695f / shared::SAMPLE_RATE)), FILTER_TOP);

	/* The four poles come one sample late each, so a high resonance would run away near the top. */
	return {part, fmaxf(resonance, 0) * (1 - part) * (1 - part)};
}

/* The poles hold the numbers of the converter, from its middle: the level brings them to 1. */
void add(Filter &f, const FilterSettings &to, const uint16_t *block, float *input, float from_level, float to_level)
{
	float a = f.pole[0], b = f.pole[1], c = f.pole[2], d = f.pole[3];
	const float part = to.part, resonance = to.resonance, step = (to_level - from_level) * (1 / SAMPLE_SCALE / BLOCK);
	float level = from_level * (1 / SAMPLE_SCALE);

	_Pragma("GCC unroll 4")
	for (int i = 0; i < BLOCK; i++) {
		const float x = (float)(block[i] - (int)SAMPLE_CENTRE) - resonance * d;
		d += part * (c - d);
		c += part * (b - c);
		b += part * (a - b);
		a += part * (x - a);
		level += step;
		input[i] += level * d;
	}
	f.pole[0] = a;
	f.pole[1] = b;
	f.pole[2] = c;
	f.pole[3] = d;
}

}
