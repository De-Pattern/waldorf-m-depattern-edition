/* The oscillator warps of the Classic and Modern engines (warp.h has the modes). README.md says where each
   function attaches. */
#pragma once
#include <stdint.h>
#include "label.h"

/* Clears the state and fills the tables. Runs once, before the first block. */
void warp_init() LABEL(warp_init);

/* Sees each integer sound parameter, and takes SOUNDINT_WAVE1_WARP and SOUNDINT_WAVE2_WARP. Returns 0 for every other id. */
int warp_param_set(int part, int id, int16_t value) LABEL(warp_param_set);

/* Renders a block of a voice whose part has a warp on: 16 halfwords into out, one more noise sample into
   extra_noise. Returns 0 when 1.11 has to render the voice. Either way the voice gets a wave that is there. */
int warp_voice(int voice, uint16_t *out, float *extra_noise) LABEL(warp_voice);
