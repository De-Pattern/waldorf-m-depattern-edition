/* The places of the encoders. Only turns of the two main encoders change: their pushes and lights keep to what is printed
   beside them. A push of an envelope dial resets the value that the dial turns. The panel test sees the encoders as built. */
#include "panel_encoders.h"
#include "app_task.h"
#include "event_ring.h"
#include "host_constants.h"
#include "ui.h"

enum {
	ENC_PROGRAM = ENC_VALUE0 - 1,	/* the Single/Multi encoder */
	ENC_ENVELOPE0 = 16,
	BTN_ENVELOPE0 = 31,
	ENVELOPE_DIALS = 8,
	STAGES = ENVELOPE_DIALS / 2,
	SELECT_VIEW_ENVELOPE = 4,	/* what the envelope dials edit: */
	ENVELOPE_FILTER_AMP = 3,	/* 0 to 2 are Wave 1-4, Wave 5-8 and Free, which alternate times and levels */
};

FEATURE_RAM uint8_t main_encoders_swapped;
FEATURE_RAM uint8_t envelope_dials_grouped;

uint32_t encoder_control(uint32_t code)
{
	if (main_encoders_swapped && (code == k::ENC_PAGE || code == ENC_PROGRAM))
		return k::ENC_PAGE + ENC_PROGRAM - code;
	return code;
}

uint32_t panel_control(const uint8_t *frame, uint32_t code, uint32_t type)
{
	if (type != UI_EVT_ENCODER && type != UI_EVT_BUTTON)
		return code;
	const uint32_t first = type == UI_EVT_ENCODER ? ENC_ENVELOPE0 : BTN_ENVELOPE0, dial = code - first;

	if (dial < ENVELOPE_DIALS) {
		const uint32_t envelope = *reinterpret_cast<const uint32_t *>(frame + FRAME_SELECT_VIEW + SELECT_VIEW_ENVELOPE);

		if (!envelope_dials_grouped || envelope >= ENVELOPE_FILTER_AMP)
			return code;
		return first + (dial < STAGES ? 2 * dial : 2 * (dial - STAGES) + 1);
	}
	return type == UI_EVT_ENCODER ? encoder_control(code) : code;
}
