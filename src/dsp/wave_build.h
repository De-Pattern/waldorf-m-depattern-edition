/* The wavetables of the Modern engine, built while the voices play. */
#pragma once
#include <stdint.h>
#include "dsp_feature.h"

/* When the main loop has nothing else to do: builds until a block of sound is due, the host has a frame that can go, or
   nothing is left. */
void wave_build_run() LABEL(wave_build_run);
/* The part whose integer parameter arrives next: it can choose a wavetable. */
void wavetable_chosen_by(unsigned part);
/* The start waves of a part are the next to be built. */
bool wave_start_waits(unsigned part);
/* Another part than this one needs the samples of the user wavetable of an oscillator. */
bool wave_build_reads(unsigned osc, unsigned part);
/* A file has been written: sets a bit in the numbers of the contents (sample_files.h). */
void wavetables_outdated(uint16_t mark);
/* A Transition goes into a slot, over the waves of 16 pairs. */
void wave_pairs_take(unsigned slot);
/* 1.11 takes the RAM of the wavetables and Transitions to tune the filters. */
void wave_tables_lost();
/* A voice is about to render: its position goes to waves that are there. False: there are none, and it is silent. */
bool waves_aim(int voice);
/* The wave of an oscillator's wavetable can be played. */
bool wave_there(unsigned osc, unsigned wave);
/* A kept note has ended. */
void own_waves_end(unsigned voice);

/* 1.11 is about to use the buffer for the wavetables of the Classic set. */
bool wave_expand_lost();
