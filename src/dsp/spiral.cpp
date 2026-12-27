#include "spiral.h"
#include <math.h>
#include <string.h>
#include "dsp_feature.h"
#include "echo_ring.h"

namespace spiral {

namespace {

using shared::BLOCK;

constexpr float STEPS = 127;
/* Two chains of two allpass filters make a pair a quarter turn apart. */
constexpr float A1 = -0.936009f, A2 = -0.00993f, B1 = -0.989112f, B2 = -0.720641f;
constexpr float DELAY_GLIDE = 1.0f / 512;		/* of the way in a sample */
constexpr float FILTER_DELAY = 0.5f;			/* of the mean of two samples in the loop */
constexpr float SHIFT_CUBE = 809.0f / 128 / 8388608;
constexpr float SPREAD_SQUARE = 105.0f / 256 / 8388608;
constexpr float RESTORE = 1.0f / 2048;			/* back to no turn, in a sample */
constexpr float OPENS = 8;				/* steps of Feedback over which the input opens */

/* Both parts back to a length of 1. */
inline void straighten(float &a, float &b)
{
	const float gain = 1.5f - 0.5f * (a * a + b * b);

	a *= gain;
	b *= gain;
}

}

void clear(State &s)
{
	echo::ring_clear();
	memset(&s, 0, sizeof s);
	s.turn_cos = s.side_cos = 1;
}

void run(State &s, const float *in, shared::Sides out, const Settings &to)
{
	constexpr uint32_t pairs = echo::RING / 2;
	const float below = STEPS - to.feedback;
	const float loop_to = (32276 - 243.0f / 128 * below * below) / 32768;
	/* Close to .5 (1 - g^2)^.65: the echoes together are as loud with every Feedback. */
	const float input_to = (419430 + 18165 * below + 91 * below * below) * (1.0f / 8388608) * fminf(to.feedback * (1 / OPENS), 1);
	const float input_step = s.input.step(input_to), loop_step = s.loop.step(loop_to);
	const float damping_step = s.damping.step(to.damping * shared::DAMPING_STEP);
	const float delay_to = fminf(to.time, (float)(pairs - 2)) - FILTER_DELAY;
	const float turn = SHIFT_CUBE * to.shift * to.shift * to.shift, keep = 1 / sqrtf(1 + turn * turn);
	const float side = SPREAD_SQUARE * to.spread * to.spread;
	const float turn_back = turn == 0 ? RESTORE : 0, side_back = side == 0 ? RESTORE : 0;
	State v = s;

	if (v.delay == 0)
		v.delay = delay_to;
	for (int i = 0; i < BLOCK; i++) {
		v.input.now += input_step;
		v.loop.now += loop_step;
		v.damping.now += damping_step;

		const float x = in[i] * v.input.now;
		const float a = v.in + A1 * (x - v.chain[0]), b = v.in + B1 * (x - v.chain[2]);
		const float real = v.chain[0] + A2 * (a - v.chain[1]), imaginary = v.chain[2] + B2 * (b - v.chain[3]);
		v.in = x;
		v.chain[0] = a;
		v.chain[1] = real;
		v.chain[2] = b;
		v.chain[3] = imaginary;

		v.delay += (delay_to - v.delay) * DELAY_GLIDE;
		const uint32_t whole = (uint32_t)v.delay;
		const float part = v.delay - (float)whole;
		const uint32_t place = v.write >= whole ? v.write - whole : v.write + pairs - whole;
		const int16_t *newer = echo::ring_word(2 * place), *older = echo::ring_word(2 * (place != 0 ? place - 1 : pairs - 1));
		const float gain = v.loop.now * (0.5f / echo::RING_ONE);
		const float r = (newer[0] + part * (older[0] - newer[0])) * gain, j = (newer[1] + part * (older[1] - newer[1])) * gain;

		const float sine = (v.turn_sin + turn * v.turn_cos) * keep;
		v.turn_cos = (v.turn_cos - turn * v.turn_sin) * keep + turn_back;
		v.turn_sin = sine;
		const float turned_r = v.turn_cos * r - sine * j, turned_j = v.turn_cos * j + sine * r;
		const float left = turned_r + v.turned[0], right = turned_j + v.turned[1];
		v.turned[0] = turned_r;
		v.turned[1] = turned_j;
		v.echo[0] = left + v.damping.now * (v.echo[0] - left);
		v.echo[1] = right + v.damping.now * (v.echo[1] - right);

		int16_t *to_ring = echo::ring_word(2 * v.write);
		to_ring[0] = echo::ring_value(real + v.echo[0], v.lost[0]);
		to_ring[1] = echo::ring_value(imaginary + v.echo[1], v.lost[1]);
		if (++v.write == pairs)
			v.write = 0;

		/* The sides turn opposite ways. */
		v.side_cos += side_back + side * v.side_sin;
		v.side_sin -= side * v.side_cos;
		out[0][i] = v.side_cos * left + v.side_sin * right;
		out[1][i] = v.side_cos * right + v.side_sin * left;
	}
	straighten(v.turn_cos, v.turn_sin);
	straighten(v.side_cos, v.side_sin);
	s = v;
}

}
