/* What src/ uses of firmware 1.11. */
#pragma once
#include "label.h"
#include <stdint.h>
#include "dual_osc.h"

enum {
	DIGIVCF_HP12 = 2,
	DIGIVCF_FM_LP = 13,
	DIGIVCF_FM_HP = 15,
	DIGIVCF_RESOCOMP = 18,
};

// Classic engine: LP12, BP12, HP12 and FBOOST only.
void digivcf_block_basic(MDualOsc *osc, float *buf) LABEL(digivcf_block_basic);

// Wavetable engines: wt is the wavetable RAM, osc2 the oscillator 2 output (FM+LP, FM+HP).
void digivcf_block(MDualOsc *osc, float *buf, const float *osc2, const int16_t *wt) LABEL(digivcf_block);
