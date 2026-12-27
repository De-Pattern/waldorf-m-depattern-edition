/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"

// Host ids of the parameters: the halfword index in PartParams.
enum SoundIntId {
	SOUNDINT_WAVE1_WARP = 110,	// WarpMode (warp.h); 1.11 has no 110 and 111
	SOUNDINT_WAVE2_WARP = 111,
};

struct PartParams {
	int16_t mode;                      // oscillator algorithm: 0 Classic, 1 Modern
	uint16_t other2;
	int16_t wave1_metaparam_mod_src;
	uint16_t other6;
	int16_t wave2_metaparam_mod_src;
	uint16_t other10[24];
	int16_t wave1_startwave;
	uint16_t other60[5];
	int16_t wave2_startwave;
	uint16_t other72[50];
	int16_t osc_asicbug;
	uint16_t other174[6];
	int16_t transition_enable;
	uint16_t other188[5];
	int16_t smooth_scan_wt;
	uint16_t other200[8];
	int16_t fm_enable_mm;
	uint16_t other218;
	int16_t wave1_warp;            // WarpMode, not in 1.11
	int16_t wave2_warp;
	uint16_t other224[16];
};

extern PartParams part_params[4];
void sound_param_int_set(int part, int id, int16_t value) LABEL(sound_param_int_set);
