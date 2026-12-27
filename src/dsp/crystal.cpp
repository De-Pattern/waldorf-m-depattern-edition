#include "crystal.h"
#include <math.h>
#include <string.h>
#include "dsp_feature.h"
#include "echo_ring.h"

namespace crystal {

namespace {

using shared::BLOCK;

constexpr float STEPS = 127;
constexpr float FEEDBACK_MOST = 0.95f;
constexpr float GLIDE = 1.0f / 1024;		/* of the way in a sample: both alike, so no head passes the newest word */

/* The ring so many samples before the newest word, between two of them. */
inline float head(uint32_t write, float distance)
{
	const uint32_t whole = (uint32_t)distance;
	const float part = distance - (float)whole;
	const uint32_t place = write >= whole ? write - whole : write + echo::RING - whole;
	const float newer = *echo::ring_word(place), older = *echo::ring_word(place != 0 ? place - 1 : echo::RING - 1);

	return (newer + part * (older - newer)) * (1 / echo::RING_ONE);
}

}

void clear(State &s)
{
	echo::ring_clear();
	memset(&s, 0, sizeof s);
}

void run(State &s, const float *in, shared::Sides out, const Settings &to)
{
	const float f = to.feedback, square = f * f;
	/* Close to .25 sqrt(1 - g^2): the echoes together are as loud with every Feedback. */
	const float input_step = s.input.step((4194304 - 84 * square - 3.0f / 512 * square * square) * (0.5f / 8388608));
	const float loop_step = s.loop.step(f * (FEEDBACK_MOST / STEPS));
	const float damping_step = s.damping.step(to.damping * shared::DAMPING_STEP);
	const float half_to = to.half_window, room = (float)(echo::RING - 2) - 2 * half_to;
	const float middle_to = fminf(to.time, room) + half_to;
	State v = s;

	if (v.half == 0) {
		v.half = half_to;
		v.middle = middle_to;
	}
	const float step = (1 - to.ratio) / v.half;
	for (int i = 0; i < BLOCK; i++) {
		v.input.now += input_step;
		v.loop.now += loop_step;
		v.damping.now += damping_step;
		*echo::ring_word(v.write) = echo::ring_value(in[i] * v.input.now + v.loop.now * v.echo, v.lost);

		const float size = fabsf(v.phase), other = v.phase < 0 ? v.phase + 1 : v.phase - 1;
		const float first = (1 - size) * head(v.write, v.middle + v.half * v.phase);
		const float second = size * head(v.write, v.middle + v.half * other), sum = first + second;
		if (++v.write == echo::RING)
			v.write = 0;

		out[0][i] = first + sum;
		out[1][i] = second + sum;
		v.echo = sum + v.damping.now * (v.echo - sum);
		v.phase += step;
		if (v.phase >= 1)
			v.phase -= 2;
		else if (v.phase < -1)
			v.phase += 2;
		v.middle += (middle_to - v.middle) * GLIDE;
		v.half += (half_to - v.half) * GLIDE;
	}
	s = v;
}

}
