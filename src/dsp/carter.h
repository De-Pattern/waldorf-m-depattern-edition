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
	float clock;		/* of the walk, in steps */
	float across;		/* 0 to 1: the way of the loop from one length to the next */
	uint16_t loop_at, loop_next;	/* samples */
	uint8_t x, y, count, turn;
	uint8_t mover;		/* the tap whose turn it is to go to another place */
	struct Tap {
		uint16_t delay;		/* samples */
		float level, aim, to;	/* the level follows the aim, and that the level wanted: no corner that clicks */
	} tap[TAPS];
};

void clear(State &s);
void run(State &s, const float *in, shared::Sides out, const Settings &to);

}
