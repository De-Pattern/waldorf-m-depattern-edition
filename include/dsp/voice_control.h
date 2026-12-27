/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "part_float_params.h"
#include "ram.h"

struct ModSource {
	uint32_t other0;
	float *values;
};

extern const ModSource mod_source_table[38];

// Smoothed per-voice values and the sources the update reads.
extern float dsp_voice_mix_ringmod[8], dsp_voice_mix_osc2[8], dsp_voice_mix_osc1[8];

extern float dsp_voice_vcf_env_amount[8], dsp_voice_vcf_env_velocity[8];
extern float dsp_voice_vcf_resonance[8], dsp_voice_vcf_cutoff[8];
