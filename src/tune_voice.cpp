/* The VCF Tune and VCA Scale pages of System. */
#include "tune_voice.h"
#include "dsp_link.h"

enum {
	TUNING_PAGE_FIRST = 7,	/* VCF tune and VCA scale of DSP 0, then of DSP 1 */
	TUNING_PAGES = 4,
	VOICES = 8,
};

/* The DSP holds the voice of the marked row at a fixed tone. 1.11 selected it only when the mark moved, so a page opened
   with its first voice marked and silent. */
void settings_row_mark(ListPage *page)
{
	unsigned tuning = page->number - TUNING_PAGE_FIRST, row = page->selected_row;

	list_page_mark_row(page);
	/* With one DSP page S8 has the number of a page of the other. */
	if (tuning < TUNING_PAGES && tuning >> 1 < system_dsp_count && row < VOICES)
		dsp_send_global_param(tuning & 1 ? DSP_VCA_SCALE_VOICE : DSP_VCF_TUNE_VOICE, row, tuning >> 1);
}

/* 1.11 did this for the VCF Tune pages only. Its DSP has no VCA Scale voice to release. */
void settings_voice_release(ListPage *page)
{
	unsigned tuning = page->number - TUNING_PAGE_FIRST;

	if (tuning < TUNING_PAGES)
		dsp_send_global_param(DSP_VCF_TUNE_VOICE, NO_VOICE, tuning >> 1);
}
