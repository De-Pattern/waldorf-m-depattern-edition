/* Sound and Multi edits over MIDI, in and out. */
#pragma once
#include "feature.h"
#include "part_record.h"

/* ---- out (midi_out_panel.cpp): what the panel changes, to the outputs Controls Send selects ---- */
/* The control change of a knob; 1.11's function. CC 38 is the data entry of an NRPN, so Osc 2 Octave, which
   1.11 sends as CC 38, goes out as a Sound Parameter message. */
void midi_send_control_change(uint32_t controller, uint32_t value) LABEL(midi_send_control_change);
/* A sound parameter event before it is dispatched: a parameter without a controller goes out as a Sound
   Parameter message (71h), one MIDI has set goes nowhere. Returns the parameter number. */
uint32_t midi_knob_out(uint32_t code, int value);
/* A Sound Parameter message (71h) for the part that is selected. */
void midi_sound_param_out(int param, int value);
/* part_set_field for the encoders of the Multi page: also sends the Multi Parameter message (7Bh). */
void part_set_field_out(PartRecord *record, int field, int value) LABEL(part_set_field_out);
/* part_assign_sound for a sound loaded on the panel: also sends Bank Select (CC 32) and Program Change. */
void part_assign_sound_out(void *view, int bank, int slot, int part) LABEL(part_assign_sound_out);
/* Sends the State message (61h) when the mode or the selected part has changed. */
void midi_state_out();
/* In every round of the main loop: what waits for the DIN output, a few bytes ahead of it. */
void midi_later_out();
/* F0 3E 30 00 61, mode (0 Single, 1 Multi), bank, sound, arrangement slot, voice count, selected part, F7. */
void midi_state_bytes(uint8_t out[12]);

/* ---- in (midi_edit.cpp) ---- */
enum { EDIT_PART_SHIFT = 12 };	/* 1.11 has 8: the effects end above parameter 255 */
/* Event UI_EVT_SET_SOUND_PARAM, code = part << EDIT_PART_SHIFT | parameter: writes a sound parameter that came as SysEx or
   NRPN. The arpeggiator, a user wavetable and the transition follow, as they do on the panel. */
void midi_edit_apply(uint32_t code, int value);
/* sound_edit_param for a control change: the page on screen follows. */
void midi_control_edit(PartRecord *part, int param, int value) LABEL(midi_control_edit);
/* The NRPN controllers of a channel; false for any other. CC 99 and 98 select a sound parameter, CC 6 takes
   the high 7 bits of the value and CC 38 the low 7 and applies it. The value is that of the Sound Parameter
   message: 8192 plus the value; for Transition Start and End its low 14 bits, bit 14 stays. CC 101 or 100, or
   the number 127/127, deselects. */
bool midi_nrpn(PartRecord *part, unsigned channel, unsigned controller, unsigned value) LABEL(midi_nrpn);
/* The registered parameters of a channel (RPN): true for data entry that belongs to one. CC 101 and 100 select it,
   0/0 is the bend range, CC 6 sets the semitones for both oscillators of the part, 0 to 96, and 127 gives the ranges
   of the sound back. No other one does anything. CC 38, the cents, is ignored. Without a part the data entry
   changes nothing. */
bool midi_rpn(PartRecord *part, unsigned channel, unsigned controller, unsigned value) LABEL(midi_rpn);

/* ---- bend range of a part (sound_send.cpp) ---- */
constexpr unsigned BEND_RANGE_MAX = 96;
constexpr unsigned BEND_RANGE_OF_SOUND = 127;
/* Semitones for both oscillators of a part until the next call, also when another sound loads. The sound keeps its
   own ranges; BEND_RANGE_OF_SOUND uses those. */
void part_bend_range_set(PartRecord *part, unsigned semitones) LABEL(part_bend_range_set);
