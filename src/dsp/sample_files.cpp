/* What the RAM has of the user wavetables and Transitions. A note starts with the first blocks, and the others come while it
   plays: a voice takes the nearest wave that is there, and samples of a Transition that are still to come are silent. */
#include "sample_files.h"
#include "../dsp_block.h"
#include "host_link.h"
#include "ram.h"
#include "wave_build.h"
#include "wavetable.h"

enum {
	OSCS = 2,
	PARTS = 4,
	WAVETABLE_ALL = (1 << WAVETABLE_BLOCKS) - 1,
	WAVES_OF_BLOCK = WT_WAVES / WAVETABLE_BLOCKS,
	CLASSIC_SAMPLES = 128,		/* of a wave: every second one */
	CLASSIC_BLOCK = WAVES_OF_BLOCK * CLASSIC_SAMPLES,
	OUTDATED = 0x8000,		/* in a number: a file has been written since. The flash has 4096 places. */
};
static constexpr uint32_t TRANSITION_ALL = ~0u;
static_assert(CLASSIC_BLOCK * 2 * sizeof(int16_t) == BLOCK_BYTES);

struct SampleFile {
	uint32_t there;		/* a bit for each block */
	uint16_t number;	/* 0: none, or it is about to change */
	bool lost;		/* a Transition whose place has gone to the Modern engine: it takes no more blocks */
};
FEATURE_RAM static volatile SampleFile files[FILE_TARGETS];
/* FRAME_FILE for each place: those that have arrived, and those that have had their turn. */
FEATURE_RAM static volatile uint8_t arrived[FILE_TARGETS], done[FILE_TARGETS];
FEATURE_RAM static volatile uint8_t coming;	/* 1 + the block on the link; 0: none that counts */

/* A user wavetable of a part in the Classic engine, while waves of it are still to come. */
struct ClassicTable {
	uint16_t number;	/* 0: all are there */
	uint16_t there;
};
FEATURE_RAM static ClassicTable classic[OSCS][PARTS];

static uint32_t *address(unsigned target, unsigned block)
{
	uint8_t *start = target == FILE_WAVETABLE1 ? reinterpret_cast<uint8_t *>(wt_user_ram_b) :
		target == FILE_WAVETABLE2 ? reinterpret_cast<uint8_t *>(wt_user_ram_a) :
		capture_buf + (target - FILE_TRANSITION) * FILE_BLOCKS * BLOCK_BYTES;

	return reinterpret_cast<uint32_t *>(start + block * BLOCK_BYTES);
}

static uint32_t all_blocks(unsigned target)
{
	return target < FILE_TRANSITION ? static_cast<uint32_t>(WAVETABLE_ALL) : TRANSITION_ALL;
}

/* The interrupt of the link sets bits in the same word. */
static void blocks_lost(unsigned target, uint32_t blocks)
{
	__asm__ volatile("cpsid i");
	files[target].there = files[target].there & ~blocks;
	__asm__ volatile("cpsie i");
}

/* The block on the link was for that place, which gets something else now. */
static void coming_drop(unsigned target)
{
	if (coming == 0 || (coming - 1u) / FILE_BLOCKS != target)
		return;
	host_block_drop();
	coming = 0;
}

/* ---- the interrupt ---- */

void sample_file_arrives(unsigned what)
{
	const unsigned target = what & FILE_TARGET_MASK;

	if (target < FILE_TARGETS)
		arrived[target] = arrived[target] + 1;
}

uint8_t sample_block(uint8_t what, uint16_t number, uint32_t **to)
{
	const unsigned target = what / FILE_BLOCKS, block = what % FILE_BLOCKS;

	if (target >= FILE_TARGETS || arrived[target] != done[target] || files[target].number != number || (test_mode == 1 && target >= FILE_TRANSITION))
		return BLOCK_LATER;
	volatile SampleFile &file = files[target];

	if (file.lost || file.there == all_blocks(target))
		return FILE_HAVE;
	if (file.there >> block & 1)
		return BLOCK_HAVE;
	*to = address(target, block);
	if (target < FILE_TRANSITION) {
		const volatile SampleFile &other = files[FILE_WAVETABLE1 + FILE_WAVETABLE2 - target];

		if (other.number == number && (other.there >> block & 1)) {
			words_copy(*to, address(FILE_WAVETABLE1 + FILE_WAVETABLE2 - target, block), BLOCK_BYTES);
			file.there = file.there | 1u << block;
			return BLOCK_HAVE;
		}
	}
	coming = what + 1;
	return BLOCK_READY;
}

bool sample_block_done(uint8_t what, uint16_t number)
{
	volatile SampleFile &file = files[what / FILE_BLOCKS];

	if (coming != what + 1 || file.number != number)
		return false;
	coming = 0;
	file.there = file.there | 1u << what % FILE_BLOCKS;
	return true;
}

/* ---- the main loop ---- */

static void words_clear(uint32_t *to, unsigned bytes)
{
	for (const uint32_t *end = to + bytes / sizeof *to; to != end; to += 4)
		to[0] = to[1] = to[2] = to[3] = 0;
}

bool sample_file_waits(unsigned what, uint16_t number)
{
	const unsigned target = what & FILE_TARGET_MASK;

	return test_mode == 1 || (target < FILE_TRANSITION && files[target].number != number &&
		wave_build_reads(target, what >> FILE_PART_SHIFT & FILE_PART_MASK));
}

void sample_file(unsigned what, uint16_t number)
{
	const unsigned target = what & FILE_TARGET_MASK;
	volatile SampleFile &file = files[target];

	if (target >= FILE_TARGETS)
		return;
	/* The Classic engine has not converted the last blocks of the file before this one. */
	sample_files_run();
	if (what & FILE_CHANGED) {
		for (volatile SampleFile &each : files)
			if (each.number != 0)
				each.number = each.number | OUTDATED;
		wavetables_outdated(OUTDATED);
		for (auto &tables : classic)
			for (ClassicTable &table : tables)
				if (table.number != 0)
					table.number |= OUTDATED;
	}
	const bool same = file.number == number && !file.lost;

	if (same && (target < FILE_TRANSITION || file.there == TRANSITION_ALL)) {
		done[target] = done[target] + 1;
		return;
	}
	file.number = 0;
	coming_drop(target);
	if (!same)
		file.there = 0;
	if (target >= FILE_TRANSITION) {
		wave_pairs_take(target - FILE_TRANSITION);
		for (unsigned block = 0; block < FILE_BLOCKS; block++)
			if (!(file.there >> block & 1))
				words_clear(address(target, block), BLOCK_BYTES);
	}
	file.lost = false;
	/* From now on the interrupt lets blocks in. */
	__asm__ volatile("" ::: "memory");
	file.number = number;
	done[target] = done[target] + 1;
}

uint16_t wavetable_contents(unsigned osc)
{
	return files[osc].number;
}

uint32_t wavetable_pairs(unsigned osc, uint16_t contents)
{
	if (files[osc].number != contents)
		return 0;
	/* A block has two pairs: each bit goes to the place of two, and is there twice then. */
	uint32_t bits = files[osc].there;

	bits = (bits | bits << 8) & 0x00FF00FF;
	bits = (bits | bits << 4) & 0x0F0F0F0F;
	bits = (bits | bits << 2) & 0x33333333;
	bits = (bits | bits << 1) & 0x55555555;
	return bits | bits << 1;
}

void transition_pair_lost(unsigned slot, unsigned pair)
{
	blocks_lost(FILE_TRANSITION + slot, 3u << 2 * pair);
}

void transition_lost(unsigned slot)
{
	const unsigned target = FILE_TRANSITION + slot;

	files[target].lost = true;
	coming_drop(target);
}

void transitions_lost()
{
	for (unsigned target = FILE_TRANSITION; target < FILE_TARGETS; target++) {
		coming_drop(target);
		blocks_lost(target, TRANSITION_ALL);
	}
}

void transition_copy(unsigned from, unsigned to)
{
	volatile SampleFile &source = files[FILE_TRANSITION + from], &copy = files[FILE_TRANSITION + to];

	wave_pairs_take(to);
	copy.number = 0;
	words_copy(address(FILE_TRANSITION + to, 0), address(FILE_TRANSITION + from, 0), FILE_BLOCKS * BLOCK_BYTES);
	copy.there = source.there;
	copy.lost = source.lost;
	copy.number = source.number;
}

/* ---- the Classic engine ---- */

static int8_t *classic_waves(unsigned osc, unsigned part)
{
	return reinterpret_cast<int8_t *>(osc == 0 ? part_wave_buf_osc1[part] : part_wave_buf_osc2[part]);
}

static void classic_convert(unsigned osc, unsigned part, uint32_t blocks)
{
	ClassicTable &table = classic[osc][part];

	table.there |= blocks;
	for (; blocks != 0; blocks &= blocks - 1) {
		const unsigned block = __builtin_ctz(blocks);
		const int16_t *from = reinterpret_cast<const int16_t *>(address(osc, block));
		int8_t *to = classic_waves(osc, part) + block * CLASSIC_BLOCK;

		for (unsigned i = 0; i < CLASSIC_BLOCK; i++)
			to[i] = static_cast<int8_t>(from[2 * i] >> 8);
	}
	if (table.there == WAVETABLE_ALL)
		table.number = 0;
}

bool classic_build(int mode, int slot, int8_t *to, int bank)
{
	const unsigned osc = bank != WT_BANK_WAVE1;
	unsigned part = 0;

	wave_expand_lost();
	while (part < PARTS - 1 && classic_waves(osc, part) != to)
		part++;
	if (mode == 0 || slot < WT_FACTORY_SLOTS) {
		classic[osc][part].number = 0;
		return false;
	}
	classic[osc][part] = {files[osc].number, 0};
	/* The host has sent none: 1.11 played what the RAM had. */
	classic_convert(osc, part, files[osc].number ? files[osc].there : static_cast<uint32_t>(WAVETABLE_ALL));
	return true;
}

void sample_files_run()
{
	for (unsigned osc = 0; osc < OSCS; osc++)
		for (unsigned part = 0; part < PARTS; part++) {
			const ClassicTable &table = classic[osc][part];

			if (table.number != 0 && table.number == files[osc].number && (files[osc].there & ~table.there))
				classic_convert(osc, part, files[osc].there & ~table.there);
		}
}

void classic_swap(unsigned a, unsigned b)
{
	for (auto &tables : classic) {
		const ClassicTable table = tables[a];

		tables[a] = tables[b];
		tables[b] = table;
	}
	int16_t *const waves1 = part_wave_buf_osc1[a], *const waves2 = part_wave_buf_osc2[a];

	part_wave_buf_osc1[a] = part_wave_buf_osc1[b];
	part_wave_buf_osc2[a] = part_wave_buf_osc2[b];
	part_wave_buf_osc1[b] = waves1;
	part_wave_buf_osc2[b] = waves2;
}

bool classic_wave(unsigned osc, unsigned part, int &wave)
{
	const ClassicTable &table = classic[osc][part];
	const int block = wave / WAVES_OF_BLOCK;

	if (table.number == 0 || (table.there >> block & 1))
		return true;
	if (table.there == 0)
		return false;
	const int near = nearest_bit(table.there, block);

	wave = near > block ? near * WAVES_OF_BLOCK : near * WAVES_OF_BLOCK + WAVES_OF_BLOCK - 1;
	return true;
}
