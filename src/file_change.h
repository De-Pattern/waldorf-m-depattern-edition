/* Bytes of a file in the internal flash, changed where they lie; and the flash as littlefs uses it. */
#pragma once
#include "storage.h"

/* Puts bytes over those the file has at that place. True: they are safe, whatever happens to the power, and whoever reads
   the file finds them. The next rounds of the main loop put them into the file. */
bool file_change(const char *path, uint32_t at, const void *bytes, uint32_t size);
/* The next one would wait: the steps of the last ones come first. */
bool file_change_waits();
/* As 1.11 did, in seconds: for a file of less than a page, and for a flash without room for the files of file_change. */
bool file_rewrite(const char *path, uint32_t at, const void *bytes, uint32_t size);
/* In each round of the main loop. */
void file_change_step();
/* All that is left of the changes. Before littlefs writes anything: it may give the blocks to another file. Not from inside
   littlefs, since a change may need a file itself. */
void file_changes_finish();
/* At the start of what a File does: the same if it is one to write. */
void file_use(const File *file) LABEL(file_use);

/* Before a format or a mount of littlefs, and after the mount. */
void file_change_forget() LABEL(file_change_forget);
void file_change_resume() LABEL(file_change_resume);
/* What littlefs calls. */
int lfs_qspi_read(const lfs_config *, lfs_block_t block, lfs_off_t at, void *bytes, lfs_size_t size) LABEL(lfs_qspi_read);
int lfs_qspi_prog(const lfs_config *, lfs_block_t block, lfs_off_t at, const void *bytes, lfs_size_t size) LABEL(lfs_qspi_prog);
int lfs_qspi_erase(const lfs_config *, lfs_block_t block) LABEL(lfs_qspi_erase);
