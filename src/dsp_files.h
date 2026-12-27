/* The files that the DSPs play from their RAM: the user wavetables and the Transitions (dsp_block.h). */
#pragma once
#include "feature.h"
#include "part_record.h"

/* The DSPs learn which files the sound of a part plays, before the parameters that choose them. */
void part_files_choose(const PartRecord &part);
/* The one of a parameter: SP_WAVE1_WAVETABLE, SP_WAVE2_WAVETABLE, or those that choose the Transition. Another one of the part
   would take its place back from the Modern engine. */
void part_file_choose(const PartRecord &part, int param);
/* The blocks that the next note of the part begins with. */
void part_files_first(const PartRecord &part);
/* In each round of the main loop: one more block. False: nothing is left to do now. */
bool files_step();
/* All that is left. Before a file is written: its old blocks may get something else then. */
void files_finish();
