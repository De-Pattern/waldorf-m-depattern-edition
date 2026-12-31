/* The oscillator warps: what the host and the DSP agree on. Compiled into both images. */
#pragma once

/* Values of the sound parameters SP_WAVE1_WARP and SP_WAVE2_WARP, and of the DSP parameters SOUNDINT_WAVE1_WARP
   and SOUNDINT_WAVE2_WARP. Stored in sounds: a number never changes its meaning. */
enum WarpMode {
	WARP_OFF,
	WARP_SYNC,		/* the wave restarts inside the cycle, without a window */
	WARP_SYNC_HALF,		/* Sync with a window that fades in over the first and out over the last quarter */
	WARP_SYNC_WINDOW,	/* Sync with a half-sine window over the cycle */
	WARP_BEND_PLUS,
	WARP_BEND_MINUS,
	WARP_BEND_BOTH,		/* centred: 64 is no bend */
	WARP_PWM,
	WARP_ASYM_PLUS,
	WARP_ASYM_MINUS,
	WARP_ASYM_BOTH,		/* centred: 64 is no shift */
	WARP_FLIP,
	WARP_MIRROR,
	WARP_QUANTIZE,
	WARP_FM,		/* phase modulation by the other oscillator */
	WARP_AM,		/* amplitude modulation by the other oscillator */
	WARP_RM,		/* ring modulation by the other oscillator */
	WARP_FM_NOISE,		/* phase modulation by noise */
	WARP_MASK,		/* the parts of the cycle change places: bits of the phase flip */
	WARP_PD,		/* phase distortion: runs fast between the quarters of the wave and rests on them */
	WARP_CLOUD,		/* overlapping grains of the wave and of its neighbours in the wavetable */
	WARP_MODES
};

/* Mask: the amount counts 0 to 127 in Gray code, so that two neighbours differ in one bit. The bits flip those of the
   phase for 1/256 to 1/4 of the cycle: the parts of the cycle become longer with the amount. */
static inline unsigned warp_mask(unsigned amount) { return amount ^ amount >> 1; }
enum { WARP_MASK_BITS = 7, WARP_MASK_MAX = 127, WARP_PD_SLOPE = 32 };

/* The mode's amount, its modulation source and depth are the oscillator's Meta parameters
   (SP_WAVEn_METAPARAM, _MOD_SRC, _MOD_AMOUNT), which only the MVA engine reads in 1.11. The modes work in the
   Classic and Modern engines. */
