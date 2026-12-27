/* Hall and Room: a tank that runs at its own clock. */
#pragma once
#include <stdint.h>
#include "shared_effect.h"

namespace tank {

constexpr int HALVES = 2;
constexpr int RINGS[HALVES] = {8192, 7168};	/* samples, floats of 16 bits: the RAM for each half */
constexpr int ALLPASSES = 6;

/* What makes a Hall and a Room of it. */
struct Plan {
	int length[HALVES][ALLPASSES], delay[HALVES];
	float size;		/* of the way that Size goes with the clock */
};
extern const Plan hall, room;

struct Settings {
	float size;		/* 0 to 127 */
	float decay;		/* 0 to 127 */
	float shimmer;		/* 0 to 127: how much of the way between the halves is an octave higher */
	float late;		/* samples: how far the end of the ring moves */
	float tone;		/* -64 to 63 */
	float low_cut;		/* 0 to 127 */
};

struct State {
	int write[HALVES];
	float rate;		/* passes a sample, at the end of the last block */
	float loop, open, clean, octave, direct;
	float position;		/* between two passes, 0 to 1 */
	float input, input_place;	/* the part of the input that the next pass has, and the same times its place */
	float before, cut;	/* of the filters of the input */
	struct Side {
		float last, slope, bend;	/* the curve from pass to pass */
	} side[HALVES];
	float low, high, level;
	float head;		/* of the octave: samples behind the newest one */
	float drift;		/* 0 to 1, of the read that moves */
};

void clear(State &s, uint16_t *const *ring);
void run(State &s, uint16_t *const *ring, const Plan &plan, const float *in, shared::Sides out, const Settings &to);

}
