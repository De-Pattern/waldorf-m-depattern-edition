/* The effect slot of the sounds on a DSP (../effect.h). README.md says where each function attaches. */
#pragma once
#include <stdint.h>
#include "dsp_feature.h"

/* Fills the tables. Once, before the first block. */
void effects_init();
/* The voices of a block are complete: the effects, in place. The analog filters and amplifiers of the voices get their
   values after it. blocks: 16 unsigned halfwords for each of the eight voices. */
void effects_run(uint16_t (*blocks)[16]) LABEL(effects_run);

/* Frames of the host. */
void effect_param_set(unsigned part, unsigned param, int8_t value);
void effect_voices_set(unsigned part, bool on);
/* The effect of a part, with its knobs, also in another part. */
void effects_part_copy(unsigned from, unsigned to);

/* All parameters of a part, in the order of EffectParam. */
const int8_t *effect_values(unsigned part);

/* Whether the converter of this voice plays the effect: its samples and its amplifier are the effect's own. */
bool effect_voice(unsigned voice);

/* 1.11 is about to use the RAM of the shared effect for the Auto Tune. */
void effect_ram_lost();
