/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "label.h"
#include "lfs_defines.h"
#include "lfs.h"
#include "ff.h"
#include "diskio.h"
#include "regs.h"
static_assert(sizeof(lfs_t) == 120, "lfs_main + 120 is the lfs_config");

// The application's wrapper of one open littlefs file. It holds the object, the file and its
// configuration, whose buffer File_ctor allocates and File_dtor frees.
class File {
	public:
	int open(const char *path, int flags) LABEL(File_open);
	int close() LABEL(File_close);
	int seek_set(uint32_t position) LABEL(File_seek_set);
	int read(void *buffer, uint32_t size) LABEL(File_read);
	int write(const void *buffer, uint32_t size) LABEL(File_write);
	uint32_t other0[25];
};

File *File_ctor(File *file) LABEL(File_ctor);

void *File_dtor(void *file) LABEL(File_dtor);
