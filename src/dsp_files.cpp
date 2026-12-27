/* User wavetables and Transitions from the flash to the DSPs. A note waits for the block it begins with, a millisecond. The
   main loop sends the others, for a wavetable from the start wave outwards, for a Transition as it plays. The next piece of a
   block is read from the flash while the DMA sends the last one. A DSP that has a file from the last time takes none. */
#include "dsp_files.h"
#include <stdio.h>
#include <string.h>
#include "dsp_block.h"
#include "dsp_send.h"
#include "file_change.h"
#include "file_place.h"
#include "host_data.h"
#include "sound.h"
#include "sound_load.h"
#include "storage_files.h"
#include "voices.h"

enum {
	DSPS = 2,
	FLASH_BLOCK_BYTES = 4096,
	BLOCKS_OF_FILE = 17,	/* of a Transition: 64 KiB and the pointers */
	NO_FILE = 1,		/* in place of the first block; littlefs itself has this one */
	BLOCK_SAMPLES = BLOCK_BYTES / 2,
	WAVE_SAMPLES = 256,
	NOTE_SAMPLES = 512,	/* of a Transition, that a note has before the main loop comes round */
	WAIT_MS = 1000,		/* the wavetables of another part can come first, next to seven heavy voices */
	QUICK_ASKS = 20,	/* until the others get their time too */
	ASKS = 3,		/* an answer can get lost in a text that the DSP prints */
	WRONG_MAX = 8,
	TRANSITION_ON = 1,
	LOOP_FORWARD = 1,
	LOOP_BACKWARD = 2,
};
static const uint32_t NO_BLOCK = 0xffffffff;

struct Transfer {
	uint32_t head, size;	/* of the file, as its directory has them */
	uint32_t left[DSPS];	/* a bit for each block that the DSP may not have */
	uint32_t since;		/* the millisecond of FRAME_FILE */
	uint16_t number;	/* its first block in the flash; 0: no file yet */
	uint16_t start;		/* the sample that a note begins with */
	int8_t way;		/* 1 or -1: to the end or to the start; 0: outwards */
	uint8_t parts;		/* a bit for each part that plays it */
	uint8_t wrong;
};
FEATURE_RAM static Transfer transfers[FILE_TARGETS];
FEATURE_RAM static uint32_t announced;	/* file_writes at the last FRAME_FILE, plus 1 */

/* Counts of the link, to read in a memory dump. */
FEATURE_RAM static struct {
	uint32_t sent, wrong, lost;	/* blocks a DSP took; those it got wrong, and those it never took */
} block_count;

/* ---- the contents of a file, straight from the flash ----
   littlefs copies them out of a cache of 256 bytes, which takes longer than the link. Block n > 0 of a file begins with
   ctz(n) + 1 pointers, the first of them to block n - 1, and the directory points to the last block (SPEC.md of littlefs,
   "CTZ skip-lists"). */

/* The blocks of the file read last. */
FEATURE_RAM static struct {
	uint32_t head, size, writes;	/* writes: file_writes plus 1 */
	uint32_t blocks[BLOCKS_OF_FILE];
} chain;

static unsigned pointer_bytes(unsigned index)
{
	return index == 0 ? 0 : (__builtin_ctz(index) + 1) * sizeof(uint32_t);
}

static void block_read(uint32_t block, unsigned offset, void *to, uint32_t size)
{
	lfs_qspi_read(&lfs_main.config, block, offset, to, size);
}

static void chain_find(uint32_t head, uint32_t size)
{
	uint32_t block = head, left = size;
	unsigned index = 0;

	if (chain.head == head && chain.size == size && chain.writes == file_writes + 1)
		return;
	chain.head = head;
	chain.size = size;
	chain.writes = file_writes + 1;
	chain.blocks[0] = NO_FILE;
	if (size == 0)
		return;
	for (; left > FLASH_BLOCK_BYTES - pointer_bytes(index); index++)
		left -= FLASH_BLOCK_BYTES - pointer_bytes(index);
	for (;; index--) {
		if (index < BLOCKS_OF_FILE)
			chain.blocks[index] = block;
		if (index == 0)
			break;
		block_read(block, 0, &block, sizeof block);
	}
}

/* Silence where the file ends early. */
static void contents_read(uint32_t &at, uint8_t *to, uint32_t size)
{
	unsigned index = 0;
	uint32_t offset = at;

	while (offset >= FLASH_BLOCK_BYTES - pointer_bytes(index))
		offset -= FLASH_BLOCK_BYTES - pointer_bytes(index++);
	offset += pointer_bytes(index);
	while (size != 0) {
		uint32_t part = FLASH_BLOCK_BYTES - offset;

		if (at >= chain.size) {
			memset(to, 0, size);
			at += size;
			return;
		}
		if (part > size)
			part = size;
		if (part > chain.size - at)
			part = chain.size - at;
		block_read(chain.blocks[index], offset, to, part);
		to += part;
		at += part;
		size -= part;
		offset = pointer_bytes(++index);
	}
}

/* ---- a file ---- */

static uint32_t blocks_left(const Transfer &transfer)
{
	return transfer.left[0] | transfer.left[1];
}

static void give_up(Transfer &transfer, unsigned dsp)
{
	block_count.lost += __builtin_popcount(transfer.left[dsp]);
	transfer.left[dsp] = 0;
}

/* What a DSP says to a block. 0: nothing. */
static int block_offer(const Transfer &transfer, unsigned block, unsigned dsp)
{
	const DspFrame offer = {FRAME_BLOCK, static_cast<uint8_t>((&transfer - transfers) * FILE_BLOCKS + block),
		static_cast<uint8_t>(transfer.number), static_cast<uint8_t>(transfer.number >> 8)};
	int answer = 0;

	for (int asks = 0; answer == 0 && asks < ASKS; asks++)
		answer = dsp_ask(offer, dsp);
	return answer;
}

/* A block to the DSPs that need it. wait: until they can take it. False: none of them can now. */
static bool block_give(Transfer &transfer, unsigned block, bool wait)
{
	unsigned ready = 0;
	bool done = false, later;

	for (unsigned dsp = 0; dsp < DSPS; dsp++) {
		int answer = BLOCK_LATER;

		for (unsigned asks = 0; answer == BLOCK_LATER && (transfer.left[dsp] >> block & 1); asks++) {
			answer = block_offer(transfer, block, dsp);
			if (answer != BLOCK_LATER)
				break;
			if (Milliseconds::now() - transfer.since > WAIT_MS)
				answer = 0;
			else if (!wait)
				break;
			else if (asks >= QUICK_ASKS)
				vTaskDelay(1);
		}
		if (answer == BLOCK_READY)
			ready |= 1 << dsp;
		else if (answer == BLOCK_HAVE)
			transfer.left[dsp] &= ~(1u << block);
		else if (answer == FILE_HAVE)
			transfer.left[dsp] = 0;
		else if (answer == 0)
			give_up(transfer, dsp);
		done |= answer != BLOCK_LATER;
	}
	if (ready == 0)
		return done;
	chain_find(transfer.head, transfer.size);
	const uint16_t sum = dsps_block_send(ready, transfer.wrong != 0, contents_read, block * BLOCK_BYTES);
	const unsigned wrong = dsps_block_wrong(ready, sum, later);

	for (unsigned dsp = 0; dsp < DSPS; dsp++)
		if ((ready & ~wrong) >> dsp & 1) {
			transfer.left[dsp] &= ~(1u << block);
			block_count.sent++;
		}
	if (wrong != 0) {
		block_count.wrong++;
		if (++transfer.wrong == WRONG_MAX)
			for (unsigned dsp = 0; dsp < DSPS; dsp++)
				give_up(transfer, dsp);
	}
	return true;
}

static unsigned block_next(const Transfer &transfer)
{
	const uint32_t left = blocks_left(transfer);
	const int first = transfer.start / BLOCK_SAMPLES;

	for (int i = 0; i < FILE_BLOCKS; i++) {
		if (transfer.way != 0) {
			const int block = (first + i * transfer.way) & (FILE_BLOCKS - 1);

			if (left >> block & 1)
				return block;
		} else {
			if (first + i < FILE_BLOCKS && (left >> (first + i) & 1))
				return first + i;
			if (first >= i && (left >> (first - i) & 1))
				return first - i;
		}
	}
	return first;
}

static void transfer_finish(Transfer &transfer)
{
	while (blocks_left(transfer) != 0)
		block_give(transfer, block_next(transfer), true);
}

/* A part does not play that file any more. */
static void file_leave(unsigned target, const PartRecord &part)
{
	Transfer &transfer = transfers[target];

	transfer.parts &= ~(1 << part.index);
	if (transfer.parts == 0)
		transfer.left[0] = transfer.left[1] = 0;
}

/* A part is about to play the file. A user wavetable has one place in a DSP for all parts. */
static void file_choose(unsigned target, const PartRecord &part, const char *name, unsigned start, int way)
{
	Transfer &transfer = transfers[target];
	uint32_t head = NO_BLOCK, size = 0;
	const unsigned mine = 1 << part.index, all = target < FILE_TRANSITION ? WAVETABLE_BLOCKS : FILE_BLOCKS;
	uint8_t changed = 0;
	File file;

	File_ctor(&file);
	if (file.open(name, LFS_O_RDONLY) >= 0) {
		/* One of less than 256 bytes is in the directory. None of ours is, so it is silence. */
		if (!(file.file.flags & LFS_F_INLINE)) {
			head = file.file.ctz.head;
			size = file.file.ctz.size;
		}
		file.close();
	}
	File_dtor(&file);
	chain_find(head, size);

	const uint16_t number = chain.blocks[0];

	if (transfer.number != number) {
		if (transfer.parts & ~mine)
			transfer_finish(transfer);
		transfer.parts = 0;
	}
	/* A new file can lie where another one did, and has its number then. */
	if (announced != file_writes + 1)
		changed = FILE_CHANGED;
	announced = file_writes + 1;
	dsps_send(FRAME_FILE, target | part.index << FILE_PART_SHIFT | changed, number, number >> 8);
	transfer.head = head;
	transfer.size = size;
	transfer.since = Milliseconds::now();
	transfer.number = number;
	transfer.start = start;
	transfer.way = way;
	transfer.parts |= mine;
	transfer.wrong = 0;
	for (unsigned dsp = 0; dsp < system_dsp_count; dsp++)
		transfer.left[dsp] = NO_BLOCK >> (FILE_BLOCKS - all);
}

/* ---- the sound of a part ---- */

static void wavetable_choose(const PartRecord &part, unsigned target, int number, int start_wave)
{
	if (number < USER_WAVETABLE_FIRST || part.params[SP_MMWMODE] == ENGINE_MVA) {
		file_leave(target, part);
		return;
	}
	snprintf(fs_name_buf_wt, sizeof fs_name_buf_wt, fmt_wtslot_02i, number - USER_WAVETABLE_FIRST);
	file_choose(target, part, fs_name_buf_wt, start_wave * WAVE_SAMPLES, 0);
}

static void transition_choose(const PartRecord &part)
{
	const int16_t *params = part.params;
	const int loop = params[SP_TRANSITION_LOOP_TYPE], target = FILE_TRANSITION + part.index;

	if (params[SP_MMWMODE] != ENGINE_CLASSIC || params[SP_TRANSITION_ENABLE] != TRANSITION_ON) {
		file_leave(target, part);
		return;
	}
	snprintf(fs_name_buf_trans, sizeof fs_name_buf_trans, fmt_trans_02i, params[SP_TRANSITION_NUMBER]);
	file_choose(target, part, fs_name_buf_trans,
		loop == LOOP_FORWARD ? params[SP_TRANSITION_START_SAMPLE] : loop == LOOP_BACKWARD ? params[SP_TRANSITION_END_SAMPLE] : 0,
		loop == LOOP_BACKWARD ? -1 : 1);
}

void part_file_choose(const PartRecord &part, int param)
{
	if (!dsps_take_blocks())
		return;
	if (param == SP_WAVE1_WAVETABLE)
		wavetable_choose(part, FILE_WAVETABLE1, part.params[param], part.params[SP_WAVE1_STARTWAVE]);
	else if (param == SP_WAVE2_WAVETABLE)
		wavetable_choose(part, FILE_WAVETABLE2, part.params[param], part.params[SP_WAVE2_STARTWAVE]);
	else
		transition_choose(part);
}

void part_files_choose(const PartRecord &part)
{
	part_file_choose(part, SP_WAVE1_WAVETABLE);
	part_file_choose(part, SP_WAVE2_WAVETABLE);
	part_file_choose(part, SP_TRANSITION_NUMBER);
}

void part_files_first(const PartRecord &part)
{
	for (Transfer &transfer : transfers) {
		if (!(transfer.parts >> part.index & 1))
			continue;
		const int first = transfer.start / BLOCK_SAMPLES, next = (transfer.start + transfer.way * NOTE_SAMPLES) / BLOCK_SAMPLES;

		block_give(transfer, first, true);
		if (next != first)
			block_give(transfer, next & (FILE_BLOCKS - 1), true);
	}
}

bool files_step()
{
	Transfer *most = transfers;

	for (Transfer &transfer : transfers)
		if (__builtin_popcount(blocks_left(transfer)) > __builtin_popcount(blocks_left(*most)))
			most = &transfer;
	return blocks_left(*most) != 0 && block_give(*most, block_next(*most), false);
}

void files_finish()
{
	for (Transfer &transfer : transfers)
		transfer_finish(transfer);
}
