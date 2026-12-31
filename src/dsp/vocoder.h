/* VocKeys: twelve bands take the levels of what the voices play and give them to a carrier, which plays the same notes: a saw
   for each voice, or the sound of the voices itself, or noise. The highs of the voices come through. */
#pragma once
#include <stdint.h>
#include "shared_effect.h"

namespace vocoder {

constexpr int BANDS = 12, VOICES = 6;

struct Settings {
	float pitch;		/* of the carrier, in semitones from the notes */
	float decay;		/* 0 to 127 */
	float formant;		/* -64 to 63: the bands of the carrier lie so far from those of the voices */
	float own, below;	/* 0 to 1: how much of the carrier is the sound itself; how loud the saws an octave below are */
	float spread;		/* 0 to 127: the odd bands to the left, the even ones to the right */
};

struct Keys {
	float step[VOICES];	/* parts of a wave in two samples */
	float level[VOICES];	/* in the sound */
};

struct Band {
	float low, band;	/* of a state variable filter */
	float step;		/* what sets its place */
	float hz;		/* where a band of the voices lies; of the carrier: the level it plays with */
};
struct State {
	Band heard[BANDS], played[BANDS];
	float mean[BANDS], level[BANDS], gain[BANDS];
	uint32_t phase[VOICES];	/* of the saw an octave below; the other one has two waves in it */
	float weight[VOICES];
	float power, made;	/* of the sound and of what comes out */
	float loud;		/* what makes them the same */
	float in_before[2], saw_before[2], air[2];	/* the last two samples */
	float last[2];		/* of the sides at half the sample rate */
	bool begun;
	uint8_t next;		/* the band that moves in this block */
};

void clear(State &s);
void run(State &s, const float *in, shared::Sides out, const Settings &to, const Keys &keys);

}
