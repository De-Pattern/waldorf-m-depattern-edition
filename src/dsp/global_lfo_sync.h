/* The global LFO on MIDI clock keeps its place in the bar. */
#pragma once
#include <stdint.h>
#include "label.h"

/* Command 25, which the host sends once a beat, as its three bytes: the cycle length (bits 0-4) and the high bits of the
   tempo, whether the LFO is synced, the low byte of the tempo. True: the command is done. */
bool global_lfo_beat(uint8_t bar_and_tempo, uint8_t synced, uint8_t tempo_low) LABEL(global_lfo_beat);
/* Command 27, at MIDI Start. */
void global_lfo_start() LABEL(global_lfo_start);
