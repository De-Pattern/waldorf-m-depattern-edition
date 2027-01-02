/* What the warps keep between blocks and work with inside one. All of it lies in the tightly coupled RAM. */
#pragma once
#include "dsp_feature.h"
#include "warp_law.h"
#include "dual_osc.h"

namespace warp {

constexpr int OUT = 16;			/* samples of a block, 40 kHz */
constexpr int FINE = 2 * OUT;		/* the Modern oscillators run at twice the rate */
constexpr int MIX_DELAY = 2;		/* the decimator's, in 40 kHz samples */
constexpr int POINTS = 6 * OUT;		/* the Classic ones at six times the rate */
constexpr int VOICES = 8;
constexpr int WEIGHTS = 256;
constexpr int WINDOW_STEPS = 128;

struct OscState {
	uint8_t mode;
	float knob;		/* the Meta parameter, smoothed */
	float amount;		/* at the end of the last block */
	Law law;		/* of that amount */
	uint32_t step;		/* phase step of the last fine sample */
	float last;		/* the last fine sample: a step after it can still change it */
	float before, held;	/* the last two samples without corrections, for Quantize and FM both ways */
};

/* Two allpass filters in a row: the last input and output of each. */
struct AllpassPair {
	float in1, out1, in2, out2;
};

struct Decimator {
	AllpassPair a, b;
};

/* Cloud: two grains take turns. */
struct Cloud {
	uint32_t clock;		/* once around: both grains */
	struct Grain {
		uint32_t shift;		/* in the wave */
		int8_t waves;		/* away from the position in the wavetable */
		uint8_t ratio;		/* so many times as high as the note */
	} grain[2];
	float level[2];		/* of the grains at the clock */
};

struct VoiceState {
	OscState osc[2];
	uint32_t noise;		/* the state of its generator */
	Decimator decimator;
	union {
		float osc2[FINE];	/* oscillator 2 of the last block, for FM both ways at once: then a Cloud of oscillator 2 is off */
		Cloud cloud[2];		/* of each oscillator */
	};
	float late[MIX_DELAY];	/* oscillator 2 for the FM filters */
};

/* The samples of one oscillator in this block. */
struct Work {
	uint32_t phase[FINE];
	float before;		/* the last sample of the block before */
	float out[FINE];
};

static_assert(sizeof(Cloud) * 2 <= sizeof(float) * FINE, "Cloud");

struct Ram {
	uint32_t weights[WEIGHTS];	/* weights of two neighbouring samples, one in each half, by the fraction */
	VoiceState voice[VOICES];
	Work work[2];
	float noise[FINE];
	float mix[OUT];
	float osc2[OUT];
	/* The Classic engine: */
	int16_t points[2][POINTS];
	int16_t window[2][WINDOW_STEPS];	/* levels of Sync Window and Sync 1/2 Win., 12 places */
};

extern Ram ram;

/* The Meta parameter of one oscillator of the voice, with its modulation: 0 to FULL_KNOB. */
constexpr float FULL_KNOB = 127.0f / 128;

/* One oscillator during a block. */
struct Osc {
	OscState *state;
	int mode;
	bool plain;		/* the law changes nothing in this block */
	float amount;		/* at the end of the block */
	const Law *from, *to;	/* the law at the ends of the block */
	Law last;		/* the law of the last block, when it changes */
};

/* Reads the parameters of oscillator n (0, 1) and moves its state to this block. start: the note begins. */
void begin_osc(Osc &o, int voice, int part, int n, int mode, bool start);

void render_modern(int voice, int part, MDualOsc *osc, uint16_t *out, float *extra_noise, int mode1, int mode2);
void render_classic(int voice, int part, MDualOsc *osc, uint16_t *out, float *extra_noise, int mode1, int mode2);
void render_transition(int voice, int part, MDualOsc *osc, uint16_t *out, float *extra_noise, int mode1);

/* Moves the glides on by a number of steps, by the law of 1.11. */
void step_glides(MDualOsc *osc, int steps);

/* White noise, -1 to 1 times the level. count: a multiple of four. */
void fill_noise(float *out, int count, float level, uint32_t &generator);

/* The noise of the mix, and one value for the modulation source VNoise. */
void mix_noise(float *out, float *extra, float level, uint32_t &generator);

/* Clamps the block and stores it as 1.11 does: unsigned halfwords around 32767. */
void store_block(uint16_t *out, const float *mix, float gain);

}
