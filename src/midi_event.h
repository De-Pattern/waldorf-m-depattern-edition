/* A mark in the code of a UI_EVT_KNOB event: MIDI made the edit, so it does not go out again. 1.11 has one flag
   for this, so of several edits in the queue only the first stayed in. */
#pragma once

enum { EDIT_FROM_MIDI = 0x10000 };

/* The value of a UI_EVT_MIDI_PROGRAM_CHANGE: the program in the lowest byte, above it the Bank Select that came before it,
   + 1. 0: none, the part stays in its bank. */
enum { PROGRAM_BANK_SHIFT = 8 };
