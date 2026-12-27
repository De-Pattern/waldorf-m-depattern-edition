/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "regs.h"

/* The QUADSPI peripheral, and the ticks to sleep between status polls (0: poll without sleeping). */
struct QspiDevice {
	uint32_t other0[2];
};
