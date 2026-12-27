/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>

// Ids of the float sound parameters (command 11): word index in a part's 512-byte block.
enum SoundFltId {
	SF_WAVE1_METAPARAM = 1,
	SF_WAVE1_METAPARAM_MOD_AMOUNT = 2,
	SF_WAVE2_METAPARAM = 3,
	SF_WAVE2_METAPARAM_MOD_AMOUNT = 4,
	SF_MIX_OSC1_LEVEL = 27,
	SF_MIX_OSC2_LEVEL = 28,
	SF_VCF_CUTOFF = 36,
	SF_VCF_RESONANCE = 37,
	SF_VCF_ENV_AMOUNT = 38,
	SF_VCF_ENV_VELOCITY = 39,
	SF_MIX_RINGMOD_LEVEL = 87,
	SF_FM_DEPTH_MM = 105,
};

struct alignas(4) PartMix {
	uint8_t other0[32];
};

struct alignas(4) PartMulti {
	uint8_t other0[16];
};

extern float part_float_params[4][128];
extern PartMix dsp_part_mix[4];
extern PartMulti dsp_part_multi[4];
