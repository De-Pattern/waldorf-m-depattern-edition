/* Spiral: a frequency shifter in the loop of a delay. Each echo lies so many hertz above or below the one before it. */
#pragma once
#include <stdint.h>
#include "shared_effect.h"

namespace spiral {

struct Settings {
	float time;		/* samples */
	float feedback;		/* 0 to 127 */
	float shift;		/* -64 to 63 */
	float damping;		/* 0 to 127 */
	float spread;		/* 0 to 127 */
};

struct State {
	uint32_t write;		/* the next pair in the ring */
	float delay;		/* samples */
	shared::Glide input, loop, damping;
	float in, chain[4];	/* the last input and results of the four allpass filters */
	float turn_cos, turn_sin;	/* the angle that the shift has come to */
	float side_cos, side_sin;	/* the angle of the outputs */
	float turned[2], echo[2], lost[2];
};

void clear(State &s);
void run(State &s, const float *in, shared::Sides out, const Settings &to);

}
