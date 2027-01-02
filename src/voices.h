/* The voices of the DSPs: which part plays each one, and the notes of the parts. */
#pragma once
#include "feature.h"
#include "dsp_link.h"
#include "part_record.h"
#include "voice_alloc.h"

/* The values of SP_MMWMODE. With MVA Engine Off the last is out of reach: a part that loads a sound with it plays Modern, and
   the stored sound keeps it. */
enum Engine { ENGINE_CLASSIC, ENGINE_MODERN, ENGINE_MVA };
extern uint8_t mva_off;

/* One frame to every DSP. */
void dsps_send(unsigned message, unsigned index, unsigned low = 0, unsigned high = 0);
/* A part gets another sound, and has its play mode already: its notes do what the setting Program Change says. */
void part_sound_changes(PartRecord &part);
extern uint8_t notes_at_change;	/* Global parameter 58: SoundChange */
/* A note of a part. The channel tells notes of MPE apart; it is 0 without MPE. */
void part_note_on(PartRecord &part, unsigned note, unsigned velocity, unsigned channel);
void part_note_off(PartRecord &part, unsigned note, unsigned velocity, unsigned channel);
/* Whether each note of a part takes a voice of its own. */
bool part_is_poly(const PartRecord &part);
/* The sustain pedal of a part, for its legato mode. */
void part_pedal(PartRecord &part, bool down);
/* The oscillator mode of a part to the DSPs; build: they also build its wavetables. */
void part_engine_send(const PartRecord &part, bool build);
/* The panel or a message has changed the engine of a part: its voices stop, and the DSPs get the engine and, for a
   Classic part with a Transition, the samples. */
void part_engine_changed(PartRecord &part);
/* After a change of an effect: the last two voices of each DSP play it while a part that is on has one.
   The first such part sets it. Without one its tail rings on until a note needs those voices, or for ten
   seconds. In a Multi all notes end when that changes. */
void effect_voices_update();
/* In each round of the main loop. */
void effect_tail_check();
/* The pan of a part, -64 to 63: into the part and the DSPs. */
bool part_pan_set(PartRecord *part, int pan) LABEL(part_pan_set);
