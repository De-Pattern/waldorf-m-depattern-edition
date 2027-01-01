/* How long the blocks take on the processor itself: the emulators count instructions, not the waits for the flash. */
#include "load_meter.h"
#include "debug_printf.h"
#include "dsp_feature.h"

/* Armv7-M Architecture Reference Manual, C1. */
static volatile uint32_t &reg(uint32_t address) { return *reinterpret_cast<volatile uint32_t *>(address); }

enum : uint32_t {
	DEMCR = 0xE000EDFC, DEMCR_TRACE = 1 << 24,
	DWT_CTRL = 0xE0001000, DWT_CYCCNT = 0xE0001004, DWT_LAR = 0xE0001FB0, LAR_KEY = 0xC5ACCE55,
	BLOCK_CYCLES = 691200,			/* 128 frames at 40 kHz, 216 MHz */
	PERCENT = BLOCK_CYCLES / 100,
	MEAN_SHIFT = 6,
	MOST = 999,
};

FEATURE_RAM static struct {
	uint32_t begin, done;	/* cycles */
	uint32_t mean, longest;
	uint16_t late;
} meter;

void load_meter_on()
{
	reg(DEMCR) = reg(DEMCR) | DEMCR_TRACE;
	reg(DWT_LAR) = LAR_KEY;
	reg(DWT_CTRL) = reg(DWT_CTRL) | 1;
}

void load_block_begin()
{
	const uint32_t used = meter.done - meter.begin;

	if (meter.done != 0) {
		meter.mean += static_cast<int32_t>(used - meter.mean) >> MEAN_SHIFT;
		if (used > meter.longest)
			meter.longest = used;
		if (used > BLOCK_CYCLES && meter.late < MOST)
			meter.late++;
	}
	meter.begin = reg(DWT_CYCCNT);
}

void load_mark()
{
	meter.done = reg(DWT_CYCCNT) | 1;
}

void load_print()
{
	debug_printf("%u %u %u\n", static_cast<unsigned>(meter.mean / PERCENT), static_cast<unsigned>(meter.longest / PERCENT),
		     static_cast<unsigned>(meter.late));
	meter.longest = 0;
	meter.late = 0;
	meter.done = 0;		/* not the block in which this was asked */
}
