/* Oscillator 2 of a Classic Transition: the recorded wave of the part. */
#pragma once
#include "warp_state.h"

namespace warp {

constexpr int RECORDING_BITS = 15;			/* full level of the recording */

/* The next OUT samples of the recording at the pitch of oscillator 2, by the loop type of the sound. */
void play_sample(MDualOsc *osc, int part, float *out);

}
