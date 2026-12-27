/* The way of a voice into the effect of the DSP: a digital copy of its analog filter, which comes after the converter. */
#pragma once
#include <stdint.h>
#include "shared_effect.h"

namespace send {

/* Four poles and the resonance. */
struct Filter {
	float pole[4];
};
struct FilterSettings {
	float part;		/* of the way to the input that a pole goes in a sample */
	float resonance;
};
FilterSettings filter_settings(float hz, float resonance);

/* Adds a block of a voice, unsigned halfwords as 1.11 has them, to the input. The level goes from the first to the second
   value during the block. */
void add(Filter &f, const FilterSettings &to, const uint16_t *block, float *input, float from_level, float to_level);

}
