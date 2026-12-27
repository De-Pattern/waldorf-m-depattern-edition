/* Crystal: a pitch shifter in the loop of a delay. Each echo lies so many semitones above or below the one before it. */
#pragma once
#include <stdint.h>
#include "shared_effect.h"

namespace crystal {

struct Settings {
	float time;		/* samples */
	float feedback;		/* 0 to 127 */
	float ratio;		/* of the pitch of an echo to that of the last one */
	float damping;		/* 0 to 127 */
	float half_window;	/* samples between the two heads */
};

struct State {
	uint32_t write;		/* the next word in the ring */
	float middle, half;	/* samples: the middle of the way of a head, and how far it goes to each side */
	float phase;		/* of the first head, -1 to 1 */
	shared::Glide input, loop, damping;
	float echo, lost;
};

void clear(State &s);
void run(State &s, const float *in, shared::Sides out, const Settings &to);

}
