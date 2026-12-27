/* Frames from the host that 1.11 ignores or gets wrong. */
#pragma once
#include <stdint.h>
#include "dsp_feature.h"

/* The version of this extension and the CRC of its code, one line. */
extern const char build_text[];

extern volatile uint8_t sai_a_block_ready;	/* 1: a block of sound is due */

/* The main loop starts to render a block of sound. 1.11 took note of that at the end, and so it lost the next block, 3.2 ms
   of sound, when that became due before the end. */
void block_begin() LABEL(block_begin);

/* The next frame of the queue has to wait: a block of sound is due and has its turn, or the frame needs something that the
   DSP does not have yet. That is a note of the Modern engine before its start waves, or a file in the place of samples that
   are still in use. Runs the frames of a batch when that is next. */
bool host_frame_waits() LABEL(host_frame_waits);

/* Sees each frame before 1.11 does. True: the frame is done. */
bool host_command(uint8_t type, uint8_t index, uint8_t parameter, uint8_t value) LABEL(host_command);
