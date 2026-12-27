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
	WARP_MODES
};

/* The mode's amount, its modulation source and depth are the oscillator's Meta parameters
   (SP_WAVEn_METAPARAM, _MOD_SRC, _MOD_AMOUNT), which only the MVA engine reads in 1.11. The modes work in the
   Classic and Modern engines. */
