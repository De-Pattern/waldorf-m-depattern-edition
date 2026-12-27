/* The way to the DSPs: frames, the frames of a sound together in a batch, and blocks (dsp_block.h). */
#pragma once
#include "feature.h"
#include "dsp_link.h"

/* One frame to every DSP. Both listen at once, so it takes the time of one. */
void dsps_link_send(const DspFrame &frame);
/* From here on those frames wait for each other. A frame to one DSP alone sends them off, and so does the end. */
void dsp_batch_begin();
void dsp_batch_end();
/* Before a frame goes to one DSP: 1.11 sends it. */
void dsp_frame_before() LABEL(dsp_frame_before);

/* Whether the DSPs know blocks. Those of 1.11 do not. */
bool dsps_take_blocks();
/* A bit for each DSP of the unit. */
unsigned dsps_all();
/* The answer of a DSP to a frame. 0: none. */
int dsp_ask(const DspFrame &frame, unsigned dsp);
/* A block to the DSPs of a mask, which have said that they are ready. `read` puts its bytes into a buffer, piece by piece, while
   the last piece is on its way. Returns the sum. */
uint16_t dsps_block_send(unsigned dsps, bool slow, void (*read)(uint32_t &at, uint8_t *to, uint32_t size), uint32_t at);
/* The DSPs of the mask that do not have the block with this sum. later: at least one of them can take it later. */
unsigned dsps_block_wrong(unsigned dsps, uint16_t sum, bool &later);
