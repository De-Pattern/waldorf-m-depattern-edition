/* The shape of the envelopes and the modulation of Detune: what a sound adds to the engine of 1.11 (../effect.h). */
#pragma once
#include "label.h"

struct LfoState;

/* The four envelopes of a voice have moved: bends their levels, before anything reads them. With all settings at 0 the levels
   stay as 1.11 has them, bit for bit. */
void shape_envelopes(int voice) LABEL(shape_envelopes);
/* The pitch of both oscillators of a voice is new: moves it by the modulation of Detune. */
void shape_detune(int voice) LABEL(shape_detune);
/* The LFOs of a voice have the symmetry of their knobs: moves it by its modulation. */
void shape_symmetry(LfoState *lfos, int voice) LABEL(shape_symmetry);
