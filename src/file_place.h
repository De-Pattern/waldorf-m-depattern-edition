/* Where the files last read lie in the flash. */
#pragma once
#include "storage.h"

/* The File methods and the block device tell of an open, a close and a write to the flash. */
/* Opens a file to read without the directory when its place is known. Not 0: done. */
int file_open_known(File *file, const char *path, int flags) LABEL(file_open_known);
void file_place_note(const File *file) LABEL(file_place_note);
void file_places_forget() LABEL(file_places_forget);
/* How often littlefs has written since the start. */
extern uint32_t file_writes;
