/* Voice Spread, a modulation source: what the host and the DSP agree on. Compiled into both images.
   Each new note of a part takes the next of six places around 0 and keeps it. */
#pragma once

/* A value of the modulation source parameters. 1.11 has 0 to 37. Stored in sounds. */
enum { MOD_SOURCE_OFF, MOD_SOURCE_VOICE_SPREAD = 38, MOD_SOURCES };

/* -1, +1, -3/5, +3/5, -1/5 and +1/5, as on the Matrix-1000 and Microwave XT Tallent Edition. */
enum { SPREAD_PLACES = 6 };

/* Frames to a DSP. 1.11 has the types 2 to 34 and ignores others. */
enum {
	FRAME_VOICE_PLACE = 35,		/* voice of the DSP, place: goes before the Note On */
	FRAME_ADDED_SOURCE = 36,	/* part, DSP parameter, source: for a source that 1.11 does not have */
};
