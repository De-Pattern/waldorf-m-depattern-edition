/* The sound view: events 1.11 has no answer to, and the ones it gets wrong. */
#include <stdlib.h>
#include "screens.h"
#include "event_ring.h"
#include "midi.h"
#include "midi_event.h"
#include "multi_page.h"
#include "panel_encoders.h"
#include "sound_load.h"
#include "system.h"
#include "ui_views.h"
#include "voices.h"
#include "warp_page.h"

using namespace k;

/* Shift + page encoder: one subpage a detent, also for a quick one, which the panel multiplies by 4 or 8. Past the
   first or last subpage of a section it moves to the last or first subpage of the section before or after it (ARP to
   VCA, no wrap). False on a page that is no section. */
static bool shift_page_step(void *view, int step)
{
	void *page = at<void *>(view, SV_CHILD_PAGE);
	int section = at<int>(view, SV_PAGE_NUMBER);
	int target = page ? at<int>(page, PAGE_SUBPAGE) + step : 0;

	if (!page || section > SV_PAGE_VCA)
		return false;
	if (target >= 0 && target < at<int>(page, PAGE_SUBPAGE_COUNT)) {
		static_cast<SectionPage *>(page)->set_subpage(target);
		return true;
	}
	if (section == (step < 0 ? SV_PAGE_ARP : SV_PAGE_VCA))
		return true;
	sound_view_select_page(view, step < 0 ? section - 1 : section + 1);
	page = at<void *>(view, SV_CHILD_PAGE);
	static_cast<SectionPage *>(page)->set_subpage(step < 0 ? at<int>(page, PAGE_SUBPAGE_COUNT) - 1 : 0);
	return true;
}

bool encoder_waits(unsigned code)
{
	const EventQueue &ring = system_event_ring;

	for (int i = 0; i < ring.count; i++) {
		const SystemEvent &event = ring.buffer[(ring.read + i) % ring.capacity];

		if (event.type == UI_EVT_ENCODER && encoder_control(event.code) == code)
			return true;
	}
	return false;
}

bool sound_view_event(SoundView *view, int code, int value, int type)
{
	if (type == UI_EVT_ENCODER && code == ENC_PAGE && part_state[SEL_SHIFT_HELD])
		return shift_page_step(view, value < 0 ? -1 : 1);
	/* One sound or arrangement a detent. The panel multiplies quick detents by 4 or 8, and 1.11 ignored
	   those, so a quick turn lost them. Only the last sound of a turn loads. */
	if (type == UI_EVT_ENCODER && code == BTN_RECALL) {
		bool instant = ss_instant_load, more = instant && encoder_waits(code);

		if (abs(value) > 1 || more) {
			ss_instant_load = instant && !more;
			view->SoundView::handle_event(code, value > 0 ? 1 : -1, type);
			ss_instant_load = instant;
			return true;
		}
	}
	/* The bank of a Program Change goes first: 1.11 loads the program from the bank it finds. */
	if (type == UI_EVT_MIDI_PROGRAM_CHANGE && value > MIDI_DATA_MAX) {
		int bank = (value >> PROGRAM_BANK_SHIFT) - 1;

		if (part_state[SEL_MULTI_ACTIVE])
			program_change_bank(code, value);
		else
			at<int16_t>(view, SV_BANK) = bank < BANK_COUNT ? bank : BANK_COUNT - 1;
		view->SoundView::handle_event(code, value & MIDI_DATA_MAX, type);
		return true;
	}
	if (type == UI_EVT_KNOB && code == SP_MMWMODE)
		part_engine_changed(part_records[part_state[SEL_PART]]);
	if (type == UI_EVT_KNOB || type == UI_EVT_PARAM_CHANGED)
		warp_page_param_changed(view, code);
	/* A pot moved without changing its parameter: the readout, without a controller message. */
	if (type == UI_EVT_KNOB_HELD) {
		view->SoundView::handle_event(code, value, UI_EVT_KNOB);
		return true;
	}
	/* The page on screen follows a change from MIDI. */
	if (type == UI_EVT_PARAM_CHANGED) {
		at<View *>(view, SV_CHILD_PAGE)->param_changed(code);
		screen_queue_post_update();
		return true;
	}
	return false;
}

/* 1.11 drew the row only for the Sound encoder and the bank buttons. After a Store, the System page or a program change
   it still named another sound than Recall loaded. */
void sound_view_recall_row(void *view)
{
	stored_name(at<SoundIo *>(view, SV_SOUND_IO), at<int16_t>(view, SV_BANK), at<int16_t>(view, SV_SLOT),
		    &at<char>(view, SV_SOUND_RECALL_TEXT));
	recall_title_set(view);
}
