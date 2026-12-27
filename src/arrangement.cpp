/* Opening an arrangement. 1.11 showed two dialogs for it, 1.2 s, and the M stood still. */
#include "arrangement.h"
#include "platform.h"
#include "sound_load.h"
#include "ui_views.h"
#include "voices.h"

void arrangement_load_sounds(void *view)
{
	for (PartRecord &part : part_records)
		if (part.enable)
			sound_slot_load_apply(at<SoundIo *>(view, k::SV_SOUND_IO), part.bank, part.sound_slot - 1, &part, &part);
	dsp_resend_voice_map_and_engine_modes();
	sound_view_refresh_titles(view, 0);
}
