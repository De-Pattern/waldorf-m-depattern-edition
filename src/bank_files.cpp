/* The bank files of the flash. After Format, or a restore that left banks out, a file is missing. In 1.11 a store into
   such a bank failed with its progress bar left on the screen, and the sound was lost. */
#include <stdio.h>
#include <string.h>
#include "bank_files.h"
#include "ui_views.h"

static const char str_making_bank[] = "Making the bank file";

static bool file_missing(const char *path)
{
	File file;
	bool missing;

	File_ctor(&file);
	missing = file.open(path, LFS_O_RDONLY) != 0;
	if (!missing)
		file.close();
	File_dtor(&file);
	if (missing) {
		progress_dialog_open();
		ui_set_text(&popup_window.line1, str_making_bank);
		popup_window.line1.LabelWidget::draw();
	}
	return missing;
}

void sound_bank_ensure(SoundIo *io, int bank)
{
	snprintf(io->path, sizeof io->path, fmt_sbank_04i, bank);
	if (file_missing(io->path))
		fs_create_default_sound_bank(bank);
}

void multi_part_default(MultiSlotPart &part)
{
	part.midi_channel = MULTI_DEFAULT_CHANNEL;
	part.sound = 1;
	part.key_low = MULTI_DEFAULT_KEY_LOW;
	part.key_high = MULTI_DEFAULT_KEY_HIGH;
	part.velocity_low = MULTI_DEFAULT_VELOCITY_LOW;
	part.velocity_high = MULTI_DEFAULT_VELOCITY_HIGH;
	part.volume = MULTI_DEFAULT_VOLUME;
	part.steal_mode = 1;
	part.voices = 1;
}

/* The new file gets the record in multi_rec, which has the name and the part of the last arrangement read. */
void multibank_ensure()
{
	if (!file_missing(str_multisbank))
		return;

	auto &part = *reinterpret_cast<MultiSlotPart *>(multi_rec + MULTI_SLOT_HEADER_SIZE);

	part = {};
	strncpy(reinterpret_cast<char *>(multi_rec) + MULTI_SLOT_NAME, str_default_arrangement, SOUND_NAME_LEN);
	multi_part_default(part);
	part.pan_mod = 1;
	fs_multibank_create_default();
}
