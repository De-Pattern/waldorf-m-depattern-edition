/* Where the files last read lie in the flash. To open a file littlefs reads the directory from its start and checks its
   sums a byte at a time: 4 ms for a block of it, and each sound, name and wavetable is an open. To read a file it takes the
   last block and the size alone, and both stay until something is written to the flash. */
#include <string.h>
#include "dsp_files.h"
#include "feature.h"
#include "file_change.h"
#include "file_place.h"

enum {
	PLACES = 16,
	NAME_BYTES = 12,	/* the longest is multisbank */
};
static const lfs_block_t NO_BLOCK = 0xffffffff;

struct FilePlace {
	char name[NAME_BYTES];
	lfs_file_t::lfs_ctz blocks;	/* the last one, and the size */
};

FEATURE_RAM uint32_t file_writes;
FEATURE_RAM static FilePlace places[PLACES];
FEATURE_RAM static unsigned oldest;
/* The last file to open, when it is one to read and its place is not known. */
FEATURE_RAM static struct {
	const File *file;
	char name[NAME_BYTES];
} opening;

int file_open_known(File *file, const char *path, int flags)
{
	if (flags != LFS_O_RDONLY) {
		file_changes_finish();
		files_finish();
	}
	opening.file = nullptr;
	strncpy(opening.name, path, NAME_BYTES);
	if (flags != LFS_O_RDONLY || opening.name[NAME_BYTES - 1] != 0)
		return 0;
	for (const FilePlace &known : places)
		if (strcmp(known.name, opening.name) == 0) {
			lfs_file_t &f = file->file;

			f = lfs_file_t();
			f.ctz = known.blocks;
			f.flags = flags | LFS_F_OPENED;
			f.cache.block = NO_BLOCK;
			f.cache.buffer = static_cast<uint8_t *>(file->config.buffer);
			f.cfg = &file->config;
			return 1;
		}
	opening.file = file;
	return 0;
}

/* A file of less than 256 bytes is in the directory itself. */
void file_place_note(const File *file)
{
	file_use(file);
	if (file != opening.file || (file->file.flags & (LFS_F_OPENED | LFS_F_INLINE)) != LFS_F_OPENED)
		return;
	opening.file = nullptr;
	memcpy(places[oldest].name, opening.name, NAME_BYTES);
	places[oldest].blocks = file->file.ctz;
	oldest = (oldest + 1) % PLACES;
}

void file_places_forget()
{
	file_writes++;
	opening.file = nullptr;
	memset(places, 0, sizeof places);
}
