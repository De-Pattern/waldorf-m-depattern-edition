/* The modulation sources with those this project adds. */
#pragma once
#include "dsp_feature.h"
#include "voice_control.h"
#include "voice_spread.h"

/* The table of 1.11 and the added sources. The two readers in 1.11 use this one. */
extern ModSource mod_sources[MOD_SOURCES];

/* Fills mod_sources; before app_main. */
void mod_sources_init();
/* The place of a voice, from the start of its next note. */
void voice_place_set(unsigned voice, unsigned place);
