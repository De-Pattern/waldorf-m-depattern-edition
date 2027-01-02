/* Pictures that move with the sound: a mark runs along an LFO or an envelope, and the pictures of effects follow the
   envelopes that modulate them. The host knows neither from the DSPs: it runs its own LFOs, those of the LEDs, and
   counts the time since the last note of the part on the display. */
#pragma once
#include <stdint.h>
#include "envelope_stages.h"
#include "ui.h"

/* The setting Screen Follows: whether the page follows the knob that is turned, and whether pictures follow the notes. Up to
   0.11.2 it was Animations, with the first two. */
enum { FOLLOWS_ALL, FOLLOWS_NOTHING, FOLLOWS_KNOBS, FOLLOWS_NOTES, FOLLOWED };
extern uint8_t screen_follows;
inline bool pictures_still() { return (screen_follows + 1) & 2; }
inline bool pages_still() { return screen_follows & 1; }

/* The Screen Task: true when the picture has moved and is to be drawn. */
bool picture_moved();
/* It is drawn, and took so many ms. */
void picture_rest(unsigned took);
/* A knob, an encoder or a button moved. */
void picture_hands_on();
/* A note of the part on the display began on a voice; the key of a voice went up. */
void picture_note_on(unsigned voice);
void picture_note_off(unsigned voice);

enum { NOWHERE = -1 };
/* Where an envelope is now: a sixteenth of a column in its picture, or NOWHERE, and its level (envelope_picture.cpp). */
struct EnvelopeNow { int at, level; };
EnvelopeNow envelope_now(const Envelope &e);
/* Ticks of the envelopes since the note began (held) or its key went up. */
struct NoteTime { uint32_t ticks; bool held; };
NoteTime note_time();
/* The column of an LFO in its picture (lfo_leds.cpp). */
int lfo_column(unsigned lfo);
/* The same for a mark that is being drawn: it stays there until lfo_mark_move(). */
int lfo_mark_at(unsigned lfo);
/* The mark of an LFO goes to another column: draws only what it covered and what it covers (curve_picture.cpp). */
void lfo_mark_move(MainView *view, int from, int to);
/* A sound parameter from 0 to 127 with its modulation; source: the parameter of that, its amount follows it. */
int moved_value(const int16_t *params, int param, int source);
/* The mark: a dot at a height above the foot of the picture. */
void picture_mark(const MainView *view, int column, int y);
