/* Which control an encoder of the panel is. Two settings on page S6 give encoders another place; both start as in 1.11. */
#pragma once
#include "feature.h"

/* Global parameter 59: 1 when the Sound/System encoder selects sounds and the Single/Multi encoder turns pages. */
extern uint8_t main_encoders_swapped;
/* Global parameter 60: 1 when the dials of the Wave and Free envelopes are four times and four levels, not pairs. */
extern uint8_t envelope_dials_grouped;

/* The control that a turn of an encoder is for. */
uint32_t encoder_control(uint32_t code);
/* The control that a panel event is for. frame is that of the App task. */
uint32_t panel_control(const uint8_t *frame, uint32_t code, uint32_t type);
