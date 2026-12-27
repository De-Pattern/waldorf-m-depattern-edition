/* The Multi parameter page (Shift + Mode). */
#include "multi_page.h"
#include "event_ring.h"
#include "midi.h"
#include "midi_event.h"
#include "screens.h"
#include "sound.h"
#include "sound_edit_ui.h"
#include "storage_files.h"
#include "ui_views.h"

int program_change_bank(int channel, int value)
{
	int bank = (value >> PROGRAM_BANK_SHIFT) - 1;

	for (PartRecord &part : part_records)
		if (bank >= 0 && part.midi_channel == channel + 1 && !part.filter_bank_select && !part.filter_program_change)
			part_set_field(&part, MP_BANK, bank);
	return value & MIDI_DATA_MAX;
}

/* Program Change on a channel: every part on it loads its sound. 1.11 loaded that of the part on the page only. */
bool multi_page_event(void *view, int channel, int value, int type)
{
	if (type == UI_EVT_BUTTON || type == UI_EVT_ENCODER)
		return false;
	if (type != UI_EVT_MIDI_PROGRAM_CHANGE) {	/* 1.11 has only the redraw for these */
		screen_queue_post_update();
		return true;
	}
	value = program_change_bank(channel, value);
	for (PartRecord &part : part_records) {
		if (part.midi_channel != channel + 1 || part.filter_program_change)
			continue;
		part_set_field(&part, MP_SOUND, value + 1);
		sound_slot_load_apply(at<SoundIo *>(view, k::PARTSEL_SOUND_IO), part.bank, part.sound_slot - 1, &part, &part);
	}
	part_title_set(view);
	event_post(MP_SOUND, part_get_field(&part_records[part_state[k::SEL_PART]], MP_SOUND), UI_EVT_PARAM_CHANGED);
	screen_queue_post_update();
	return true;
}
