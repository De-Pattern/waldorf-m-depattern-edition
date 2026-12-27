/* The program that installs firmware in a DSP, and what the host and it say to each other. ST's boot loader puts it into the
   RAM of both DSPs (dsp_install.cpp). Then the host sends frames over the link, to both at once. First the program wants the
   table, which has the CRC-32 of each block of the new image. That tells it which blocks its flash does not have yet. It
   takes the table and each block only when the CRC is right, and erases nothing before it has them all. */
#pragma once
#include <stdint.h>
#include "dsp_block.h"

enum : uint32_t {
	LOADER_ADDRESS = 0x20020000,	/* ST's boot loader has the first 16 KiB of the RAM for itself */
	LOADER_BLOCK_BYTES = 256,
	LOADER_BLOCK_WORDS = LOADER_BLOCK_BYTES / sizeof(uint32_t),
	LOADER_BLOCKS_MAX = 4096,	/* the flash, 1 MiB */
	LOADER_RUN_MAX = 32,		/* blocks that one answer asks for */
	/* LoaderFrame::kind is the number of a block from 0, with the blocks of the table behind those of the image, or */
	LOADER_ASK = 0x10000,		/* for one DSP, which answers */
	LOADER_WRITE,			/* a DSP that has all it needs writes it into its flash */
	LOADER_SUM_START = 0x5A17C0DE,	/* a line that hangs gives no frame */
	LOADER_ANSWER_CHECK = 0x5A,
};

/* In front of the program, for ST's boot loader and for the program itself. */
struct LoaderHeader {
	uint32_t stack, entry;
	uint32_t blocks, table_crc;	/* blocks of the image, and the CRC-32 of its table without the zeros at the end */
};

struct LoaderFrame {
	uint32_t kind;
	uint32_t data[LOADER_BLOCK_WORDS];	/* 256 bytes of the image, or the CRC-32 of 64 blocks */
	uint32_t sum;
};
inline uint32_t loader_sum(const LoaderFrame &frame)
{
	uint32_t sum = block_sum(LOADER_SUM_START, frame.kind);

	for (uint32_t word : frame.data)
		sum = block_sum(sum, word);
	return sum;
}

enum LoaderState : uint8_t {
	LOADER_WANTS = 1,	/* blocks: `count` from `first` on, and `missing` in all */
	LOADER_FULL,		/* it has all it needs to write */
	LOADER_DONE,		/* the flash is that of the image */
	LOADER_TWO_BANKS,	/* a flash set up in another way than that of the M */
};
/* Comes over the serial line. A DSP at work gives none. */
struct LoaderAnswer {
	uint8_t state, count;
	uint16_t first, missing;
	uint8_t reserved, check;	/* the XOR of all bytes is LOADER_ANSWER_CHECK */
};
