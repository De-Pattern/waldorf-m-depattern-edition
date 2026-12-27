/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>

struct GlobalLfoState {
	uint16_t other0;
	uint16_t beat_ms;       // uwTick at the last beat; padding in 1.11, like beats and at_start
	float phase;
	float prev_phase;       // phase one update ago (sample and hold wrap detection)
	uint32_t other12[4];
	uint16_t other28;
	uint16_t beats;         // since MIDI Start, below BEATS_WRAP (global_lfo_sync.cpp)
	uint32_t other32[4];
	float sync_step;        // phase step while MIDI synced (command 25)
	uint8_t synced;         // 1 while MIDI synced
	uint8_t at_start;       // 1 from MIDI Start to the first beat
};

static_assert(sizeof(GlobalLfoState) == 56, "GlobalLfoState size");

extern GlobalLfoState global_lfo;
