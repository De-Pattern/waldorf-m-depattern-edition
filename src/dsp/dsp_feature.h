/* What every DSP feature file shares. */
#pragma once
#include <stdint.h>
#include <string.h>
#include "label.h"

/* RAM without wait states that 1.11 never writes, 8 KiB. It is 0 at start and takes no other start value. */
#define FEATURE_RAM __attribute__((section(".feature_ram")))

/* itcm.txt says what runs from the ITCM RAM, 16 KiB without wait states: code that runs through once for a voice in a block. The
   processor would wait for it in every block. A loop is in the instruction cache after its first turn. */

/* memcpy() of the C library copies a byte at a time. */
inline void words_copy(uint32_t *to, const uint32_t *from, unsigned bytes)
{
	for (const uint32_t *end = to + bytes / sizeof *to; to != end; to += 4, from += 4) {
		const uint32_t a = from[0], b = from[1], c = from[2], d = from[3];

		to[0] = a, to[1] = b, to[2] = c, to[3] = d;
	}
}

/* Nor does memset() take more. count: halfwords, a whole number of fours. */
inline void halves_clear(void *to, unsigned count)
{
	uint32_t none = 0;

	__asm__("" : "+r"(none));	/* or the compiler makes a memset() of it */
	for (char *p = static_cast<char *>(to), *end = p + 2 * count; p != end; p += 2 * sizeof none) {
		memcpy(p, &none, sizeof none);
		memcpy(p + sizeof none, &none, sizeof none);
	}
}

/* Clears FEATURE_RAM, loads the ITCM RAM and goes on to app_main. */
void features_run() LABEL(features_run);
