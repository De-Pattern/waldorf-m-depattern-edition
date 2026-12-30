/* Vocoder: twelve bands take the levels of what the voices play and give them to a carrier. Its own one is two saws at one
   pitch, or noise. VocKeys plays a pair of saws for each voice, at its pitch, or the sound of the voices itself, and lets
   their highs through. */
#pragma once
#include "random.h"
#include "shared_effect.h"

namespace vocoder {

constexpr int BANDS = 12, VOICES = 6;

struct Settings {
	float pitch;		/* of the carrier, the number of a note */
	float decay;		/* 0 to 127 */
	float formant;		/* -64 to 63: the bands of the carrier lie so far from those of the voices */
	float noise;		/* 0 to 127 */
	float spread;		/* 0 to 127: the odd bands to the left, the even ones to the right */
};

/* What VocKeys needs to know of the voices. */
struct Keys {
	float step[VOICES];	/* parts of a wave in two samples */
	float level[VOICES];	/* in the sound */
	float own;		/* 0 to 1: how much of the carrier is the sound itself */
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
	float voice_phase[VOICES], weight[VOICES], drift, own_level;	/* of VocKeys */
};

void clear(State &s);
/* keys: null for the Vocoder. */
void run(State &s, const float *in, shared::Sides out, const Settings &to, const Keys *keys = nullptr);

}
