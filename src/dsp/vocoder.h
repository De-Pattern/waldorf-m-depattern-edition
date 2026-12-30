/* Vocoder: twelve bands take the levels of what the voices play and give them to a carrier of its own, two saws or noise. */
#pragma once
#include "random.h"
#include "shared_effect.h"

namespace vocoder {

constexpr int BANDS = 12;

struct Settings {
	float pitch;		/* of the carrier, the number of a note */
	float decay;		/* 0 to 127 */
	float formant;		/* -64 to 63: the bands of the carrier lie so far from those of the voices */
	float noise;		/* 0 to 127 */
	float spread;		/* 0 to 127: the odd bands to the left, the even ones to the right */
};

struct Band {
	float low, band;	/* of a state variable filter */
	float step;		/* what sets its place */
	float hz;		/* where a band of the voices lies; of the carrier: the level it plays with */
};
struct State {
	Band heard[BANDS], played[BANDS];
	float level[BANDS], gain[BANDS];
	float phase[2];
	float last[2];		/* of the sides at half the sample rate */
	bool begun;
	uint8_t next;		/* the band that moves in this block */
	Random random;
};

void clear(State &s);
void run(State &s, const float *in, shared::Sides out, const Settings &to);

}
