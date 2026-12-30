/* Water: the sound plays through narrow bands that its own swells open, and drops that ring and climb as bubbles do. */
#pragma once
#include "random.h"
#include "shared_effect.h"

namespace water {

constexpr int BANDS = 8;

struct Settings {
	float depth;		/* 0 to 127: where the lowest band lies. What is below stays dry */
	float bubble;		/* 0 to 127: how many drops fall, how much is heard of them and how far they move. 0 is none */
	float bend;		/* -64 to 63: where the bands lie; a drop climbs or falls there while it rings */
	float size;		/* 0 to 127: how long a drop rings */
	float spread;		/* 0 to 127: how far from the middle a drop may fall */
};

struct Filter {
	float low, band;
};
struct State {
	struct Band {
		Filter heard, played;
		float step;		/* what sets the place of both */
		float moved;		/* of the played one, with the bend of its drop */
		float fast, slow;	/* levels */
		float drop, open;	/* a drop: 1 as it falls, and what is heard of it */
		float place;		/* -1 to 1 */
		float gain[2];
	} band[BANDS];
	Filter body[2];
	float skin, wet, level;
	float peak, guard;	/* of the input, and what keeps the drops near it */
	float last[2];
	bool begun;
	uint8_t next;
	Random random;
};

void clear(State &s);
void run(State &s, const float *in, shared::Sides out, const Settings &to);

}
