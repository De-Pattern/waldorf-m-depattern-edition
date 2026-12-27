/* DMA1 (RM0394 11.6). Channel 1 takes the pots from the converter, channel 3 feeds the DSP link. */
#pragma once
#include <stddef.h>
#include <stdint.h>

enum : uint32_t { DMA_ENABLE = 1 };	/* DmaChannel::config */

struct DmaChannel {
	volatile uint32_t config, count, peripheral, memory;
};
struct Dma {
	volatile uint32_t status, clear;
	struct { DmaChannel channel; uint32_t reserved; } channels[7];
	uint32_t reserved[5];
	volatile uint32_t select;
};
static_assert(offsetof(Dma, select) == 0xA8, "RM0394 11.6.8");
static Dma &dma1 = *reinterpret_cast<Dma *>(0x40020000);
