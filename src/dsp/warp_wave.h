/* Reading the band-limited waves of the Modern engine.
 *
 * A wave is a frame of 1024 halfwords: bands of 512, 256 ... 4 and 2 samples, each with the lower half of the
 * harmonics of the one before (the last is silence). A band of n samples starts 2n before the end of the frame.
 *
 * A band goes by its shift: phase >> shift is the number of the sample with 8 places. */
#pragma once
#include "warp_state.h"

namespace warp {

constexpr int FRAME = 1024;
constexpr int WEIGHT_BITS = 8;			/* WEIGHTS steps between two samples */
constexpr uint32_t SHIFT_FIRST = 15;		/* band of 512 samples */
/* The first band that a warp uses. It holds every harmonic of the factory and user waves; the band before it is
   of use only for its finer steps, and 1.11 fills it wrongly from user waves (every other sample is near 0). */
constexpr uint32_t SHIFT_WARPED = 16;
constexpr uint32_t SHIFT_PLAIN_LAST = 21;	/* the last band that 1.11 uses */
constexpr uint32_t SHIFT_FUNDAMENTAL = 22;	/* 4 samples: only the fundamental */
constexpr uint32_t SHIFT_SILENCE = 23;

struct Wave {
	const int16_t *a, *b;	/* ends of the frames of the nearer wave and of the other one */
	int32_t fraction;	/* of the way from a to b, 32 places, at most a half */
	uint32_t keep;		/* bits of two samples that the resolution leaves */
	bool smooth;		/* a crossfade; else a alone */
};

/* ---- instructions that C has no name for ---- */

static inline uint32_t sum_products(uint32_t samples, uint32_t weights)
{
	uint32_t r;
	__asm__("smuad %0, %1, %2" : "=r"(r) : "r"(samples), "r"(weights));
	return r;
}

/* a + high word of b * c. */
static inline int32_t add_mul_high(int32_t a, int32_t b, int32_t c)
{
	int32_t r;
	__asm__("smmla %0, %1, %2, %3" : "=r"(r) : "r"(b), "r"(c), "r"(a));
	return r;
}

/* The pair with its second sample replaced. */
static inline uint32_t replace_second(uint32_t pair, uint32_t second)
{
	uint32_t r;
	__asm__("pkhbt %0, %1, %2, lsl #16" : "=r"(r) : "r"(pair), "r"(second));
	return r;
}

static inline uint32_t two_samples(const int16_t *p)
{
	uint32_t v;
	__builtin_memcpy(&v, p, sizeof v);
	return v;
}

/* ---- bands ---- */

/* The bands change at the steps of 1.11: 0x007AAAAA per 40 kHz sample and its doubles. */
constexpr uint32_t BAND_SCALE = (uint32_t)((1ull << 54) / 0x007AAAAB);

/* Steps below BAND_SCALE's first bound give numbers of up to 21 bits: the shift is that length less 6. */
constexpr uint32_t LENGTH_LESS_SHIFT = 6;

/* The band for a phase step per 80 kHz sample below half a cycle, as a shift between FIRST and LAST. */
template <uint32_t FIRST, uint32_t LAST>
static inline uint32_t band_shift(uint32_t step)
{
	constexpr uint32_t LEAST = 1u << (FIRST + LENGTH_LESS_SHIFT - 1);
	return 32 - LENGTH_LESS_SHIFT - __builtin_clz(saturate<LAST + LENGTH_LESS_SHIFT>(mul_high(step, BAND_SCALE)) | LEAST);
}

/* The band of an oscillator without a warp, as 1.11 chooses it. */
static inline uint32_t plain_shift(uint32_t step) { return band_shift<SHIFT_FIRST, SHIFT_PLAIN_LAST>(step); }

/* The band of a warped sample: the fundamental up to 40 kHz, then silence. What Sync cuts from a fundamental above
   20 kHz is heard. */
static inline uint32_t warped_shift(uint32_t step)
{
	return step >= HALF_CYCLE ? SHIFT_SILENCE : band_shift<SHIFT_WARPED, SHIFT_FUNDAMENTAL>(step);
}

/* The same where the wave is read faster by slope / 2^places. */
static inline uint32_t warped_shift(uint32_t step, uint32_t slope, int places)
{
	uint64_t s = ((uint64_t)step * slope) >> places;
	return s >> 32 ? SHIFT_SILENCE : warped_shift((uint32_t)s);
}

/* The band between two reads one fine sample apart. */
static inline uint32_t shift_between(uint32_t before, uint32_t now)
{
	int32_t d = (int32_t)(now - before);
	return band_shift<SHIFT_WARPED, SHIFT_FUNDAMENTAL>((uint32_t)(d ^ (d >> 31)));
}

/* ---- samples ---- */

constexpr int SAMPLE_BITS = 30;

/* One band of a wave. */
struct Band {
	const int16_t *a, *b;	/* its first samples */
	uint32_t shift, last;	/* last: number of the last sample */
	Band(const Wave &w, uint32_t s) : shift(s)
	{
		uint32_t samples = (1u << (32 - WEIGHT_BITS)) >> s;
		a = w.a - 2 * samples;
		b = w.b - 2 * samples;
		last = samples - 1;
	}
};

/* One sample of a wave with 30 places. KEEP: the resolution is reduced. */
template <bool SMOOTH, bool KEEP>
static inline uint32_t read_sample(const Band &band, const Wave &w, uint32_t phase)
{
	uint32_t at = phase >> band.shift, i = at >> WEIGHT_BITS, weights = ram.weights[(uint8_t)at];
	uint32_t a = two_samples(band.a + i), b = 0;
	if (SMOOTH)
		b = two_samples(band.b + i);
	/* The sample after the last one is the first. */
	if (__builtin_expect(i == band.last, 0)) {
		a = replace_second(a, (uint16_t)band.a[0]);
		if (SMOOTH)
			b = replace_second(b, (uint16_t)band.b[0]);
	}
	if (KEEP) {
		a &= w.keep;
		b &= w.keep;
	}
	int32_t v = (int32_t)sum_products(a, weights);
	if (SMOOTH)
		v = add_mul_high(v, (int32_t)sum_products(b, weights) - v, w.fraction);
	return (uint32_t)v;
}

/* The same as a float, -1 to 1. */
static inline float read_wave(const Wave &w, uint32_t phase, uint32_t shift)
{
	Band band(w, shift);
	return from_fixed<SAMPLE_BITS>(w.smooth ? read_sample<true, true>(band, w, phase) : read_sample<false, true>(band, w, phase));
}

}
