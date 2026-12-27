/* A frame to a DSP before a part gets another sound: what its notes do. 1.11 has one frame that stops the voices of all
   parts, so that a Program Change in a Multi cut the notes of the other parts too. Compiled into both images. */
#pragma once

enum { FRAME_SOUND_CHANGE = 41 };	/* part, SoundChange, a bit for each part that the unit does not use */
enum SoundChange {
	NOTES_KEEP,	/* they end with the sound they began with */
	NOTES_CUT,	/* they stop, as in 1.11 */
	SOUND_CHANGES,
	PARTS_UNUSED = SOUND_CHANGES,	/* no part gets another sound: only the mask is new */
};
