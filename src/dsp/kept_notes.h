/* A part gets another sound while its notes play (../sound_change.h). A note that keeps its sound goes to a part that the
   unit does not use, with a copy of all that belongs to the sound. The host does not know: for it the voice stays where it
   was. */
#pragma once
#include <stdint.h>
#include "dsp_feature.h"

/* FRAME_SOUND_CHANGE. */
void sound_change(unsigned part, unsigned how, unsigned spare_parts);
/* Before each block of sound: a voice whose note has ended goes back to its part. */
void kept_notes_end();
/* The host is about to use the voice for a new note. */
void voice_go_home(unsigned voice);
/* Another part gets the voice: a note that still rings on it ends. */
void voice_give(unsigned voice, unsigned part);
/* All notes end. */
void kept_notes_forget();
/* The part that the host knows the voice in. */
unsigned voice_home(unsigned voice);
/* Bend, wheel, controllers, pressure and level of a part also reach its kept notes. */
void kept_notes_follow(uint8_t type, uint8_t part, uint8_t second, uint8_t third);

/* The voice plays a note with a sound from before. */
bool note_kept(unsigned voice);
/* A part plays its Transition instead of oscillator 2. */
bool plays_transition(unsigned part);
/* Kept notes do that in this part. */
bool kept_transition(unsigned part);
/* The slot of the part is in use: by its sound, or by kept notes. */
bool needs_transition(unsigned part);
/* The start waves of a new wavetable of the Modern engine go into those slots: the kept Transitions go to other ones. */
void kept_transitions_leave(uint32_t slots);
/* Waves of the Modern engine go over the Transition of a part, but not over one of kept notes. */
void transition_end(unsigned part);
/* The note ends at once, and the next one starts as after a reset of the voices. */
void voice_stop(unsigned voice);
