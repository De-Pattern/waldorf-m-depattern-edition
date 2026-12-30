/* The effect slot of a sound: what the host and the DSP agree on. Compiled into both images.
   One stereo effect per DSP that all its voices go into, with the settings and laws of the Microwave XT Tallent Edition. It
   plays through the converters of the last two voices, so a DSP with an effect has six voices for notes. */
#pragma once

/* Values of EFFECT_TYPE. */
enum EffectType { EFFECT_OFF, EFFECT_CARTER, EFFECT_GRAINS, EFFECT_HALL, EFFECT_VOCODER, EFFECT_WATER, EFFECT_VOCKEYS, EFFECT_TYPES };

/* The parameters of the slot, in the order of the sound parameters from SP_EFFECT on. The six settings have the order of the
   XT. A setting that counts from its middle is 64 there. */
enum EffectParam {
	EFFECT_TYPE,
	EFFECT_TIME,		/* Hall: Size. Vocoder: Pitch. Water: Depth. VocKeys: Pitch, from the middle */
	EFFECT_FEEDBACK,	/* Vocoder, VocKeys: Decay. Water: Bubble */
	EFFECT_MIX,
	EFFECT_SHIFT,		/* Carter: Walk. Grains: Pitch, from the middle. Hall: Shimmer. Vocoder, VocKeys: Formant, Water: Bend, from the middle */
	EFFECT_DAMPING,		/* Carter. Grains: Scatter. Hall: Tone, from the middle. Vocoder: Noise. Water: Size. VocKeys: Carrier, from the middle */
	EFFECT_SPREAD,		/* Carter, Vocoder, Water, VocKeys. Grains: Size, from the middle. Hall: Low Cut */
	EFFECT_KNOBS,
	/* A source and an amount each: */
	EFFECT_TIME_MOD1 = EFFECT_KNOBS,
	EFFECT_TIME_MOD2 = 9,
	EFFECT_FEEDBACK_MOD = 11,
	EFFECT_MIX_MOD = 13,
	EFFECT_SHIFT_MOD = 15,
	EFFECT_DAMPING_MOD = 17,
	EFFECT_SPREAD_MOD = 19,
	EFFECT_SLOT_PARAMS = 21,	/* the effect ends here; a sound of the Tallent Edition has these */
	/* What else a sound has, in the same way to the DSP and into the slot. 0 is as in 1.11. */
	SHAPE_PUNCH = EFFECT_SLOT_PARAMS,	/* 0 to 127: how long the VCA and VCF envelopes stay at the top */
	SHAPE_AMP_ATTACK,	/* curves, -64 to 63: above 0 the stage hurries at its start */
	SHAPE_AMP_DECAY,	/* and release */
	SHAPE_FILTER_ATTACK,
	SHAPE_FILTER_DECAY,
	SHAPE_WAVE,		/* of each segment */
	SHAPE_FREE,
	DETUNE1_MOD,		/* a source and an amount each */
	DETUNE1_AMOUNT,
	DETUNE2_MOD,
	DETUNE2_AMOUNT,
	EFFECT_PARAMS
};
constexpr bool is_added_source(int param) { return param == DETUNE1_MOD || param == DETUNE2_MOD; }
enum { EFFECT_CENTRE = 64 };

/* Frames to a DSP. 1.11 has the types 2 to 34 and ignores others. */
enum {
	FRAME_EFFECT_PARAM = 37,	/* part, EffectParam, value */
	FRAME_EFFECT_VOICES = 38,	/* the part whose effect plays, on: the last two voices are its outputs */
};
enum { EFFECT_LEFT_VOICE = 6, EFFECT_RIGHT_VOICE = 7, EFFECT_FIRST_VOICE = EFFECT_LEFT_VOICE };
