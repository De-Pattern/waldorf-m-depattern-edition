/* Samples and frames in blocks to a DSP: what the host and the DSP agree on. Compiled into both images. 1.11 sends every
   sample as a frame of its own with a pause behind it, 0.6 s for a wavetable.
   FRAME_FILE says which contents a target gets: a user wavetable or a Transition. It takes its turn in the queue of the
   DSP. The blocks of the file come after it in any order, with other frames in between, so the DSP can have the part first
   that the next note plays. The host sends FRAME_BLOCK for each and waits for an answer on the serial line of the DSP.
   After BLOCK_READY the block goes out in one piece, under one chip select. FRAME_BLOCK_CHECK follows with its sum, and the
   DSP answers BLOCK_READY or BLOCK_WRONG.
   FRAME_BATCH announces frames in a block, the parameters of a sound. It has no answer: the host leaves BATCH_PAUSE_US.
   The DSP runs them when FRAME_BLOCK_CHECK has its turn in the queue. */
#pragma once
#include <stdint.h>

/* 1.11 has the types 2 to 34 and ignores others. */
enum {
	FRAME_FILE = 42,	/* FileTarget, part and FILE_CHANGED, number (two bytes, the low one first) */
	FRAME_BLOCK = 43,	/* target * FILE_BLOCKS + block, number */
	FRAME_BLOCK_CHECK = 44,	/* 0, sum (two bytes, the low one first) */
	FRAME_BATCH = 45,	/* number of frames, a multiple of BATCH_STEP, less one */
	BLOCK_BYTES = 2048,
	FILE_BLOCKS = 32,	/* the places for blocks in a target */
	WAVETABLE_BLOCKS = 16,
	BATCH_FRAMES = 256,
	BATCH_STEP = 32,	/* frames of the type 0 fill it up: the DSP ignores them */
	BATCH_PAUSE_US = 20,
	/* ACK, NAK, SYN, CAN and SUB, which no text of a DSP has */
	BLOCK_READY = 0x06,
	BLOCK_WRONG = 0x15,
	BLOCK_LATER = 0x16,	/* the file of the block has not had its turn, or the last batch still runs */
	BLOCK_HAVE = 0x18,
	FILE_HAVE = 0x1A,	/* all blocks of the file */
};
enum FileTarget {
	FILE_WAVETABLE1,
	FILE_WAVETABLE2,
	FILE_TRANSITION,	/* one for each of the four parts */
	FILE_TARGETS = FILE_TRANSITION + 4,
	FILE_TARGET_MASK = 7,
	FILE_PART_SHIFT = 3,	/* the part that plays it */
	FILE_PART_MASK = 3,
	/* The number is that of a place in the flash, never 0: the same number is the same contents, until a file is written.
	   One was, since the last FRAME_FILE: the numbers from before count no more. */
	FILE_CHANGED = 0x80,
};

/* Each word turns the sum by a bit, so the order counts too. */
inline uint32_t block_sum(uint32_t sum, uint32_t word) { return (sum << 1 | sum >> 31) + word; }
inline uint16_t block_check(uint32_t sum) { return static_cast<uint16_t>(sum ^ sum >> 16); }
