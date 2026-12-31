/* The inner loops: each law as a small object that turns the phases of two samples into the phases and the band
 * where the wave is read. The numbers of a law move in equal steps through the block.
 *
 * The samples go in pairs, which share what they can: the band comes from the distance between the two. The
 * processor starts two instructions a cycle but waits for each result, so a loop works on one sample while the
 * other one is on its way. */
#pragma once
#include "warp_wave.h"

namespace warp {

static inline uint32_t ramp(uint32_t from, uint32_t to) { return (uint32_t)((int32_t)(to - from) / FINE); }
static inline float ramp(float from, float to) { return (to - from) * (1.0f / FINE); }

/* PD at a high note: the fast way takes at least four samples, or it would alias. */
static inline uint32_t pd_slope(uint32_t slope, uint32_t step)
{
	constexpr uint32_t PLAIN = 1u << SLOPE_BITS;
	uint32_t most = to_unsigned((float)(HALF_CYCLE / 4) * PLAIN / ((float)step + 1));
	return slope < most ? slope : most > PLAIN ? most : PLAIN;
}

/* Mask at a high note: parts shorter than two samples stay in their places. */
static inline uint32_t mask_flips(uint32_t flips, uint32_t step)
{
	return flips & ~((2u << (32 - __builtin_clz(step | 1))) - 1);
}

struct Pair {
	uint32_t phase[2], shift[2];
};

/* How long a band holds. */
enum class BandFor { BLOCK, PAIR, SAMPLE };

struct PlainKernel {
	static constexpr BandFor BAND = BandFor::BLOCK;
	uint32_t shift;
	PlainKernel(uint32_t s) : shift(s) {}
	Pair operator()(const uint32_t *p) { return { { p[0], p[1] }, { shift, shift } }; }
};

struct SyncKernel {
	static constexpr BandFor BAND = BandFor::BLOCK;
	uint32_t ratio, step, shift;
	SyncKernel(const Osc &o, uint32_t inc)
		: ratio(o.from->ratio), step(ramp(o.from->ratio, o.to->ratio)), shift(warped_shift(inc, o.to->ratio, RATIO_BITS)) {}
	Pair operator()(const uint32_t *p)
	{
		uint32_t t0 = sync_phase(p[0], ratio += step), t1 = sync_phase(p[1], ratio += step);
		return { { t0, t1 }, { shift, shift } };
	}
};

struct PwmKernel {
	static constexpr BandFor BAND = BandFor::BLOCK;
	uint32_t width, width_step, slope, slope_step, shift;
	PwmKernel(const Osc &o, uint32_t inc)
		: width(o.from->knee), width_step(ramp(o.from->knee, o.to->knee)), slope(o.from->slope), slope_step(ramp(o.from->slope, o.to->slope)),
		  shift(warped_shift(inc, o.to->slope, SLOPE_BITS)) {}
	uint32_t warp(uint32_t p)
	{
		width += width_step;
		slope += slope_step;
		return p < width ? mul_slope(p, slope) : 0;
	}
	Pair operator()(const uint32_t *p)
	{
		uint32_t t0 = warp(p[0]), t1 = warp(p[1]);
		return { { t0, t1 }, { shift, shift } };
	}
};

/* Asym, and Mirror with FOLD. The knee moves once in a pair. */
template <bool FOLD>
struct KneeKernel {
	static constexpr BandFor BAND = BandFor::SAMPLE;
	uint32_t knee, knee_step, slope, slope_step, after, after_step, shift, shift_after;
	KneeKernel(const Osc &o, uint32_t inc)
		: knee(o.from->knee), knee_step(2 * ramp(o.from->knee, o.to->knee)), slope(o.from->slope), slope_step(2 * ramp(o.from->slope, o.to->slope)),
		  after(o.from->slope_after), after_step(2 * ramp(o.from->slope_after, o.to->slope_after)),
		  shift(warped_shift(inc, o.to->slope, SLOPE_BITS - FOLD)), shift_after(warped_shift(inc, o.to->slope_after, SLOPE_BITS - FOLD)) {}
	uint32_t warp(uint32_t p, uint32_t &s)
	{
		uint32_t x = FOLD ? fold_phase(p) : p;
		if (x < knee) {
			s = shift;
			return mul_slope(x, slope);
		}
		s = shift_after;
		return HALF_CYCLE + mul_slope(x - knee, after);
	}
	Pair operator()(const uint32_t *p)
	{
		Pair r;
		knee += knee_step;
		slope += slope_step;
		after += after_step;
		r.phase[0] = warp(p[0], r.shift[0]);
		r.phase[1] = warp(p[1], r.shift[1]);
		return r;
	}
};

struct PdKernel {
	static constexpr BandFor BAND = BandFor::BLOCK;
	uint32_t slope, step, shift;
	PdKernel(const Osc &o, uint32_t inc)
		: slope(pd_slope(o.from->slope, inc)), step(ramp(slope, pd_slope(o.to->slope, inc))), shift(warped_shift(inc, pd_slope(o.to->slope, inc), SLOPE_BITS)) {}
	Pair operator()(const uint32_t *p)
	{
		uint32_t t0 = distort_phase(p[0], slope += step), t1 = distort_phase(p[1], slope += step);
		return { { t0, t1 }, { shift, shift } };
	}
};

struct MaskKernel {
	static constexpr BandFor BAND = BandFor::BLOCK;
	uint32_t flips, shift;
	MaskKernel(const Osc &o, uint32_t inc) : flips(mask_flips(o.to->flips, inc)), shift(plain_shift(inc)) {}
	Pair operator()(const uint32_t *p) { return { { p[0] ^ flips, p[1] ^ flips }, { shift, shift } }; }
};

struct FmKernel {
	static constexpr BandFor BAND = BandFor::PAIR;
	static constexpr uint32_t shift = SHIFT_WARPED;
	float index, step;
	const float *other;
	FmKernel(const Osc &o, const float *by) : index(o.from->index), step(ramp(o.from->index, o.to->index)), other(by) {}
	Pair operator()(const uint32_t *p)
	{
		float x0 = (index + step) * other[0], x1 = (index += 2 * step) * other[1];
		other += 2;
		uint32_t t0 = p[0] + offset_phase(x0), t1 = p[1] + offset_phase(x1), s = shift_between(t0, t1);
		return { { t0, t1 }, { s, s } };
	}
};

/* A division takes as long as half a sample: the kernel starts those of the next pair and gives this one. */
struct BendKernel {
	static constexpr BandFor BAND = BandFor::PAIR;
	static constexpr uint32_t shift = SHIFT_WARPED;
	float k, step, q0, q1;
	uint32_t p0, p1;
	BendKernel(const Osc &o, const uint32_t *p) : k(o.from->bend), step(ramp(o.from->bend, o.to->bend)) { divide(p); }
	void divide(const uint32_t *p)
	{
		p0 = p[0];
		p1 = p[1];
		float s0 = from_fixed<31>(p0 ^ second_half(p0)), s1 = from_fixed<31>(p1 ^ second_half(p1));
		k += step;
		q0 = s0 / (k + s0 * (1 - k));
		k += step;
		q1 = s1 / (k + s1 * (1 - k));
	}
	Pair operator()(const uint32_t *p)
	{
		uint32_t t0 = to_fixed<31>(q0) ^ second_half(p0), t1 = to_fixed<31>(q1) ^ second_half(p1);
		divide(p + 2);
		uint32_t s = shift_between(t0, t1);
		return { { t0, t1 }, { s, s } };
	}
};

/* Reads the samples from one to another (both even) of an oscillator. The first store is an old value and
   lands on the sample before: that one is put back. */
template <bool SMOOTH, bool KEEP, class K>
static inline __attribute__((always_inline)) void read_samples(Work &work, int from, int to, const Wave &wave, K &kernel)
{
	const Wave w = wave;
	const uint32_t *phase = work.phase + from, *end = work.phase + to;
	/* One pointer for both arrays. */
	constexpr int OUT_AFTER_PHASE = FINE + 1;
	float *out = work.out + from;
	float before = out[-1], second = 0;
	Band band(w, kernel.shift);
	do {
		float ready = from_fixed<SAMPLE_BITS>(second);
		Pair t = kernel(phase);
		if (K::BAND != BandFor::BLOCK)
			band = Band(w, t.shift[0]);
		float first = float_register(read_sample<SMOOTH, KEEP>(band, w, t.phase[0]));
		if (K::BAND == BandFor::SAMPLE)
			band = Band(w, t.shift[1]);
		second = float_register(read_sample<SMOOTH, KEEP>(band, w, t.phase[1]));
		float *at = (float *)phase + OUT_AFTER_PHASE;
		at[-1] = ready;
		at[0] = from_fixed<SAMPLE_BITS>(first);
		phase += 2;
	} while (phase < end);
	((float *)phase)[OUT_AFTER_PHASE - 1] = from_fixed<SAMPLE_BITS>(second);
	out[-1] = before;
}

}
