/* The sound view: events 1.11 has no answer to, and the ones it gets wrong. */
#include <stdlib.h>
#include "screens.h"
#include "event_ring.h"
#include "midi.h"
#include "midi_event.h"
#include "moving.h"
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

/* ---- the page of the knob that is turned ---- */

/* The pages of the parameters that have a control of their own, in runs: how many parameters after the last one a run begins,
   and its page. A parameter without one gets the page of the run before it: page_shows() and page_hold() keep it where it is. */
static const struct {
	uint8_t after, page;		/* the section, and the sub-page in the lower five bits; 0: none */
} knob_pages[] = {
#define AT(section, subpage) ((section) << 5 | (subpage))
	{0, AT(3, 0)}, {14, AT(3, 3)}, {16, AT(4, 0)}, {3, AT(4, 1)}, {10, AT(4, 5)}, {3, AT(4, 6)}, {11, AT(5, 0)},
	{12, AT(6, 0)}, {3, AT(6, 1)}, {11, AT(7, 1)}, {11, AT(2, 4)}, {4, AT(2, 5)}, {4, AT(2, 6)}, {6, AT(2, 1)},
	{1, AT(2, 0)}, {4, AT(2, 1)}, {2, AT(2, 2)}, {4, AT(2, 3)}, {6, AT(2, 7)}, {4, AT(2, 8)}, {4, AT(2, 9)},
	{4, AT(2, 10)}, {4, AT(2, 11)}, {8, AT(2, 13)}, {4, AT(2, 14)}, {8, AT(1, 0)}, {12, AT(1, 3)}, {6, AT(3, 6)}, {5, 0},
	{6, AT(4, 4)}, {1, AT(4, 9)}, {1, 0}, {15, AT(4, 4)}, {4, AT(4, 9)}, {3, 0}, {45, AT(2, 18)}, {3, AT(2, 19)}, {4, 0}
#undef AT
};

/* Whether the page on screen has the parameter on a dial. The pages of a Multi number theirs in another way. */
static bool page_shows(void *view, int param)
{
	void *page = at<void *>(view, SV_CHILD_PAGE);

	if (!page || at<int>(view, SV_PAGE_NUMBER) > SV_PAGE_VCA)
		return false;
	for (int slot = 0; slot < 4; slot++)
		if (at<int>(page, PAGE_PARAMS + slot * 4) == param)
			return true;
	return false;
}

FEATURE_RAM static uint16_t moved_at;		/* ms: the last change of the page, or the last turn of a dial below the display */

void page_hold()
{
	moved_at = Milliseconds::now();
}

/* Only for what has a knob or dial of its own: the four below the display never change the page (page_hold). */
static void page_follow(void *view, int param)
{
	enum { REST_MS = 300, SECTION = 1 << 5, SV_PAGES = 4, SV_PAGE_SIZE = 36 };	/* two knobs at once: not back and forth */
	const uint16_t now = Milliseconds::now();
	int target = 0, first = 0;

	for (const auto &run : knob_pages) {
		first += run.after;
		if (first > param)
			break;
		target = run.page;
	}
	const int section = target / SECTION, subpage = target % SECTION;
	const bool there = at<int>(view, SV_PAGE_NUMBER) == section;

	if (pages_still() || part_state[SEL_SKIP_NEXT_CC] || target == 0 || static_cast<uint16_t>(now - moved_at) < REST_MS ||
	    (there && at<int>(at<void *>(view, SV_CHILD_PAGE), PAGE_SUBPAGE) == subpage) || page_shows(view, param))
		return;
	moved_at = now;
	if (there) {
		at<SectionPage *>(view, SV_CHILD_PAGE)->set_subpage(subpage);
		return;
	}
	/* A section opens at the sub-page that it had. So this is no more work than a page button. */
	at<int>(view, SV_PAGES + section * SV_PAGE_SIZE + PAGE_SUBPAGE) = subpage;
	sound_view_select_page(view, section);
}

bool sound_view_event(SoundView *view, int code, int value, int type)
{
	if (type == UI_EVT_KNOB || type == UI_EVT_KNOB_HELD)
		page_follow(view, code);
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
