/* Random numbers for the effects: xorshift of G. Marsaglia. */
#pragma once
#include <stdint.h>

struct Random {
	uint32_t state;

	uint32_t bits()
	{
		state ^= state << 13;
		state ^= state >> 17;
		return state ^= state << 5;
	}
	float unit() { return (float)(bits() >> 8) * (1.0f / (1 << 24)); }		/* 0 to 1 */
	float sides() { return (float)(int32_t)bits() * (1.0f / 2147483648.0f); }	/* -1 to 1 */
};
constexpr uint32_t RANDOM_SEED = 2463534242u;
