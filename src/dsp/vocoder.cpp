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
/* VocKeys */
constexpr float WEIGHT_GLIDE = 0.15f, UNHEARD = 0.004f, QUIET = 1e-5f;
constexpr float DRIFT = 0.7f * 2 / HALF_RATE * HALF, PAIR_NEAR = 0.12f, PAIR_FAR = 0.3f, PAIR_FROM = 0.25f, PAIR_RISE = 8;	/* 0.7 Hz: how far a pair is apart, in waves */
constexpr float OWN_LEVEL = 0.3f, OWN_PART = 0.02f, OWN_MOST = 12, AIR = 0.5f, STEP_MOST = 0.45f, KEYS_LEVEL = 2.8f;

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

/* A saw for each voice that sounds, and a second one that wanders against it for up to three notes: a larger chord is thick
   without. All together are as loud as one pair. After the last note its pitch stays, for what
   still rings. */
static void play_keys(State &s, const Keys &keys, float bend, float saws, float *carrier)
{
	float sum = QUIET;

	for (float level : keys.level)
		sum += level;
	const float part = sum > 2 * QUIET ? 1 / sum : 0;

	s.drift += DRIFT;
	if (s.drift >= 1)
		s.drift -= 2;
	const float apart = PAIR_NEAR + PAIR_FAR * fabsf(s.drift);

	for (int v = 0; v < VOICES; v++) {
		float &weight = s.weight[v];

		if (part != 0)
			weight += (keys.level[v] * part - weight) * WEIGHT_GLIDE;
		if (weight < UNHEARD)
			continue;
		const float step = fminf(keys.step[v] * bend, STEP_MOST), steps = 1 / step, level = weight * saws;
		const float second = fminf((weight - PAIR_FROM) * PAIR_RISE, 1);
		float phase = s.voice_phase[v];

		if (second <= 0) {
			_Pragma("GCC unroll 8")
			for (int i = 0; i < HALF; i++) {
				phase += step;
				if (phase >= 1)
					phase -= 1;
				carrier[i] += (2 * phase - 1 - corner(phase, step, steps)) * level;
			}
			s.voice_phase[v] = phase;
			continue;
		}

		_Pragma("GCC unroll 8")
		for (int i = 0; i < HALF; i++) {
			phase += step;
			if (phase >= 1)
				phase -= 1;
			float other = phase + apart;
			if (other >= 1)
				other -= 1;
			carrier[i] += (2 * phase - 1 - corner(phase, step, steps) + (2 * other - 1 - corner(other, step, steps)) * second) * level;
		}
		s.voice_phase[v] = phase;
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

void run(State &s, const float *in, shared::Sides out, const Settings &to, const Keys *keys)
{
	const float base = 440 / HALF_RATE * fastpow2((to.pitch - 69) * (1.0f / 12));	/* of the Vocoder */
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
		b.hz = hz < LOWEST_PLAYED || hz > HIGHEST ? 0 : LEVEL * DAMP * DAMP * (keys != nullptr ? KEYS_LEVEL : 1);
	}
	s.next = (s.next + 1) % BANDS;
	s.begun = true;

	for (int i = 0; i < HALF; i++) {
		bands[0][i] = bands[1][i] = 0;
		heard[i] = 0.5f * (in[2 * i] + in[2 * i + 1]);
		carrier[i] = s.random.sides() * hiss;
	}
	if (keys != nullptr) {
		float power = 0;

		if (saws > 0)
			play_keys(s, *keys, fastpow2(to.pitch * (1.0f / 12)), saws * (1 - keys->own), carrier);
		for (int i = 0; i < HALF; i++)
			power += heard[i] * heard[i];
		s.own_level += (power * (1.0f / HALF) - s.own_level) * OWN_PART;
		if (keys->own > 0) {
			const float own = keys->own * fminf(OWN_LEVEL / sqrtf(s.own_level + QUIET), OWN_MOST);

			for (int i = 0; i < HALF; i++)
				carrier[i] += heard[i] * own;
		}
	}
	for (int i = 0; keys == nullptr && i < HALF; i++) {
		float v = 0;

		for (int n = 0; n < 2; n++) {
			float &phase = s.phase[n];

			phase += step[n];
			if (phase >= 1)
				phase -= 1;
			v += 2 * phase - 1 - corner(phase, step[n], steps[n]);
		}
		carrier[i] += v * saws;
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
	if (keys != nullptr)		/* what lies above the bands */
		for (int i = 0; i < BLOCK; i += 2) {
			const float air = (in[i] - in[i + 1]) * (0.5f * AIR);

			out[0][i] += air;
			out[1][i] += air;
			out[0][i + 1] -= air;
			out[1][i + 1] -= air;
		}
}

}
