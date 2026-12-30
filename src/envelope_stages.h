/* The stages of an envelope of a sound, as the DSP runs them. */
#pragma once
#include <stdint.h>

enum { LEVEL_BITS = 15, LEVEL_ONE = 1 << LEVEL_BITS };

/* From the level where the last stage ended to another one. */
struct Stage {
	int to;
	int halvings;		/* 0: a straight line. Otherwise how often the distance to the aim halves, times 4096; the aim is
				   level 1 for a rise and 0 for a fall */
	int curve;		/* -64 to 63, as the DSP bends it (dsp/shape.cpp) */
	uint32_t weight;	/* the root of 64 times its ticks, 2500 a second */
};

struct Stages {
	enum { MOST = 9 };
	Stage stage[MOST];
	int count, level;	/* the level at the end */
	uint32_t weight;	/* of all */

	void add(int to, uint32_t ticks, int halvings = 0, int curve = 0);
};

enum { NO_LOOP = Stages::MOST };
struct Envelope {
	Stages stages;
	int loop;		/* the stage that the loop goes back to from the held one, or NO_LOOP */
	int held;		/* the stage that lasts as long as the key; its weight is 0 */
};

/* kind: GRAPH_AMP_ENV to GRAPH_FREE_ENV. */
void envelope_read(const int16_t *params, int kind, Envelope &e);
/* The level after a part of a stage. */
int stage_level(int from, const Stage &stage, int part, int whole);
