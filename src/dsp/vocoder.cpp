#include "vocoder.h"
#include <math.h>
#include <string.h>
#include "fastmath.h"

namespace vocoder {

namespace {

using shared::BLOCK;

constexpr float STEPS = 127, PI = 3.14159265f;
constexpr float LOWEST = 130, BAND_OCTAVES = 0.5f;	/* 130 Hz to 5.9 kHz */
/* The bands and the carrier run at half the sample rate: they need no more, and it is half of the work. */
constexpr int HALF = BLOCK / 2;
constexpr float HALF_RATE = shared::SAMPLE_RATE / 2;
constexpr float DAMP = 0.28f;				/* 1 / Q */
constexpr float FORMANT_OCTAVES = 1.0f / 24, FORMANT_GLIDE = 0.5f;
constexpr float HIGHEST = 6000, LOWEST_PLAYED = 40;
constexpr float RISE = 0.35f;				/* of the way in a block: a millisecond */
constexpr float FALL_FIRST = 0.12f, FALL_OCTAVES = 9.0f / 127;	/* 3 ms to 1.7 s */
constexpr float SECOND_SAW = 1.0058f;			/* ten cents above the first */
constexpr float LEVEL = 2.4f, NOISE_LEVEL = 1.6f;

/* The step of a filter with its middle there: 2 sin(pi hz / rate), up to a third of the rate. */
inline float filter_step(float hz)
{
	const float w = PI / HALF_RATE * hz, w2 = w * w;

	return 2 * w * (1 - w2 * (1.0f / 6 - w2 * (1.0f / 120 - w2 * (1.0f / 5040))));
}

/* The band, 1 / DAMP at its middle (H. Chamberlin). */
inline float pass(float &low, float &band, float step, float in)
{
	low += step * band;
	band += step * (in - low - DAMP * band);
	return band;
}

/* What rounds the jump of a saw. */
inline float corner(float phase, float step, float steps)
{
	if (phase < step) {
		const float t = phase * steps;
		return t + t - t * t - 1;
	}
	if (phase > 1 - step) {
		const float t = (phase - 1) * steps;
		return t * t + t + t + 1;
	}
	return 0;
}

}

void clear(State &s)
{
	memset(&s, 0, sizeof s);
	s.random.state = RANDOM_SEED;
	float hz = LOWEST;

	for (int n = 0; n < BANDS; n++, hz *= fastpow2(BAND_OCTAVES)) {
		s.heard[n].hz = hz;
		s.heard[n].step = filter_step(hz);
	}
}

void run(State &s, const float *in, shared::Sides out, const Settings &to)
{
	const float base = 440 / HALF_RATE * fastpow2((to.pitch - 69) * (1.0f / 12));
	const float step[2] = {base, base * SECOND_SAW};
	const float steps[2] = {1 / step[0], 1 / step[0] * (1 / SECOND_SAW)};
	const float noise = to.noise * (1 / STEPS), saws = 0.5f * (1 - noise), hiss = noise * NOISE_LEVEL;
	const float fall = FALL_FIRST * fastpow2(-to.decay * FALL_OCTAVES);
	const float narrow = 1 - to.spread * (1 / STEPS);
	float carrier[HALF], heard[HALF], bands[2][HALF], half[2][HALF];

	/* One band goes to its new place in a block, all of them in 5 ms. */
	for (int n = s.begun ? s.next : 0, end = s.begun ? n + 1 : BANDS; n < end; n++) {
		const float hz = s.heard[n].hz * fastpow2(to.formant * FORMANT_OCTAVES);
		const float step = filter_step(fminf(fmaxf(hz, LOWEST_PLAYED), HIGHEST));
		Band &b = s.played[n];

		b.step = s.begun ? b.step + (step - b.step) * FORMANT_GLIDE : step;
		/* A band that would lie outside is silent. */
		b.hz = hz < LOWEST_PLAYED || hz > HIGHEST ? 0 : LEVEL * DAMP * DAMP;
	}
	s.next = (s.next + 1) % BANDS;
	s.begun = true;

	for (int i = 0; i < HALF; i++) {
		float v = 0;

		bands[0][i] = bands[1][i] = 0;
		heard[i] = 0.5f * (in[2 * i] + in[2 * i + 1]);
		for (int n = 0; n < 2; n++) {
			float &phase = s.phase[n];

			phase += step[n];
			if (phase >= 1)
				phase -= 1;
			v += 2 * phase - 1 - corner(phase, step[n], steps[n]);
		}
		carrier[i] = v * saws + s.random.sides() * hiss;
	}
	for (int n = 0; n < BANDS; n++) {
		Band &h = s.heard[n], &p = s.played[n];
		float *const add = bands[n % 2];
		float low = h.low, band = h.band, sum = 0;
		const float here = h.step, there = p.step;

		_Pragma("GCC unroll 8")
		for (int i = 0; i < HALF; i++)
			sum += fabsf(pass(low, band, here, heard[i]));
		h.low = low;
		h.band = band;
		sum *= 1.0f / HALF;
		s.level[n] += (sum - s.level[n]) * (sum > s.level[n] ? RISE : fall);

		float gain = s.gain[n];
		const float gain_step = (s.level[n] * p.hz - gain) * (1.0f / HALF);

		low = p.low;
		band = p.band;
		_Pragma("GCC unroll 8")
		for (int i = 0; i < HALF; i++) {
			gain += gain_step;
			add[i] += gain * pass(low, band, there, carrier[i]);
		}
		p.low = low;
		p.band = band;
		s.gain[n] = gain;
	}
	for (int i = 0; i < HALF; i++) {
		const float even = bands[0][i], odd = bands[1][i];

		half[0][i] = even + narrow * odd;
		half[1][i] = odd + narrow * even;
	}
	for (int side = 0; side < 2; side++)
		for (int i = 0; i < HALF; i++) {
			out[side][2 * i] = 0.5f * (s.last[side] + half[side][i]);
			out[side][2 * i + 1] = s.last[side] = half[side][i];
		}
}

}
