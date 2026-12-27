/* A sample of a voice as 1.11 hands it to the converters: 1 is 24575.25 above the centre. */
#pragma once
#include <math.h>
#include <stdint.h>

constexpr float SAMPLE_CENTRE = 32767.0f, SAMPLE_SCALE = 24575.25f, SAMPLE_LIMIT = 0.9999f;

static inline float sample_value(uint16_t v)
{
	return (float)(int)v * (1 / SAMPLE_SCALE) - SAMPLE_CENTRE / SAMPLE_SCALE;
}

static inline uint16_t output_sample(float v)
{
	v = fminf(fmaxf(v, -SAMPLE_LIMIT), SAMPLE_LIMIT);
	return (uint16_t)(uint32_t)(SAMPLE_CENTRE + v * SAMPLE_SCALE);
}
