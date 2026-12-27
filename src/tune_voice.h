/* The VCF Tune and VCA Scale pages of System. */
#pragma once
#include "feature.h"
#include "ui.h"

/* DSP global parameters: the voice that the DSP holds at a fixed tone. */
enum { DSP_VCF_TUNE_VOICE = 14, DSP_VCA_SCALE_VOICE = 17, NO_VOICE = 255 };

/* list_page_mark_row for the settings pages; on a tuning page also selects the voice of the row. */
void settings_row_mark(ListPage *page) LABEL(settings_row_mark);

/* On leaving a tuning page: the DSP stops the tone. */
void settings_voice_release(ListPage *page) LABEL(settings_voice_release);
