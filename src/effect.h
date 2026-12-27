/* The effect slot of a sound: what the host and the DSP agree on. Compiled into both images.
   One stereo effect per DSP that all its voices go into, with the settings and laws of the Microwave XT Tallent Edition. It
   plays through the converters of the last two voices, so a DSP with an effect has six voices for notes. */
#pragma once

/* Values of EFFECT_TYPE. */
enum EffectType { EFFECT_OFF, EFFECT_SPIRAL, EFFECT_CRYSTAL, EFFECT_HALL, EFFECT_ROOM, EFFECT_TYPES };

/* The parameters of the slot, in the order of the sound parameters from SP_EFFECT on. The six settings have the order of the
   XT. A setting that counts from its middle is 64 there. */
enum EffectParam {
	EFFECT_TYPE,
	EFFECT_TIME,		/* Hall, Room: Size */
	EFFECT_FEEDBACK,	/* Room: Decay */
	EFFECT_MIX,
	EFFECT_SHIFT,		/* Spiral, from the middle. Crystal: Pitch, likewise. Hall: Shimmer. Room: Chorus */
	EFFECT_DAMPING,		/* Hall, Room: Tone, from the middle */
	EFFECT_SPREAD,		/* Spiral. Crystal: Window, from the middle. Hall, Room: Low Cut */
	EFFECT_KNOBS,
	/* A source and an amount each: */
	EFFECT_TIME_MOD1 = EFFECT_KNOBS,
	EFFECT_TIME_MOD2 = 9,
	EFFECT_FEEDBACK_MOD = 11,
	EFFECT_MIX_MOD = 13,
	EFFECT_SHIFT_MOD = 15,
	EFFECT_DAMPING_MOD = 17,
	EFFECT_SPREAD_MOD = 19,
	EFFECT_PARAMS = 21
};
enum { EFFECT_CENTRE = 64 };

/* Frames to a DSP. 1.11 has the types 2 to 34 and ignores others. */
enum {
	FRAME_EFFECT_PARAM = 37,	/* part, EffectParam, value */
	FRAME_EFFECT_VOICES = 38,	/* the part whose effect plays, on: the last two voices are its outputs */
};
enum { EFFECT_LEFT_VOICE = 6, EFFECT_RIGHT_VOICE = 7, EFFECT_FIRST_VOICE = EFFECT_LEFT_VOICE };
