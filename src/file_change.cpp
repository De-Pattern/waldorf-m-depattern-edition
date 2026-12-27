/* Bytes of a file in the internal flash, changed where they lie. littlefs writes a file anew from the block that changes to
   its end: a sound at the start of its bank took 4.7 s, one at the end 1.2 s, and the M played no note meanwhile.

   Here the bytes go into a journal, in 3 ms. From then on they are safe, and reads of the file find them. The main loop does
   the rest, a page in a round. It writes the blocks that change, two at a time, with their new contents to a place of their
   own. A record says which blocks they are. Then it erases the blocks and fills them. When the power fails on the way, the
   main loop goes on after the next start. */
#include <stdio.h>
#include <string.h>
#include "feature.h"
#include "file_change.h"
#include "file_place.h"
#include "flash_chip.h"
#include "hash_word.h"
#include "host_constants.h"
#include "host_data.h"
#include "platform.h"
#include "sound_load.h"

enum {
	BLOCK = 4096,
	PAGE = 256,
	PAGES = BLOCK / PAGE,
	PAGE_WORDS = PAGE / sizeof(uint32_t),
	PIECES = 2,			/* the blocks that a sound lies in at most */
	TRIES = 5,
	/* The files, a block each. */
	RECORDS = 0,
	COPIES = 1,
	JOURNAL = COPIES + PIECES,
	JOURNAL_BLOCKS = 2,
	FILES = JOURNAL + JOURNAL_BLOCKS,
	/* An entry of the journal: four pages for the bytes and one for its numbers. */
	ENTRY_BYTES = 4 * PAGE,
	ENTRY_PAGES = ENTRY_BYTES / PAGE + 1,
	BLOCK_ENTRIES = PAGES / ENTRY_PAGES,
	ENTRIES = JOURNAL_BLOCKS * BLOCK_ENTRIES,
	/* The steps of a change. For each piece the erase, then its pages; each finds the page before it as it should be. */
	STEP_NONE = 0,
	STEP_COPY = 1,
	PIECE_STEPS = PAGES + 2,
	STEP_RECORD = STEP_COPY + PIECES * PIECE_STEPS,
	STEP_RECORDED,
	STEP_FILL,			/* from here on the copies have what the file has */
	STEP_DONE = STEP_FILL + PIECES * PIECE_STEPS,
};
static const uint32_t NO_BLOCK = 0xffffffff;	/* as erased */

/* The numbers of an entry. It waits as long as the sum is right; zeros take its place when a record has it. */
struct Entry {
	uint32_t block[PIECES];		/* the second may be NO_BLOCK */
	uint16_t at[PIECES], size[PIECES];
	uint32_t number;		/* entries go into the files in this order */
	uint32_t unused[2];
	uint32_t sum;			/* of the bytes and the numbers above */
};
/* A record: the blocks that change. It holds as long as the sum is right, until the blocks are filled. */
struct Change {
	uint32_t block[PIECES];
	uint32_t copy[PIECES];		/* their new contents */
	uint32_t unused[3];
	uint32_t sum;			/* of the contents and the numbers above */
};
enum { CHANGES = BLOCK / sizeof(Change), SUMMED_WORDS = sizeof(Change) / sizeof(uint32_t) - 1 };
static_assert(sizeof(Entry) == sizeof(Change), "both have the sum at the end");

FEATURE_RAM static struct {
	uint32_t home[FILES];		/* the block of each file; it stays the same */
	Change now;
	uint32_t sum;			/* of the copies so far */
	uint32_t number;		/* of the next entry */
	Entry entries[ENTRIES];		/* size[0] is 0 for one that does not wait */
	uint8_t next;			/* the place of the next entry */
	uint8_t covered;		/* the entries that this change puts into the files, from the oldest on */
	uint8_t next_record;
	uint8_t step, tries;
	bool ready;			/* the files are there */
	bool active;			/* something is left to do */
	bool making;			/* a step has littlefs write */
	bool clean[FILES];		/* erased; of the records: there is room for one */
} change;

static uint32_t address(uint32_t block, uint32_t at)
{
	return block * BLOCK + at;
}

static bool same(const void *a, const void *b, uint32_t size)
{
	const uint8_t *p = static_cast<const uint8_t *>(a), *q = static_cast<const uint8_t *>(b);

	while (size != 0 && *p == *q)
		p++, q++, size--;
	return size == 0;
}

static uint32_t sum_add(uint32_t sum, const void *bytes, unsigned words)
{
	const uint32_t *p = static_cast<const uint32_t *>(bytes);

	while (words-- != 0)
		sum = hash_word(sum, *p++);
	return sum;
}

static bool write_checked(uint32_t to, const void *bytes, uint32_t size)
{
	uint32_t there[PAGE_WORDS];

	flash_program(to, bytes, size);
	flash_read(to, there, size);
	return same(bytes, there, size);
}

/* An entry or a record is over. No bit of its sum is left: one that the power fails in erasing does not come back. */
static void clear(uint32_t at)
{
	static const Change zeros = {};

	flash_program(at, &zeros, sizeof zeros);
}

/* ---- the files ---- */

static bool file_ready(int i, bool make)
{
	static const char names[FILES][8] = {"changes", "change0", "change1", "change2", "change3"};
	uint32_t blank[PAGE_WORDS];
	File file;

	File_ctor(&file);
	bool ok = file.open(names[i], make ? LFS_O_RDWR | LFS_O_CREAT : LFS_O_RDONLY) == 0;

	if (ok) {
		memset(blank, 0xff, sizeof blank);
		for (int page = 0; make && page < PAGES; page++)
			file.write(blank, PAGE);
		ok = file.close() == 0 && file.file.ctz.size == BLOCK && !(file.file.flags & LFS_F_INLINE);
	}
	if (ok)
		change.home[i] = file.file.ctz.head;
	File_dtor(&file);
	return ok;
}

/* On a block that takes what is written: littlefs looks at it. */
static bool file_make(int i)
{
	change.making = true;
	const bool ok = file_ready(i, true);

	change.making = false;
	change.clean[i] = ok;
	if (i == RECORDS)
		change.next_record = ok ? 0 : CHANGES;
	return ok;
}

/* ---- the journal ---- */

static uint32_t entry_address(unsigned i)
{
	return address(change.home[JOURNAL + i / BLOCK_ENTRIES], i % BLOCK_ENTRIES * ENTRY_PAGES * PAGE);
}

/* The next entry that waits, from the oldest on: i counts the places from there. Null: no more. */
static Entry *entry_waiting(unsigned &i)
{
	while (i < ENTRIES) {
		Entry *entry = &change.entries[(change.next + i++) % ENTRIES];

		if (entry->size[0] != 0)
			return entry;
	}
	return nullptr;
}

static bool entries_wait()
{
	unsigned i = 0;

	return entry_waiting(i) != nullptr;
}

static void entry_over(Entry *entry)
{
	clear(entry_address(entry - change.entries) + ENTRY_BYTES);
	entry->size[0] = 0;
}

/* The place of the next entry is the first one in a block with old entries. */
static bool journal_used()
{
	return change.next % BLOCK_ENTRIES == 0 && !change.clean[JOURNAL + change.next / BLOCK_ENTRIES];
}

/* Or in a block that is still being erased. */
static bool journal_full()
{
	return journal_used() || flash_erases(address(change.home[JOURNAL + change.next / BLOCK_ENTRIES], 0));
}

/* ---- reading ---- */

/* The bytes of a block as they will be with the first `entries` that wait. */
static void contents_read(uint32_t block, uint32_t at, void *bytes, uint32_t size, unsigned entries)
{
	uint8_t *to = static_cast<uint8_t *>(bytes);
	uint32_t from = block;
	unsigned i = 0;

	for (int piece = 0; piece < PIECES; piece++)
		if (change.step >= STEP_FILL && change.now.block[piece] == block)
			from = change.now.copy[piece];
	flash_read(address(from, at), bytes, size);
	while (entries-- != 0) {
		const Entry *entry = entry_waiting(i);

		if (entry == nullptr)
			return;
		uint32_t source = entry_address(entry - change.entries);

		for (int piece = 0; piece < PIECES; source += entry->size[piece++]) {
			const uint32_t first = entry->at[piece], last = first + entry->size[piece];
			const uint32_t begin = first > at ? first : at, end = last < at + size ? last : at + size;

			if (entry->block[piece] == block && begin < end)
				flash_read(source + begin - first, to + begin - at, end - begin);
		}
	}
}

/* ---- the steps ---- */

static void erase(int file)
{
	flash_erase(address(change.home[file], 0));
	change.clean[file] = true;
	if (file == RECORDS)
		change.next_record = 0;
	/* An entry that comes now does not wait for the erase. */
	if (file == JOURNAL + change.next / BLOCK_ENTRIES && change.next % BLOCK_ENTRIES != 0)
		change.next = (change.next / BLOCK_ENTRIES + 1) * BLOCK_ENTRIES % ENTRIES;
}

/* Puts the blocks of an entry with those of the change. False: they are more than two. */
static bool blocks_join(const Entry &entry)
{
	uint32_t blocks[PIECES];

	memcpy(blocks, change.now.block, sizeof blocks);
	for (uint32_t block : entry.block) {
		int i = 0;

		while (i < PIECES && block != NO_BLOCK && blocks[i] != block && blocks[i] != NO_BLOCK)
			i++;
		if (i == PIECES)
			return false;
		if (block != NO_BLOCK)
			blocks[i] = block;
	}
	memcpy(change.now.block, blocks, sizeof blocks);
	return true;
}

/* As many entries as two blocks hold. */
static void change_begin()
{
	Change &now = change.now;
	unsigned i = 0;

	memset(now.block, 0xff, sizeof now.block);
	memcpy(now.copy, &change.home[COPIES], sizeof now.copy);
	change.covered = 0;
	while (const Entry *entry = entry_waiting(i)) {
		if (!blocks_join(*entry))
			break;
		change.covered++;
	}
	change.sum = HASH_START;
	change.step = STEP_COPY;
}

static void entries_over()
{
	unsigned i = 0;

	while (change.covered != 0) {
		entry_over(entry_waiting(i));
		change.covered--;
	}
}

/* Between two changes. */
static void next_begin()
{
	const int current = change.next / BLOCK_ENTRIES;
	bool waits = false;

	for (int i = 0; i < BLOCK_ENTRIES; i++)
		waits |= change.entries[current * BLOCK_ENTRIES + i].size[0] != 0;
	if (journal_used() && !waits) {
		erase(JOURNAL + current);
	} else if (entries_wait()) {
		change.tries = 0;
		change_begin();
	} else {
		/* The records last: one that the power fails in erasing finds no copies. */
		const int order[FILES] = {COPIES, COPIES + 1, JOURNAL + 1 - current, JOURNAL + current, RECORDS};

		for (int file : order)
			if (!change.clean[file]) {
				erase(file);
				return;
			}
		change.active = false;
	}
}

/* What was written is not there. Another block may take it. */
static void write_again(int file)
{
	if (++change.tries < TRIES) {
		file_make(file);
		change_begin();
	} else {
		entries_over();
		change.step = STEP_NONE;
	}
}

/* A block of a file does not take what is written any more. A byte written by littlefs, and the file has other blocks from
   there on; it reads the old ones, and for this one the copy. */
static void block_leave(uint32_t block)
{
	char path[sizeof str_multisbank];

	change.making = true;
	for (int i = 0; i < k::BANK_COUNT + 2; i++) {
		const char *format = i < k::BANK_COUNT ? fmt_sbank_04i : i == k::BANK_COUNT ? str_multisbank : str_globalsset;
		File file;

		snprintf(path, sizeof path, format, i);
		File_ctor(&file);
		if (file.open(path, LFS_O_RDWR) == 0) {
			const uint32_t end = file.file.flags & LFS_F_INLINE ? 0 : file.file.ctz.size;
			uint8_t byte;
			bool found = false;

			for (uint32_t at = 0; !found && at < end; at += BLOCK / 2) {
				if (file.seek_set(at) < 0 || file.read(&byte, 1) != 1)
					break;
				found = file.file.block == block;
				if (found && file.seek_set(at) >= 0)
					file.write(&byte, 1);
			}
			file.close();
		}
		File_dtor(&file);
	}
	change.making = false;
}

/* The copies and then the blocks, a page or an erase at a time. */
static void page_step(bool copies)
{
	Change &now = change.now;
	const int step = change.step - (copies ? STEP_COPY : STEP_FILL), piece = step / PIECE_STEPS, page = step % PIECE_STEPS - 1;
	const uint32_t block = now.block[piece], to = copies ? now.copy[piece] : block;
	const unsigned entries = copies ? change.covered : 0;
	uint32_t words[PAGE_WORDS], there[PAGE_WORDS];

	if (block == NO_BLOCK) {
		change.step = copies ? STEP_RECORD : STEP_DONE;
		return;
	}
	change.step++;
	if (page < 0) {
		if (!copies)
			flash_erase(address(to, 0));
		else if (!change.clean[COPIES + piece])
			erase(COPIES + piece);
		return;
	}
	if (copies)
		change.clean[COPIES + piece] = false;
	if (page > 0) {
		contents_read(block, (page - 1) * PAGE, words, PAGE, entries);
		flash_read(address(to, (page - 1) * PAGE), there, PAGE);
		if (copies)
			change.sum = sum_add(change.sum, words, PAGE_WORDS);
		if (!same(words, there, PAGE)) {
			if (copies) {
				write_again(COPIES + piece);
			} else if (++change.tries < TRIES) {
				change.step = STEP_FILL + piece * PIECE_STEPS;
			} else {
				block_leave(block);
				change.tries = 0;
				change.step = STEP_FILL + (piece + 1) * PIECE_STEPS;
			}
			return;
		}
	}
	if (page < PAGES) {
		contents_read(block, page * PAGE, words, PAGE, entries);
		flash_program(address(to, page * PAGE), words, PAGE);
	}
}

static uint32_t record_address()
{
	return address(change.home[RECORDS], change.next_record * sizeof(Change));
}

/* From the record on the change happens, whatever happens to the power. */
static void record_step()
{
	Change &now = change.now;

	if (change.next_record == CHANGES) {
		erase(RECORDS);
		return;
	}
	now.sum = sum_add(change.sum, &now, SUMMED_WORDS);
	if (write_checked(record_address(), &now, sizeof now))
		change.step = STEP_RECORDED;
	else
		write_again(RECORDS);
}

static void step_do()
{
	const int step = change.step;

	if (step == STEP_NONE) {
		next_begin();
	} else if (step < STEP_RECORD) {
		page_step(true);
	} else if (step == STEP_RECORD) {
		record_step();
	} else if (step == STEP_RECORDED) {
		entries_over();
		change.tries = 0;
		change.step = STEP_FILL;
	} else if (step < STEP_DONE) {
		page_step(false);
	} else {
		clear(record_address());
		change.next_record++;
		change.clean[RECORDS] = change.next_record != CHANGES;
		change.step = STEP_NONE;
	}
}

void file_change_step()
{
	flash_erase_resume();
	if (change.active && !flash_busy())
		step_do();
}

void file_changes_finish()
{
	while (!change.making && (change.step != STEP_NONE || entries_wait()))
		step_do();
}

void file_use(const File *file)
{
	if ((file->file.flags & LFS_O_RDWR) != LFS_O_RDONLY)
		file_changes_finish();
}

/* ---- a change ---- */

/* The blocks and places of the bytes. False: the file is in the directory itself, or ends before them. */
static bool entry_place(const char *path, uint32_t at, uint32_t size, Entry &entry)
{
	File file;

	File_ctor(&file);
	bool ok = file.open(path, LFS_O_RDONLY) == 0;

	if (ok) {
		ok = !(file.file.flags & LFS_F_INLINE) && at + size <= file.file.ctz.size && size <= ENTRY_BYTES;
		for (int piece = 0; piece < PIECES; piece++) {
			uint8_t byte;

			entry.block[piece] = NO_BLOCK;
			if (!ok || size == 0)
				continue;
			ok = file.seek_set(at) >= 0 && file.read(&byte, 1) == 1;
			entry.block[piece] = file.file.block;
			entry.at[piece] = file.file.off - 1;
			entry.size[piece] = size < static_cast<uint32_t>(BLOCK - entry.at[piece]) ? size : BLOCK - entry.at[piece];
			at += entry.size[piece];
			size -= entry.size[piece];
		}
		file.close();
	}
	File_dtor(&file);
	return ok && size == 0;
}

/* The bytes, each page looked at, then the numbers. */
static bool entry_write(Entry &entry, const uint8_t *bytes, uint32_t size)
{
	const unsigned i = change.next;
	const uint32_t to = entry_address(i), numbers = to + ENTRY_BYTES;
	uint32_t words[PAGE_WORDS];
	bool ok = true;

	change.clean[JOURNAL + i / BLOCK_ENTRIES] = false;
	change.next = (i + 1) % ENTRIES;
	entry.number = change.number++;
	entry.sum = HASH_START;
	for (uint32_t at = 0; at < size; at += PAGE)
		flash_program(to + at, bytes + at, size - at < PAGE ? size - at : PAGE);
	for (uint32_t at = 0; at < size; at += PAGE) {
		flash_read(to + at, words, PAGE);
		ok = ok && same(words, bytes + at, size - at < PAGE ? size - at : PAGE);
		entry.sum = sum_add(entry.sum, words, PAGE_WORDS);
	}
	entry.sum = sum_add(entry.sum, &entry, SUMMED_WORDS);
	if (!ok || !write_checked(numbers, &entry, sizeof entry)) {
		clear(numbers);
		return false;
	}
	change.entries[i] = entry;
	change.active = true;
	return true;
}

bool file_change_waits()
{
	return change.ready && journal_full();
}

bool file_change(const char *path, uint32_t at, const void *bytes, uint32_t size)
{
	for (int tries = 0; change.ready && tries < TRIES; tries++) {
		Entry entry = {};

		while (journal_full()) {
			flash_erase_resume();
			if (flash_busy())
				vTaskDelay(1);
			else
				step_do();
		}
		/* Only now: a step may have moved the file. */
		if (!entry_place(path, at, size, entry))
			return false;
		if (entry_write(entry, static_cast<const uint8_t *>(bytes), size)) {
			lfs_main.lfs.rcache.block = NO_BLOCK;
			return true;
		}
	}
	return false;
}

bool file_rewrite(const char *path, uint32_t at, const void *bytes, uint32_t size)
{
	File file;

	File_ctor(&file);
	bool ok = file.open(path, LFS_O_RDWR) == 0 && file.seek_set(at) >= 0 && file.write(bytes, size) >= 0 && file.close() >= 0;

	File_dtor(&file);
	return ok;
}

/* ---- the start ---- */

static bool blank(uint32_t block)
{
	uint32_t words[PAGE_WORDS], all = NO_BLOCK;

	for (int page = 0; page < PAGES; page++) {
		flash_read(address(block, page * PAGE), words, PAGE);
		for (uint32_t word : words)
			all &= word;
	}
	return all == NO_BLOCK;
}

/* The last change, when the power failed on the way. */
static void record_find()
{
	Change &now = change.now;
	uint32_t words[PAGE_WORDS], sum = HASH_START;

	for (change.next_record = 0; change.next_record < CHANGES; change.next_record++) {
		flash_read(record_address(), words, sizeof now);
		if (words[0] == NO_BLOCK)
			break;
		memcpy(&now, words, sizeof now);
	}
	change.clean[RECORDS] = change.next_record != CHANGES;
	if (change.next_record == 0 || now.block[0] == 0)
		return;
	for (int i = 0; i < PIECES * PAGES; i++)
		if (now.block[i / PAGES] != NO_BLOCK) {
			flash_read(address(now.copy[i / PAGES], i % PAGES * PAGE), words, PAGE);
			sum = sum_add(sum, words, PAGE_WORDS);
		}
	if (sum_add(sum, &now, SUMMED_WORDS) == now.sum) {
		change.next_record--;
		change.step = STEP_FILL;
	}
}

static bool entry_read(unsigned i, Entry &entry)
{
	const uint32_t from = entry_address(i);
	uint32_t words[PAGE_WORDS], sum = HASH_START;

	flash_read(from + ENTRY_BYTES, &entry, sizeof entry);
	const uint32_t size = entry.size[0] + entry.size[1];

	if (entry.size[0] == 0 || size > ENTRY_BYTES)
		return false;
	for (uint32_t at = 0; at < size; at += PAGE) {
		flash_read(from + at, words, PAGE);
		sum = sum_add(sum, words, PAGE_WORDS);
	}
	return sum_add(sum, &entry, SUMMED_WORDS) == entry.sum;
}

static void entries_find()
{
	for (unsigned i = 0; i < ENTRIES; i++) {
		Entry entry;

		if (!entry_read(i, entry))
			continue;
		change.entries[i] = entry;
		if (entry.number >= change.number) {
			change.number = entry.number + 1;
			/* After the newest one, in the other block. */
			change.next = (i / BLOCK_ENTRIES + 1) * BLOCK_ENTRIES % ENTRIES;
		}
	}
}

void file_change_forget()
{
	memset(&change, 0, sizeof change);
}

void file_change_resume()
{
	for (int i = 0; i < FILES; i++) {
		if (file_ready(i, false))
			change.clean[i] = i != RECORDS && blank(change.home[i]);
		else if (!file_make(i))
			return;
	}
	record_find();
	entries_find();
	change.ready = change.active = true;
}

/* ---- littlefs ---- */

int lfs_qspi_read(const lfs_config *, lfs_block_t block, lfs_off_t at, void *bytes, lfs_size_t size)
{
	sound_load_poll();
	contents_read(block, at, bytes, size, ENTRIES);
	return 0;
}

int lfs_qspi_prog(const lfs_config *, lfs_block_t block, lfs_off_t at, const void *bytes, lfs_size_t size)
{
	file_places_forget();
	flash_program(address(block, at), bytes, size);
	return 0;
}

int lfs_qspi_erase(const lfs_config *, lfs_block_t block)
{
	flash_erase(address(block, 0));
	return 0;
}
