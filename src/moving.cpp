/* Pictures that move with the sound (moving.h). */
#include "moving.h"
#include "effect_slot.h"
#include "feature.h"
#include "host_constants.h"
#include "screens.h"
#include "sound.h"
#include "sound_edit_ui.h"
#include "ui_views.h"

using namespace k;

enum {
	REST_MS = 50,			/* between two pictures, or three times as long as the last one took: at most a quarter of the time */
	HANDS_OFF_MS = 250,		/* no movement so long after a knob, an encoder or a button: these come first */
	KNOB_MAX = 127,
	AMOUNT_BITS = 12,		/* an amount counts squared, 64 * 64 for all of the knob */
	MOST_MS = 100000,
	LAST_KNOB = 6,
	VOICE_UP = 0x80,		/* the key of the voice is up */
	NO_VOICE = 0xff,
	DOT = 5, LEFT = 10,
};

FEATURE_RAM uint8_t screen_follows;
FEATURE_RAM static struct {
	uint32_t since;		/* ms: when the note began, or when its key went up */
	uint16_t shown;		/* what the picture on the display stands for */
	uint16_t next;		/* ms, the lower half: not before then */
	uint8_t voice;		/* + 1; 0: none yet */
} moving;

void picture_note_on(unsigned voice)
{
	moving.since = Milliseconds::now();
	moving.voice = voice + 1;
}

void picture_note_off(unsigned voice)
{
	if (moving.voice != voice + 1)
		return;
	moving.since = Milliseconds::now();
	moving.voice |= VOICE_UP;
}

NoteTime note_time()
{
	uint32_t ms = Milliseconds::now() - moving.since;

	if (ms > MOST_MS || moving.voice == 0)
		ms = MOST_MS;
	return {ms * 5 / 2, moving.voice != 0 && !(moving.voice & VOICE_UP)};
}

/* -LEVEL_ONE to LEVEL_ONE for an envelope, whose source has the number of its picture, 5 to 8; 0 for others. */
static int source_level(const int16_t *params, int source)
{
	if (source < GRAPH_AMP_ENV || source > GRAPH_FREE_ENV)
		return 0;
	Envelope e;

	envelope_read(params, source, e);
	return envelope_now(e).level;
}

int moved_value(const int16_t *params, int param, int source)
{
	const int amount = params[source + 1];
	int value = params[param];

	if (pictures_still() || amount == 0)
		return value;
	value += ((amount * (amount < 0 ? -amount : amount) * KNOB_MAX >> AMOUNT_BITS) * source_level(params, params[source])) >> LEVEL_BITS;
	return value < 0 ? 0 : value > KNOB_MAX ? KNOB_MAX : value;
}

void picture_mark(const MainView *view, int column, int y)
{
	const int top = view->y + DOT / 2, bottom = view->y + view->height - 1 - DOT / 2;

	y = y < top ? top : y > bottom ? bottom : y;
	lcd_fill_rect(view->display, view->x + LEFT + column - DOT / 2, y - DOT / 2, DOT, DOT, COLOR_WHITE);
}

/* A number that changes when the picture would. */
static uint16_t picture_state(int kind)
{
	const int16_t *params = part_records[part_state[SEL_PART]].params;

	if (kind >= GRAPH_AMP_ENV && kind <= GRAPH_FREE_ENV) {
		Envelope e;

		envelope_read(params, kind, e);
		return envelope_now(e).at >> 4;
	}
	uint32_t state = 0;

	if (kind != GRAPH_EFFECT)
		return moving.shown;		/* the others stand still */
	for (int knob = 1; knob <= LAST_KNOB; knob++)
		state = state * 31 + effect_moved(params, knob);
	return state;
}

/* Not so near the ends that the mark leaves the picture. */
static int in_picture(int at)
{
	enum { LEAST = DOT / 2, MOST = 299 - DOT / 2 };

	return at < LEAST ? LEAST : at > MOST ? MOST : at;
}

int lfo_mark_at(unsigned lfo)
{
	return moving.shown = in_picture(lfo_column(lfo));
}

void picture_rest(unsigned took)
{
	const unsigned rest = took * 3 < REST_MS ? REST_MS : took * 3 < HANDS_OFF_MS ? took * 3 : HANDS_OFF_MS;

	moving.next = Milliseconds::now() + rest;
}

void picture_hands_on()
{
	moving.next = Milliseconds::now() + HANDS_OFF_MS;
}

bool picture_moved()
{
	MainView *view = sound_edit_page.main_view;
	const uint16_t left = moving.next - Milliseconds::now();

	if ((left != 0 && left <= HANDS_OFF_MS) || pictures_still() || ui_task_ctx.root != &sound_edit_page || !view)
		return false;
	const unsigned lfo = view->kind - GRAPH_LFO1;

	/* Not before a picture that waits: the mark belongs to the one on the display. */
	if (lfo < GRAPH_GLOBAL_LFO - GRAPH_LFO1) {
		const int from = in_picture(moving.shown), to = in_picture(lfo_column(lfo));

		if (!view->drawn || view->redraw || view->data_changed || from == to)
			return false;
		lfo_mark_move(view, from, moving.shown = to);
		return true;
	}
	const uint16_t state = picture_state(view->kind);

	if (state == moving.shown)
		return false;
	moving.shown = state;
	view->drawn = 0;
	return true;
}
