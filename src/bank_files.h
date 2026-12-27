/* The bank files of the flash. */
#pragma once
#include "storage_files.h"

/* Before a store: makes the file of the bank if the flash has none. The name of the sound bank is then in io->path. */
void sound_bank_ensure(SoundIo *io, int bank);
void multibank_ensure();
/* A part of an erased Multi, but for its zeros. */
void multi_part_default(MultiSlotPart &part);
/* An arrangement of these four parts into a slot. */
int multi_slot_store(int slot, const char *name, const MultiSlotPart *parts);
