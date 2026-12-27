/* What the effects that all voices of a DSP share have in common. They take the voices as one signal and give two sides. The
   laws are those of the Microwave XT Tallent Edition, whose sample rate is the same. */
#pragma once

namespace shared {

constexpr int BLOCK = 16;			/* samples, 40 kHz */
constexpr float SAMPLE_RATE = 40000;
constexpr float GAIN_GLIDE = 0.25f;		/* of the way in a block */
using Sides = float (*)[BLOCK];

/* A number that goes in a straight line through a block. */
struct Glide {
	float now;
	/* What it gains in a sample. */
	float step(float to) const { return (to - now) * (GAIN_GLIDE / BLOCK); }
};

/* Damping: how much of the last sample an echo keeps in each round. */
constexpr float DAMPING_STEP = 63488.0f / 8388608.0f;

}
