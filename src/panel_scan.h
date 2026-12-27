/* The pots, encoders, buttons and LEDs of the panel. */
#pragma once
#include "feature.h"
#include "panel.h"

enum {
	POT_ADDRESSES = 8,		/* of the multiplexers in front of the four converter inputs */
	POT_INPUTS = 4,
};

/* The converter has measured the four inputs at one address: on to the next one. */
void panel_mux_next_channel(mcu::ADC *, void *) LABEL(panel_mux_next_channel);
/* In every round of the main loop: posts what was turned and pressed. */
void panel_scan() LABEL(panel_scan);
