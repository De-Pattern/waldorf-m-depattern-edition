/* After WATER of FASCIA in RIFT, for the Digitone II: the sound vocodes itself. Here it has drops of its own as well, so that
   a chord that stands still flows too. */
#include "water.h"
#include <math.h>
#include <string.h>
#include "fastmath.h"

namespace water {

namespace {

using shared::BLOCK;

constexpr float STEPS = 127, PI = 3.14159265f;
constexpr int HALF = BLOCK / 2;				/* all of it runs at half the sample rate */
constexpr float HALF_RATE = shared::SAMPLE_RATE / 2;
constexpr float LOWEST = 110, DEPTH_OCTAVES = 3;	/* 110 to 880 Hz */
constexpr float BAND_OCTAVES = 0.62f, HIGHEST = 5600;
constexpr float HEARD_DAMP = 0.33f, PLAYED_DAMP = 0.07f, BODY_DAMP = 1.41f;	/* 1 / Q */
constexpr float ABOVE = 1.06f;				/* the played band lies a little higher */
constexpr float FAST_RISE = 0.4f, FAST_FALL = 0.033f;	/* of the way in a block: 0.8 and 12 ms */
constexpr float SLOW_RISE = 0.02f, SLOW_FALL = 0.0027f;	/* 20 and 150 ms */
constexpr float SWELL_MOST = 4, SWELL_DROP = 2.5f;
constexpr float DROPS_MOST = 0.02f;			/* chance in a block and band: 50 in a second */
constexpr float DROP_LONG = 0.0022f, DROP_OCTAVES = 5;	/* the part that a block takes away: 180 to 6 ms */
constexpr float HIGH_SHORTER = 0.22f;			/* a high drop is a small one */
constexpr float OPENS = 0.45f, DROP_LEVEL = 3, OWN_MOST = 0.85f;
constexpr float BEND_OCTAVES = 1.0f / 64, STEP_MOST = 1.5f;
constexpr float LEVEL_PART = 0.004f, LEVEL_MOST = 5, SILENCE = 1e-7f;
constexpr float PEAK_FALLS = 0.998f, OVER = 1.25f;	/* 200 ms; how far a drop may go over the input */

inline float filter_step(float hz)
{
	const float w = PI / HALF_RATE * hz, w2 = w * w;

	return 2 * w * (1 - w2 * (1.0f / 6 - w2 * (1.0f / 120 - w2 * (1.0f / 5040))));
}

inline float pass(Filter &f, float step, float damp, float in)
{
	f.low += step * f.band;
	f.band += step * (in - f.low - damp * f.band);
	return f.band;
}

inline void follow(float &level, float to, float rise, float fall)
{
	level += (to - level) * (to > level ? rise : fall);
}

}

void clear(State &s)
{
	memset(&s, 0, sizeof s);
	s.random.state = RANDOM_SEED;
	s.level = s.guard = 1;
}

void run(State &s, const float *in, shared::Sides out, const Settings &to)
{
	const float base = LOWEST * fastpow2(to.depth * (DEPTH_OCTAVES / STEPS));
	const float bubble = to.bubble * (1 / STEPS), chance = bubble * bubble * DROPS_MOST, own = bubble * OWN_MOST;
	const float moves = fminf(bubble * 2, 1);
	const float fall = DROP_LONG * fastpow2((1 - to.size * (1 / STEPS)) * DROP_OCTAVES);
	const float bend = to.bend * BEND_OCTAVES, spread = to.spread * (1 / STEPS);
	float skin[HALF], half[2][HALF], body[HALF], skin_sum = 0, wet_sum = 0;

	for (int n = s.begun ? s.next : 0, end = s.begun ? n + 1 : BANDS; n < end; n++) {
		const float step = filter_step(fminf(base * fastpow2(n * BAND_OCTAVES), HIGHEST - 250 * (BANDS - 1 - n)));
		float &now = s.band[n].step;

		now = s.begun ? now + (step - now) * 0.5f : step;
	}
	s.next = (s.next + 1) % BANDS;
	s.begun = true;

	const float split = s.band[0].step * 0.8f;
	Filter first = s.body[0], second = s.body[1];

	for (int i = 0; i < HALF; i++) {
		const float x = 0.5f * (in[2 * i] + in[2 * i + 1]);

		pass(first, split, BODY_DAMP, x);
		pass(second, split, BODY_DAMP, first.low);
		body[i] = second.low;
		skin[i] = x - second.low;
		skin_sum += skin[i] * skin[i];
		half[0][i] = half[1][i] = 0;
	}
	s.body[0] = first;
	s.body[1] = second;

	float shorter = fall;

	for (int n = 0; n < BANDS; n++, shorter += shorter * HIGH_SHORTER) {
		State::Band &b = s.band[n];
		Filter f = b.heard;
		float sum = 0;

		_Pragma("GCC unroll 8")
		for (int i = 0; i < HALF; i++)
			sum += fabsf(pass(f, b.step, HEARD_DAMP, skin[i]));
		b.heard = f;
		sum *= 1.0f / HALF;
		follow(b.fast, sum, FAST_RISE, FAST_FALL);
		follow(b.slow, sum, SLOW_RISE, SLOW_FALL);

		const float ratio = b.fast / (b.slow + SILENCE), swell = fminf(ratio * ratio, SWELL_MOST);

		/* A drop falls where the sound swells, or by chance. */
		if (b.drop < 0.4f && (swell > SWELL_DROP || s.random.unit() < chance)) {
			b.drop = 1;
			b.place = s.random.sides();
		}
		b.open += (b.drop * b.drop - b.open) * OPENS;
		b.drop -= b.drop * fminf(shorter, 0.5f);

		const float gain = PLAYED_DAMP * s.level * (swell + (DROP_LEVEL * b.open - swell) * own);
		const float side = b.place * spread;
		const float left_step = (gain * (1 - side) - b.gain[0]) * (1.0f / HALF);
		const float right_step = (gain * (1 + side) - b.gain[1]) * (1.0f / HALF);
		const float there = fminf(b.step * ABOVE * (1 + bend * (1 - b.drop * moves)), STEP_MOST);
		float left = b.gain[0], right = b.gain[1];

		b.moved += (there - b.moved) * 0.5f;
		f = b.played;
		_Pragma("GCC unroll 8")
		for (int i = 0; i < HALF; i++) {
			const float v = pass(f, b.moved, PLAYED_DAMP, skin[i]);

			left += left_step;
			right += right_step;
			half[0][i] += left * v;
			half[1][i] += right * v;
		}
		b.played = f;
		b.gain[0] = left;
		b.gain[1] = right;
	}
	float most = 0;

	s.peak *= PEAK_FALLS;
	for (int i = 0; i < HALF; i++) {
		wet_sum += half[0][i] * half[0][i] + half[1][i] * half[1][i];
		most = fmaxf(most, fmaxf(fabsf(half[0][i]), fabsf(half[1][i])));
		s.peak = fmaxf(s.peak, fabsf(skin[i]));
	}

	float guard = s.guard;
	const float near = s.peak * OVER / (most + SILENCE), aim = fminf(near, 1);
	const float guard_step = ((aim < guard ? aim : guard + (aim - guard) * 0.02f) - guard) * (1.0f / HALF);

	/* The drops are as loud as what they are made of. */
	s.skin += (skin_sum - s.skin) * LEVEL_PART;
	s.wet += (0.5f * wet_sum - s.wet) * LEVEL_PART;
	const float off = sqrtf((s.skin + SILENCE) / (s.wet + SILENCE));
	s.level = fminf(fmaxf(s.level * (1 + LEVEL_PART * (fminf(off, 2) - 1)), 0.2f), LEVEL_MOST);

	for (int i = 0; i < HALF; i++) {
		guard += guard_step;
		for (int side = 0; side < 2; side++) {
			const float v = half[side][i] * guard + body[i];

			out[side][2 * i] = 0.5f * (s.last[side] + v);
			out[side][2 * i + 1] = s.last[side] = v;
		}
	}
	s.guard = guard;
}

}
