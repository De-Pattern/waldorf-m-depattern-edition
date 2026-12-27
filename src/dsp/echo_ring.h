/* The delay line of Spiral and Crystal: 16 bits a word, in the pieces of RAM that 1.11 needs only while it builds a
   wavetable or tunes a filter. */
#pragma once
#include <math.h>
#include <stdint.h>
#include "dsp_feature.h"
#include "m7.h"
#include "ram.h"
#include "wavetable.h"

namespace echo {

/* Words, in the order of their places. */
constexpr unsigned TUNING_WORDS = 8192, CURVE_WORDS = 7168, LOAD_WORDS = 8192, WORK_WORDS = 8192;
constexpr unsigned CURVE_FLOATS_USED = 512;		/* 1.11 reads the start of that table */
constexpr unsigned RING = TUNING_WORDS + CURVE_WORDS + LOAD_WORDS + WORK_WORDS;
constexpr float RING_ONE = 4096;			/* a word goes to 8 times the level of a voice */

inline int16_t *ring_word(unsigned place)
{
	if (place < TUNING_WORDS)
		return reinterpret_cast<int16_t *>(calib_fft_im) + place;
	place -= TUNING_WORDS;
	if (place < CURVE_WORDS)
		return reinterpret_cast<int16_t *>(curve_ram + CURVE_FLOATS_USED) + place;
	place -= CURVE_WORDS;
	if (place < LOAD_WORDS)
		return wt_load_buf + 1 + place;
	return reinterpret_cast<int16_t *>(wt_work_im) + (place - LOAD_WORDS);
}

/* Pieces are whole numbers of four words. */
inline void ring_clear()
{
	const unsigned pieces[] = {TUNING_WORDS, CURVE_WORDS, LOAD_WORDS, WORK_WORDS};
	unsigned place = 0;

	for (unsigned piece : pieces) {
		halves_clear(ring_word(place), piece);
		place += piece;
	}
}

/* v as a word. What it loses by rounding goes into the next one, so the noise of many rounds lies at the top. */
inline int16_t ring_value(float v, float &lost)
{
	const float exact = v * RING_ONE + lost;
	const int16_t word = to_sample(exact);
	const float left = exact - (float)word;

	lost = fabsf(left) <= 1 ? left : 0;
	return word;
}

}
