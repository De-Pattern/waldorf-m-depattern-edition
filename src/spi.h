/* SPI1, the link to the DSPs (RM0394 42.6). */
#pragma once
#include <stdint.h>

enum : uint32_t {
	SPI_CLOCK_MASK = 7 << 3,	/* config1: BR */
	SPI_20_MHZ = 1 << 3,
	SPI_10_MHZ = 2 << 3,
	SPI_TX_DMA = 1 << 1,	/* config2 */
	SPI_TX_ROOM = 1 << 1,	/* status */
	SPI_BUSY = 1 << 7,
	SPI_TX_LEFT = 3 << 11,	/* what the transmit FIFO still has */
};
struct Spi {
	volatile uint32_t config1, config2, status, data;
};
static Spi &spi1 = *reinterpret_cast<Spi *>(0x40013000);
