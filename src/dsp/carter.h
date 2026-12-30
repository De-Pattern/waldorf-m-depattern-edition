/* Carter: a delay line with twelve taps on a grid of three columns and four rows. All of them play, as in Carter's Delay for norns, or two
   pointers walk over the rows and the columns and play the taps they meet, as a Cartesian sequencer plays its steps. */
#pragma once
#include <stdint.h>
#include "random.h"
#include "shared_effect.h"

namespace carter {

constexpr int COLUMNS = 3, ROWS = 4, TAPS = COLUMNS * ROWS;

struct Settings {
	float time;		/* samples to the last tap */
	float feedback;		/* 0 to 127 */
	float walk;		/* 0 to 127: at 0 all taps play, then ever quicker steps */
	float damping;		/* 0 to 127 */
	float spread;		/* 0 to 127 */
};

struct State {
	uint32_t write;		/* the next word in the ring */
	shared::Glide input, loop, damping;
	float echo, lost;
	float back;		/* 1, or on the way to 0 while the last tap moves: the loop hears it even when it is silent */
	float clock;		/* of the walk, in steps */
	float back_to;
	uint8_t x, y, count, turn;
	struct Tap {
		uint16_t delay, rests;	/* samples; turns until it may move again */
		float level, to;
	} tap[TAPS];
};

void clear(State &s);
void run(State &s, const float *in, shared::Sides out, const Settings &to);

}
