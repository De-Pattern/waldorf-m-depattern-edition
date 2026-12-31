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
/* Parts of the way in a block. The mean comes first: the peak of a wave depends on where a block cuts it, and a level that
   follows peaks trembles. */
constexpr float MEAN = 0.15f, RISE = 0.35f;
constexpr float FALL_FIRST = 0.12f, FALL_OCTAVES = 9.0f / 127;	/* 3 ms to 1.7 s */
constexpr float LEVEL = 2.4f;
constexpr float WEIGHT_GLIDE = 0.15f, UNHEARD = 0.004f, QUIET = 1e-5f,
	STEP_MOST = 0.12f;	/* a saw above that has nothing in the bands */
constexpr float WAVE = 4294967296.0f;
constexpr uint32_t JUMP = 1u << 31;		/* the phase where a saw falls */
constexpr float OWN_LEVEL = 0.3f, OWN_MOST = 12, AIR = 0.18f;
/* What comes out is as loud as the voices. The level follows in 100 ms, and rests while they fall silent, so that a long Decay
   rings on. */
constexpr float POWER_PART = 0.02f, LOUD_PART = 0.01f, LOUD_LEAST = 0.3f, LOUD_MOST = 8, FALLING = 0.3f, SIDES = 1.3f;	/* for what Spread takes */

/* The step of a filter with its middle there: 2 sin(pi hz / rate), up to a third of the rate. */
inline float filter_step(float hz)
{
	const float w = PI / HALF_RATE * hz, w2 = w * w;

	return 2 * w * (1 - w2 * (1.0f / 6 - w2 * (1.0f / 120 - w2 * (1.0f / 5040))));
}

/* The band, 1 / DAMP at its middle (H. Chamberlin). */
inline float pass(float &low, float &band, float step, float rest, float in)
{
	low += step * band;
	band = band * rest + step * (in - low);		/* rest: 1 - step * DAMP */
	return band;
}

/* Half the samples, with what would fold back taken down: 1, 3, 3, 1. */
inline void halved(float *before, const float *in, float *out)
{
	float a = before[0], b = before[1];

	_Pragma("GCC unroll 8")
	for (int i = 0; i < HALF; i++) {
		const float c = in[2 * i], d = in[2 * i + 1];

		out[i] = (a + d) * 0.125f + (b + c) * 0.375f;
		a = c;
		b = d;
	}
	before[0] = a;
	before[1] = b;
}

/* What rounds the jump of a saw. at: from the jump, in steps, -1 to 1. */
inline float corner(float at)
{
	const float rest = 1 - fabsf(at);

	return at < 0 ? rest * rest : -rest * rest;
}

}

/* A saw for each voice that sounds, all together as loud as one. No second one beside it: two that drift apart take each other's
   harmonics out and in again, some 13 times a second in the high bands, and it scratches. After the last note its pitch
   stays, for what still rings. */
/* a * b / 2^32: b is 0 to 1 as 0 to 2^31, so half of it comes out. */
inline int32_t part_of(int32_t a, int32_t b)
{
	return (int32_t)((int64_t)a * b >> 32);
}

template<bool BELOW>
static void play_keys(State &s, const Keys &keys, float bend, float saws, float below, float *wide)
{
	float sum = QUIET;

	for (float level : keys.level)
		sum += level;
	const float part = sum > 2 * QUIET ? 1 / sum : 0;

	for (int v = 0; v < VOICES; v++) {
		const float from = s.weight[v], to = part != 0 ? from + (keys.level[v] * part - from) * WEIGHT_GLIDE : from;

		s.weight[v] = to;
		const float step = keys.step[v] * bend * 0.5f;

		if ((to < UNHEARD && from < UNHEARD) || step >= STEP_MOST || step <= 0)
			continue;
		/* Two samples for each one of the carrier: at half the rate the overtones of a saw fold back and beat with it. */
		const uint32_t half = (uint32_t)(step * (WAVE / 2)), by = 2 * half;
		const float steps = 1 / (step * WAVE), scale = saws * (2 / WAVE), more = (to - from) * scale * (4.0f / BLOCK);
		const float one = BELOW ? WAVE / 4 : WAVE / 2, both = one * (1 + below);
		const int32_t low = (int32_t)(below * 2147483520.0f);
		uint32_t phase = s.phase[v];
		float level = from * scale;

		/* The level goes in steps of four samples: it moves little in a block. */
		for (int i = 0; i < BLOCK; i += 4) {
			level += more;

			_Pragma("GCC unroll 4")
			for (int n = i; n < i + 4; n++) {
				phase += half;
				/* As a signed number a phase is a saw. Both fall where the phase below is JUMP; the upper one at 0 as well. */
				const uint32_t upper = 2 * phase;

				/* Both together as whole numbers: that is less work than two of them. */
				int32_t saw = (int32_t)(upper + JUMP);

				if (BELOW)
					saw = (saw >> 1) + part_of((int32_t)phase, low);
				wide[n] += (float)saw * level;
				if (__builtin_expect(upper + by < 2 * by, 0)) {
					const float round = corner((float)(int32_t)upper * steps) * level;

					wide[n] -= round * (BELOW && phase + JUMP / 2 >= JUMP ? both : one);
				}
			}
		}
		s.phase[v] = phase;
	}
}

void clear(State &s)
{
	memset(&s, 0, sizeof s);
	s.loud = 1;
	float hz = LOWEST;

	for (int n = 0; n < BANDS; n++, hz *= fastpow2(BAND_OCTAVES)) {
		s.heard[n].hz = hz;
		s.heard[n].step = filter_step(hz);
	}
}

void run(State &s, const float *in, shared::Sides out, const Settings &to, const Keys &keys)
{
	const float saws = 1 - to.own;
	const float fall = FALL_FIRST * fastpow2(-to.decay * FALL_OCTAVES);
	const float narrow = 1 - to.spread * (1 / STEPS);
	float carrier[HALF], heard[HALF], bands[2][HALF];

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

	halved(s.in_before, in, heard);
	_Pragma("GCC unroll 8")
	for (int i = 0; i < HALF; i++) {
		bands[0][i] = bands[1][i] = 0;
	}
	float power = 0, made = 0, wide[BLOCK] = {};

	_Pragma("GCC unroll 8")
	for (int i = 0; i < HALF; i++)
		power += heard[i] * heard[i];
	const float bend = fastpow2(to.pitch * (1.0f / 12));

	if (to.below > 0)
		play_keys<true>(s, keys, bend, 2 - to.below, to.below, wide);
	else if (saws > 0)
		play_keys<false>(s, keys, bend, saws, 0, wide);
	halved(s.saw_before, wide, carrier);
	if (to.own > 0) {
		const float own = to.own * fminf(OWN_LEVEL / sqrtf(s.power * (1.0f / HALF) + QUIET), OWN_MOST);

		_Pragma("GCC unroll 8")
		for (int i = 0; i < HALF; i++)
			carrier[i] += heard[i] * own;
	}
	for (int n = 0; n < BANDS; n++) {
		Band &h = s.heard[n], &p = s.played[n];
		float *const add = bands[n % 2];
		float low = h.low, band = h.band, sum = 0;
		const float here = h.step, there = p.step, rest = 1 - here * DAMP, rest_there = 1 - there * DAMP;

		_Pragma("GCC unroll 8")
		for (int i = 0; i < HALF; i++)
			sum += fabsf(pass(low, band, here, rest, heard[i]));
		h.low = low;
		h.band = band;
		sum *= 1.0f / HALF;
		s.mean[n] += (sum - s.mean[n]) * MEAN;
		s.level[n] += (s.mean[n] - s.level[n]) * (s.mean[n] > s.level[n] ? RISE : fall);

		float gain = s.gain[n];
		const float gain_step = (s.level[n] * p.hz - gain) * (2.0f / HALF);

		low = p.low;
		band = p.band;
		_Pragma("GCC unroll 4")
		for (int i = 0; i < HALF; i += 2) {
			gain += gain_step;
			add[i] += gain * pass(low, band, there, rest_there, carrier[i]);
			add[i + 1] += gain * pass(low, band, there, rest_there, carrier[i + 1]);
		}
		p.low = low;
		p.band = band;
		s.gain[n] = gain;
	}
	const float before = s.loud;

	_Pragma("GCC unroll 8")
	for (int i = 0; i < HALF; i++) {
		const float sum = bands[0][i] + bands[1][i];

		made += sum * sum;
	}
	s.power += (power - s.power) * POWER_PART;
	s.made += (made * before * before - s.made) * POWER_PART;
	if (power > s.power * FALLING && s.power > QUIET) {
		const float off = SIDES * sqrtf(s.power / (s.made + QUIET));

		s.loud = fminf(fmaxf(before * (1 + LOUD_PART * (fminf(off, 2) - 1)), LOUD_LEAST), LOUD_MOST);
	}
	const float more = (s.loud - before) * (1.0f / HALF);
	float loud = before, left_before = s.last[0], right_before = s.last[1], air0 = s.air[0], air1 = s.air[1];

	/* What lies above the bands goes by them at the full rate. */
	_Pragma("GCC unroll 8")
	for (int i = 0; i < HALF; i++) {
		const float even = bands[0][i], odd = bands[1][i], a = in[2 * i], b = in[2 * i + 1];
		const float first = (2 * air1 - air0 - a) * AIR, second = (2 * a - air1 - b) * AIR;

		loud += more;
		const float left = (even + narrow * odd) * loud, right = (odd + narrow * even) * loud;

		out[0][2 * i] = 0.5f * (left_before + left) + first;
		out[0][2 * i + 1] = left + second;
		out[1][2 * i] = 0.5f * (right_before + right) + first;
		out[1][2 * i + 1] = right + second;
		left_before = left;
		right_before = right;
		air0 = a;
		air1 = b;
	}
	s.last[0] = left_before;
	s.last[1] = right_before;
	s.air[0] = air0;
	s.air[1] = air1;
}

}
