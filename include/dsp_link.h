/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "ram.h"
#include "display.h"
#include "pin.h"

// Frame messages (byte 0 of a frame), as the DSP image numbers them.
enum DspMessage : uint8_t {
	DSP_MSG_NOTE_ON = 2,
	DSP_MSG_NOTE_LEGATO = 5,
	DSP_MSG_VOICE_SYNC_HOLD = 6,
	DSP_MSG_NOTE_OFF = 7,
	DSP_MSG_PITCH_BEND = 8,
	DSP_MSG_MOD_WHEEL = 9,
	DSP_MSG_SOUND_PARAM_INT = 10,
	DSP_MSG_SOUND_PARAM_FLOAT = 11,
	DSP_MSG_TRANSITION_RANGE = 12,
	DSP_MSG_PART_SETTING = 13,
	DSP_MSG_PART_OSC_MODE = 14,
	DSP_MSG_VOICE_TO_PART = 18,
	DSP_MSG_VERSION_QUERY = 19,
	DSP_MSG_ALL_NOTES_OFF = 20,
	DSP_MSG_PART_AUX_OUT = 22,
	DSP_MSG_PART_PARAM = 23,
};

// One 4-byte frame: message, part or index, two value bytes.
struct DspFrame {
	uint8_t other0[4];
};

// Board pin table the SPI driver of the DSP link (its first byte is the
// SPI number), then the chip selects of DSP 0 (PA15) and DSP 1 (PB2).
struct DspLinkPins {
	uint32_t other0;
	Pin dsp0;
	Pin dsp1;
};

extern DspLinkPins dsp_link_pins;
extern uint8_t note_on_toggle;  // flips on every note on sent
void dsp_link_send(const DspFrame *frame, uint32_t dsp) LABEL(dsp_link_send);
void dsp_send_global_param(uint8_t id, uint8_t value, uint32_t dsp) LABEL(dsp_send_global_param);
void dsp_send_all_notes_off(uint32_t dsp) LABEL(dsp_send_all_notes_off);
void dsp_send_global_lfo_sync(int32_t tempo, uint8_t value_index, uint8_t sync_on, uint32_t dsp) LABEL(dsp_send_global_lfo_sync);

extern uint8_t system_dsp_count;        // 1 or 2 DSPs

extern float note_frequency[128];       // frequency of each note in Hz

void tuning_note_send_to_dsp(uint32_t note) LABEL(tuning_note_send_to_dsp);

// Voice map and engine modes.
void dsp_send_voice_map(uint32_t voice_count) LABEL(dsp_send_voice_map);

void dsp_resend_voice_map_and_engine_modes() LABEL(dsp_resend_voice_map_and_engine_modes);
void lfo_led_set_lfo2_symmetry(int32_t value) LABEL(lfo_led_set_lfo2_symmetry);
void lfo_led_set_lfo1_symmetry(int32_t value) LABEL(lfo_led_set_lfo1_symmetry);
void dsp_all_notes_off() LABEL(dsp_all_notes_off);
void dsp_send_default_part_params() LABEL(dsp_send_default_part_params);
void parts_reset() LABEL(parts_reset);
