/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "label.h"
#include "midi.h"
#include "host_data.h"

/* Settings bytes the engine reads, written by sound_param_apply_arp_lfo and by reset. */
struct ArpSettings {
	uint16_t other0[2];
	uint16_t tempo;	/* BPM */
	uint16_t other6[6];
};

struct ArpState {
	uint8_t other0[988];
	int32_t run_mode;	/* settings mode as last seen by the clock tick; 0 off */
	uint8_t other992[92];
	ArpSettings settings;	/* the record sound_param_apply_arp_lfo writes */
};

static_assert(offsetof(ArpState, settings) == 1180 - 96, "arp layout");
extern ArpState arp;
void sound_param_apply_arp_lfo(uint32_t parameter, int32_t value) LABEL(sound_param_apply_arp_lfo);
