/* Instructions of the Cortex-M7 that the compiler does not choose by itself. */
#pragma once
#include <stdint.h>

/* An integer in a float register as a float, over 2^BITS. */
template <int BITS>
static inline float from_fixed(float v)
{
	__asm__("vcvt.f32.s32 %0, %0, %1" : "+t"(v) : "I"(BITS));
	return v;
}

/* The bits of an integer in a float register. */
static inline float float_register(uint32_t v)
{
	float f;
	__asm__("vmov %0, %1" : "=t"(f) : "r"(v));
	return f;
}

template <int BITS>
static inline float from_fixed(uint32_t v) { return from_fixed<BITS>(float_register(v)); }

static inline uint32_t register_bits(float f)
{
	uint32_t v;
	__asm__("vmov %0, %1" : "=r"(v) : "t"(f));
	return v;
}

/* sum + the products of the lower and of the upper halves, signed. */
static inline uint32_t add_products(uint32_t a, uint32_t b, uint32_t sum)
{
	uint32_t r;
	__asm__("smlad %0, %1, %2, %3" : "=r"(r) : "r"(a), "r"(b), "r"(sum) : "cc");
	return r;
}

/* The lower or the upper halves of two words, that of a below. */
static inline uint32_t packed_low(uint32_t a, uint32_t b)
{
	uint32_t r;
	__asm__("pkhbt %0, %1, %2, lsl #16" : "=r"(r) : "r"(a), "r"(b));
	return r;
}
static inline uint32_t packed_high(uint32_t a, uint32_t b)
{
	uint32_t r;
	__asm__("pkhtb %0, %1, %2, asr #16" : "=r"(r) : "r"(b), "r"(a));
	return r;
}
/* Two sums of 16 bits. */
static inline uint32_t add_halves(uint32_t a, uint32_t b)
{
	uint32_t r;
	__asm__("sadd16 %0, %1, %2" : "=r"(r) : "r"(a), "r"(b) : "cc");
	return r;
}

/* Floats of 16 bits: 11 bits of precision up to 65504, on the same steps as 1/16384 below that. */
static inline uint16_t to_half(float v)
{
	__asm__("vcvtb.f16.f32 %0, %0" : "+t"(v));
	return (uint16_t)register_bits(v);
}
static inline float from_half(uint16_t v)
{
	float f = float_register(v);
	__asm__("vcvtb.f32.f16 %0, %0" : "+t"(f));
	return f;
}
/* Two in a word, the first one in the lower half. */
static inline uint32_t to_halves(float first, float second)
{
	float pair;
	__asm__("vcvtb.f16.f32 %0, %1" : "=t"(pair) : "t"(first));
	__asm__("vcvtt.f16.f32 %0, %1" : "+t"(pair) : "t"(second));
	return register_bits(pair);
}
static inline void from_halves(uint32_t v, float &first, float &second)
{
	const float pair = float_register(v);
	__asm__("vcvtb.f32.f16 %0, %1" : "=t"(first) : "t"(pair));
	__asm__("vcvtt.f32.f16 %0, %1" : "=t"(second) : "t"(pair));
}

/* The nearest whole number in the range of a sample. */
static inline int16_t to_sample(float v)
{
	int r;
	__asm__("vcvtr.s32.f32 %0, %0" : "+t"(v));
	__asm__("ssat %0, #16, %1" : "=r"(r) : "r"(register_bits(v)) : "cc");
	return (int16_t)r;
}
