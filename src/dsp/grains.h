/* Grains: a delay that plays its line in overlapping pieces, each at its own speed, place and side. The pieces go back into the
   line, so the echoes climb or fall. Without Scatter they follow each other evenly, as in a pitch shifter. */
#pragma once
#include <stdint.h>
#include "random.h"
#include "shared_effect.h"

namespace grains {

constexpr int GRAINS = 3;

struct Settings {
	float time;		/* samples */
	float feedback;		/* 0 to 127 */
	float ratio;		/* of the pitch of an echo to that of the last one */
	float scatter;		/* 0 to 127 */
	float half_size;	/* samples */
};

struct State {
	uint32_t write;		/* the next word in the ring */
	shared::Glide input, loop;
	float echo, lost;
	float wait;		/* samples to the next grain */
	uint8_t next;
	Random random;
	struct Grain {
		float distance, step;	/* samples behind the newest word, and how that changes */
		float phase, speed;	/* 0 to 1; 1 or more: over */
		float side[2];
	} grain[GRAINS];
};

void clear(State &s);
void run(State &s, const float *in, shared::Sides out, const Settings &to);

}
