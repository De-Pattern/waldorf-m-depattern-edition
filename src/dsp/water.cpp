/* After WATER of FASCIA in RIFT, for the Digitone II: the sound vocodes itself. */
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
constexpr float FAST_RISE = 0.4f, FAST_FALL = 0.033f;	/* of the way in a block: 0.8 and 12 ms, at the usual Size */
constexpr float SIZE_USUAL = 70, SIZE_OCTAVES = 5.0f / 127;	/* 2 to 57 ms */
constexpr float SLOW_RISE = 0.02f, SLOW_FALL = 0.0027f;	/* 20 and 150 ms */
constexpr float SWELL_MOST = 4, SWELL_BEGINS = 2.5f, SWELL_ENDS = 1.5f, PLACE_GLIDE = 0.1f;
/* The shifter: two chains of allpasses a quarter of a wave apart (O. Niemitalo), and a sine. */
constexpr float SHIFT_OCTAVES = 9.97f / 63;		/* 1 kHz at the ends; the first step is a tenth of a Hz */
constexpr float REAL[SHIFT_STAGES] = {0.6923878f * 0.6923878f, 0.9360654322959f * 0.9360654322959f, 0.9882295226860f * 0.9882295226860f,
	0.9987488452737f * 0.9987488452737f};
constexpr float TURNED[SHIFT_STAGES] = {0.4021921162426f * 0.4021921162426f, 0.8561710882420f * 0.8561710882420f,
	0.9722909545651f * 0.9722909545651f, 0.9952884791278f * 0.9952884791278f};
constexpr float BEND_OCTAVES = 1.0f / 64, STEP_MOST = 1.5f;
constexpr float LEVEL_PART = 0.004f, LEVEL_MOST = 5, SILENCE = 1e-7f;
constexpr float PEAK_FALLS = 0.998f, OVER = 1.25f;	/* 200 ms; how far the bands may go over the input */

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

inline void turn(Allpass *stages, const float *factor, float *x)
{
	for (int n = 0; n < SHIFT_STAGES; n++) {
		Allpass &a = stages[n];
		const float k = factor[n];

		for (int i = 0; i < HALF; i += 2) {
			const float x0 = x[i], x1 = x[i + 1];

			x[i] = a.out[0] = k * (x0 + a.out[0]) - a.in[0];
			x[i + 1] = a.out[1] = k * (x1 + a.out[1]) - a.in[1];
			a.in[0] = x0;
			a.in[1] = x1;
		}
	}
}

/* Moves all partials by the same number of Hz. */
inline void shift_run(State &s, float shift, const float *in, float *out)
{
	const float far = fastpow2(fabsf(shift) * SHIFT_OCTAVES) - fastpow2(0);
	const float w = (shift < 0 ? -far : far) * (2 * PI / HALF_RATE), w2 = w * w;
	const float c = 1 - w2 * (0.5f - w2 * (1.0f / 24 - w2 * (1.0f / 720))), d = w * (1 - w2 * (1.0f / 6 - w2 * (1.0f / 120)));
	float real[HALF], turned[HALF];

	for (int i = 0; i < HALF; i++)
		real[i] = turned[i] = in[i];
	turn(s.real, REAL, real);
	turn(s.turned, TURNED, turned);
	/* The length of the pointer stays 1. */
	const float right = 1.5f - 0.5f * (s.cosine * s.cosine + s.sine * s.sine);
	float cosine = s.cosine * right, sine = s.sine * right;

	if (shift == 0) {		/* back to where it began, so that 0 always sounds the same */
		sine -= sine * 0.02f;
		cosine += (1 - cosine) * 0.02f;
	}
	for (int i = 0; i < HALF; i++) {
		const float next = cosine * c - sine * d;

		sine = sine * c + cosine * d;
		cosine = next;
		out[i] = s.real_last * cosine + turned[i] * sine;
		s.real_last = real[i];
	}
	s.cosine = cosine;
	s.sine = sine;
}

}

void clear(State &s)
{
	memset(&s, 0, sizeof s);
	s.random.state = RANDOM_SEED;
	s.level = s.guard = s.cosine = 1;
}

void run(State &s, const float *in, shared::Sides out, const Settings &to)
{
	const float base = LOWEST * fastpow2(to.depth * (DEPTH_OCTAVES / STEPS));
	const float fall = FAST_FALL * fastpow2((SIZE_USUAL - to.size) * SIZE_OCTAVES);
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

	float moving[HALF];

	shift_run(s, to.shift, skin, moving);
	for (int n = 0; n < BANDS; n++) {
		State::Band &b = s.band[n];
		Filter f = b.heard;
		float sum = 0;

		_Pragma("GCC unroll 8")
		for (int i = 0; i < HALF; i++)
			sum += fabsf(pass(f, b.step, HEARD_DAMP, skin[i]));
		b.heard = f;
		sum *= 1.0f / HALF;
		follow(b.fast, sum, FAST_RISE, fall);
		follow(b.slow, sum, SLOW_RISE, SLOW_FALL);

		const float ratio = b.fast / (b.slow + SILENCE), swell = fminf(ratio * ratio, SWELL_MOST);

		/* Each swell has a place of its own. */
		if (swell > SWELL_BEGINS && !b.swells)
			b.goes = s.random.sides();
		b.swells = swell > (b.swells ? SWELL_ENDS : SWELL_BEGINS);
		b.place += (b.goes - b.place) * PLACE_GLIDE;

		const float gain = PLAYED_DAMP * s.level * swell;
		const float side = b.place * spread;
		const float left_step = (gain * (1 - side) - b.gain[0]) * (1.0f / HALF);
		const float right_step = (gain * (1 + side) - b.gain[1]) * (1.0f / HALF);
		const float there = fminf(b.step * ABOVE * (1 + bend), STEP_MOST);
		float left = b.gain[0], right = b.gain[1];

		b.moved += (there - b.moved) * 0.5f;
		f = b.played;
		_Pragma("GCC unroll 8")
		for (int i = 0; i < HALF; i++) {
			const float v = pass(f, b.moved, PLAYED_DAMP, moving[i]);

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

	/* The bands are as loud as what they are made of. */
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
