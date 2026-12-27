/* User wavetables and Transitions from the host, in blocks that come in any order (../dsp_block.h). */
#pragma once
#include <stdint.h>
#include "dsp_feature.h"

/* The set bit of a mask that is nearest to a place. The mask is not 0. */
inline int nearest_bit(uint32_t mask, int place)
{
	const uint32_t above = mask >> place, below = mask << (31 - place);
	const int up = above ? __builtin_ctz(above) : 32, down = below ? __builtin_clz(below) : 32;

	return up <= down ? place + up : place - down;
}

/* The interrupt of the link. FRAME_FILE goes into the queue: until its turn the place takes no blocks, and what it has does not
   count. */
void sample_file_arrives(unsigned what);
/* The answer to FRAME_BLOCK, and with BLOCK_READY where the samples go. */
uint8_t sample_block(uint8_t what, uint16_t number, uint32_t **to);
/* All of it has come and is right. False: another file has taken the place meanwhile. */
bool sample_block_done(uint8_t what, uint16_t number);

/* The main loop. FRAME_FILE has its turn, unless it has to wait: for the wavetable that another part builds from the samples
   it replaces, and for the end of Auto Tune. 1.11 drops all frames until then, but the link stays idle behind this one. */
bool sample_file_waits(unsigned what, uint16_t number);
void sample_file(unsigned what, uint16_t number);
/* The Classic engine: waves that have come since the last look go to the parts that play them. */
void sample_files_run();

/* The contents of the user wavetable of an oscillator: a number for comparison. */
uint16_t wavetable_contents(unsigned osc);
/* A bit for each pair of waves of it that is there. */
uint32_t wavetable_pairs(unsigned osc, uint16_t contents);
/* Waves of the Modern engine go over a piece of a Transition: a pair, one of 16 in a slot. */
void transition_pair_lost(unsigned slot, unsigned pair);
/* They go over the whole slot: the rest of its file has no place any more. */
void transition_lost(unsigned slot);
/* 1.11 takes the RAM to tune the filters. */
void transitions_lost();
/* A Transition also goes to the slot of another part. */
void transition_copy(unsigned from, unsigned to);

/* Converts a user wavetable, in place of 1.11. False: it is one of the factory. */
bool classic_build(int mode, int slot, int8_t *to, int bank) LABEL(classic_build);
/* Two parts change their wavetables of the Classic engine. */
void classic_swap(unsigned a, unsigned b);
/* The nearest wave that is there. False: there is none. */
bool classic_wave(unsigned osc, unsigned part, int &wave);
