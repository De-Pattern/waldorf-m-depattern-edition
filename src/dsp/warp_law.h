/* The warp laws. A phase is a cycle in 32 bits. A law turns the phase of an oscillator into the phase where its
   wave is read; the windowed Syncs and Flip also give a level. The numbers were measured from Serum. */
#pragma once
#include "m7.h"
#include <math.h>
#include <stdint.h>
#include "../warp.h"

namespace warp {

constexpr float CYCLE = 4294967296.0f;
constexpr uint32_t HALF_CYCLE = 0x80000000u;
constexpr uint32_t QUARTER_CYCLE = 0x40000000u;

constexpr float SYNC_RANGE = 15.0f;		/* Sync reads 1 to 16 waves in a cycle */
constexpr float BEND_MAX = 0.8f;
constexpr float ASYM_MAX = 0.4f;
constexpr float MIRROR_KNEE_MIN = 0.05f;
constexpr float PWM_WIDTH_MIN = 1.0f / 128;
constexpr float QUANTIZE_STEPS_MIN = 2.0f;
constexpr float QUANTIZE_STEPS_RANGE = 1022.0f;
constexpr float FM_INDEX_MAX = 50.3f / 6.2831853f;	/* cycles */

/* Fixed point places. */
constexpr int RATIO_BITS = 27;		/* Sync ratio, up to 16 */
constexpr int SLOPE_BITS = 24;		/* slope of a straight piece, up to 128 */
constexpr int STEPS_BITS = 21;		/* Quantize steps in a cycle, up to 1024 */
constexpr int INDEX_BITS = 27;		/* FM offset, up to 16 cycles either way */

/* The numbers a law works with, by mode. */
struct Law {
	union {
		uint32_t ratio;		/* Sync */
		uint32_t slope;		/* PWM; PD; Asym and Mirror before the knee */
		uint32_t steps;		/* Quantize */
		uint32_t flips;		/* Mask: the bits of the phase that flip */
	};
	union {
		uint32_t knee;		/* PWM: end of the wave; Asym, Mirror: phase of its middle */
		uint32_t edge;		/* Flip: the way of the edge through two cycles */
		uint32_t step_width;	/* Quantize: a cycle / steps */
	};
	uint32_t slope_after;		/* Asym, Mirror */
	union {
		float bend;		/* Bend */
		float index;		/* FM, cycles */
		float base;		/* AM and RM: level without the other oscillator */
	};
	float depth;			/* AM and RM: level of the other oscillator */
};

/* A float times 2^BITS as an integer, towards 0. */
template <int BITS>
static inline uint32_t to_fixed(float v)
{
	__asm__("vcvt.s32.f32 %0, %0, %1" : "+t"(v) : "I"(BITS));
	return register_bits(v);
}

/* The whole part; 0 for a negative number. */
static inline uint32_t to_unsigned(float v)
{
	__asm__("vcvt.u32.f32 %0, %0" : "+t"(v));
	return register_bits(v);
}

/* A positive integer, at most 2^BITS - 1. */
template <int BITS>
static inline uint32_t saturate(uint32_t v)
{
	uint32_t r;
	__asm__("usat %0, %1, %2" : "=r"(r) : "I"(BITS), "r"(v) : "cc");
	return r;
}

static inline uint32_t mul_high(uint32_t a, uint32_t b) { return (uint32_t)(((uint64_t)a * b) >> 32); }
/* x times a slope. */
static inline uint32_t mul_slope(uint32_t x, uint32_t slope) { return mul_high(x, slope) << (32 - SLOPE_BITS); }
/* All ones in the second half of the cycle. */
static inline uint32_t second_half(uint32_t phase) { return (uint32_t)((int32_t)phase >> 31); }

static inline Law bend_law(float b)
{
	Law law = {};
	law.bend = (1 + BEND_MAX * b) / (1 - BEND_MAX * b);
	return law;
}

/* Two straight pieces that meet at the knee, in the middle of the wave. */
static inline Law knee_law(float at)
{
	Law law = {};
	law.knee = (uint32_t)(at * CYCLE);
	law.slope = (uint32_t)(0.5f / at * (1 << SLOPE_BITS));
	law.slope_after = (uint32_t)(0.5f / (1 - at) * (1 << SLOPE_BITS));
	return law;
}

/* a: the amount, 0 to 1, or -1 to 1 for the centred modes. */
static inline Law make_law(int mode, float a)
{
	Law law = {};
	switch (mode) {
	case WARP_SYNC:
	case WARP_SYNC_HALF:
	case WARP_SYNC_WINDOW:
		law.ratio = (uint32_t)((1 + SYNC_RANGE * a * a * a) * (1 << RATIO_BITS));
		break;
	case WARP_BEND_PLUS:
	case WARP_BEND_BOTH:
		return bend_law(a);
	case WARP_BEND_MINUS:
		return bend_law(-a);
	case WARP_PWM: {
		float width = fmaxf(1 - a, PWM_WIDTH_MIN);
		law.knee = (uint32_t)(width * CYCLE);
		law.slope = (uint32_t)((1 << SLOPE_BITS) / width);
		break;
	}
	case WARP_ASYM_PLUS:
	case WARP_ASYM_BOTH:
		return knee_law(0.5f - ASYM_MAX * a);
	case WARP_ASYM_MINUS:
		return knee_law(0.5f + ASYM_MAX * a);
	case WARP_MIRROR:
		return knee_law(MIRROR_KNEE_MIN + (1 - 2 * MIRROR_KNEE_MIN) * a);
	case WARP_FLIP:
		law.edge = a < 1 ? (uint32_t)(a * CYCLE) : ~0u;
		break;
	case WARP_QUANTIZE: {
		float b = 1 - a, steps = QUANTIZE_STEPS_MIN + QUANTIZE_STEPS_RANGE * (b * b) * (b * b) * b;
		law.steps = (uint32_t)(steps * (1 << STEPS_BITS));
		law.step_width = (uint32_t)(CYCLE / steps);
		break;
	}
	case WARP_FM:
	case WARP_FM_NOISE:
		law.index = FM_INDEX_MAX * (a * a) * (a * a);
		break;
	case WARP_MASK:
		law.flips = warp_mask(to_unsigned(a * WARP_MASK_MAX + 0.5f)) << (31 - WARP_MASK_BITS);
		break;
	case WARP_PD:
		law.slope = (uint32_t)((1 << SLOPE_BITS) / (1 - a * (1 - 1.0f / WARP_PD_SLOPE)));
		break;
	case WARP_CLOUD:
		law.index = a;
		break;
	case WARP_AM:
		law.base = 1;
		law.depth = 2 * a;
		break;
	case WARP_RM:
		law.base = 1 - a;
		law.depth = 2 * a;
		break;
	}
	return law;
}

/* The mode leaves the wave as it is at this amount. */
static inline bool is_plain(int mode, float a)
{
	switch (mode) {
	case WARP_OFF:
		return true;
	case WARP_SYNC_HALF:
	case WARP_SYNC_WINDOW:
	case WARP_MIRROR:
		return false;
	case WARP_FLIP:
		return a == 0 || a == 1;
	}
	return a == 0;
}

static inline bool is_centred(int mode) { return mode == WARP_BEND_BOTH || mode == WARP_ASYM_BOTH; }

/* One phase through each law. */
static inline uint32_t sync_phase(uint32_t p, uint32_t ratio) { return (uint32_t)(((uint64_t)p * ratio) >> RATIO_BITS); }

/* Flip negates the cycle before the edge on its first way, the cycle after the edge on its second. */
static inline uint32_t edge_phase(uint32_t edge) { return edge << 1; }
static inline bool is_negated(uint32_t p, uint32_t edge) { return (p < edge_phase(edge)) != (edge >= HALF_CYCLE); }

static inline uint32_t bend_phase(uint32_t p, float k)
{
	uint32_t half = second_half(p);
	float s = from_fixed<31>(p ^ half);
	return to_fixed<31>(s / (k + s * (1 - k))) ^ half;
}

static inline uint32_t knee_phase(uint32_t x, const Law &law)
{
	return x < law.knee ? mul_slope(x, law.slope) : HALF_CYCLE + mul_slope(x - law.knee, law.slope_after);
}

/* PD: from a quarter before the start or the middle of the wave to a quarter after it, slope times as fast, and at rest
   on the quarters. */
static inline uint32_t distort_phase(uint32_t p, uint32_t slope)
{
	uint32_t from_quarter = p + QUARTER_CYCLE, middle = from_quarter & HALF_CYCLE;
	int32_t way = (int32_t)(p - middle), r;
	__asm__("smmul %0, %1, %2\n\tssat %0, #23, %0" : "=r"(r) : "r"(way), "r"(slope) : "cc");
	return middle + ((uint32_t)r << (32 - SLOPE_BITS));
}

/* Mirror runs forward over the first half of the cycle and back over the second. */
static inline uint32_t fold_phase(uint32_t p) { return (p ^ second_half(p)) << 1; }

/* Quantize: steps passed, with STEPS_BITS places; the step changes half way between two whole numbers. */
static inline uint32_t quantize_position(uint32_t p, uint32_t steps) { return mul_high(p, steps) + (1u << (STEPS_BITS - 1)); }

/* A phase offset in cycles as a phase. */
static inline uint32_t offset_phase(float cycles) { return to_fixed<INDEX_BITS>(cycles) << (32 - INDEX_BITS); }

/* sin(pi u) for u from 0 to 1/2. */
static inline float half_sine(float u)
{
	float v = u * u;
	return u * (3.1415820f + v * (-5.1671427f + v * (2.5418977f + v * -0.5546324f)));
}

/* Level of the windowed Syncs: cos(pi q), q the distance from the middle of the cycle. The half window rises and
   falls in a quarter of the cycle each. */
constexpr float WINDOW[4] = { 0.99999218f, -4.9338329f, 4.0399072f, -1.2178017f };	/* by powers of q squared */

template <bool HALF>
static inline float from_middle(uint32_t p)
{
	return float_register((HALF ? saturate<30>(p ^ second_half(p)) << 1 : p) ^ HALF_CYCLE);
}

static inline float window(int mode, uint32_t p)
{
	float q = from_fixed<32>(mode == WARP_SYNC_HALF ? from_middle<true>(p) : from_middle<false>(p)), v = q * q;
	return WINDOW[0] + v * (WINDOW[1] + v * (WINDOW[2] + v * WINDOW[3]));
}

}
