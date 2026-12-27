/* The link from the host: frames of four bytes into the queue, and blocks straight into their place (../dsp_block.h). */
#pragma once
#include "dsp_feature.h"
#include "link.h"

/* Before the link starts: this DSP leaves the data line to the host alone, so both DSPs can take a block at once. */
void host_link_init();
/* The rest of the block on the link goes nowhere. */
void host_block_drop();
/* The next frame of the batch that waits in the queue; 0: none is left. */
const uint8_t *host_batch_frame();
/* It is done. */
void host_batch_next();

/* The interrupt of the receiving DMA stream, what the HAL calls when a frame is complete, and the millisecond. */
extern "C" void DMA2_Stream6_IRQHandler();
extern "C" void SysTick_Handler();
struct __SPI_HandleTypeDef;
void host_link_rx_complete(__SPI_HandleTypeDef *) LABEL(host_link_rx_complete);
