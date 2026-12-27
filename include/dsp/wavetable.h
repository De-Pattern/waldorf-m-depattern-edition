/* What src/ uses of firmware 1.11. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "filter.h"

// Wavetable formats of a directory entry.
enum {
	WT_FORMAT_S8X64 = 2,
	WT_FORMAT_U8X128 = 3,
	WT_FORMAT_U16X128 = 6,
};

// Factory slots; a higher slot is a user wave bank.
static const int WT_FACTORY_SLOTS = 32;

static const int WT_BANK_WAVE1 = 1;

static const int WT_WAVES = 64;

struct WtDirectoryEntry {
	uint32_t format;
	const void *table;
};

extern const WtDirectoryEntry wt_directory_modern[];
extern uint8_t dsp_wave_expand_buf[64 * 64];

// 32768 bytes each: 64 waves x 256 s16.
extern int16_t wt_user_ram_a[64][256];

extern int16_t wt_user_ram_b[64][256];

// Work arrays of the builder of 1.11. The effects have their delay lines there (effects.cpp).
extern int16_t wt_load_buf[];

extern float wt_work_im[1024];

// One wave of the builder of 1.11, and 3.5 KiB behind it that nothing uses. The blocks from the host arrive here
// (host_link.cpp).
extern float wt_scratch_in[128];

const int8_t *wavetable_expand(int slot) LABEL(wavetable_expand);

// Starts to build a wavetable of the Modern engine (wave_build.cpp).
void wavetable_build_mips(int mode, int slot, int first_wave, int16_t *dst, int bank) LABEL(wavetable_build_mips);
