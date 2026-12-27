/* Edits of a single sound parameter. */
#pragma once
#include "part_record.h"

/* sound_edit_param for the panel, SysEx and NRPN: the arpeggiator, a user wavetable and a Transition follow. */
void sound_edit_apply(PartRecord *part, int param, int value);
