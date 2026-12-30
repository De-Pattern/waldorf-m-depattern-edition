/* Water: the sound plays through narrow bands that its own swells open, and a frequency shifter can move what they hear. */
#pragma once
#include "random.h"
#include "shared_effect.h"

namespace water {

constexpr int BANDS = 8, SHIFT_STAGES = 4;

struct Settings {
	float depth;		/* 0 to 127: where the lowest band lies. What is below stays dry */
	float shift;		/* -64 to 63: up to 1 kHz down or up, in fine steps around the middle */
	float bend;		/* -64 to 63: how far the bands that play lie from those that listen */
	float size;		/* 0 to 127: how long a swell lasts */
	float spread;		/* 0 to 127: how far from the middle a swell may lie */
};

struct Filter {
	float low, band;
};
/* An allpass over two samples. */
struct Allpass {
	float in[2], out[2];
};
struct State {
	struct Band {
		Filter heard, played;
		float step;		/* what sets the place of both */
		float moved;		/* of the played one */
		float fast, slow;	/* levels */
		bool swells;
		float place, goes;	/* -1 to 1, and where to */
		float gain[2];
	} band[BANDS];
	Filter body[2];
	Allpass real[SHIFT_STAGES], turned[SHIFT_STAGES];
	float real_last;
	float cosine, sine;		/* of the shifter */
	float skin, wet, level;
	float peak, guard;	/* of the input, and what keeps the bands near it */
	float last[2];
	bool begun;
	uint8_t next;
	Random random;
};

void clear(State &s);
void run(State &s, const float *in, shared::Sides out, const Settings &to);

}
