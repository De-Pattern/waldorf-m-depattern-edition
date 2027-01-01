/* The envelopes of the ENV page, with the times and the curves of the DSP. The width of a stage goes with the square root of
   its time, so that one of some milliseconds still shows beside one of seconds. The stage that lasts as long as the key has
   a sixth of the width or more: a quick envelope leaves it the rest. 1.11 drew straight lines, as wide as the value of the
   parameter. The code of the host has no floating point. */
#include "effect_slot.h"
#include "envelope_stages.h"
#include "host_constants.h"
#include "host_data.h"
#include "moving.h"
#include "screens.h"
#include "sound_edit_ui.h"
#include "ui_views.h"

using namespace k;

enum {
	LEFT = 10,
	COLUMNS = 300,
	PART = 16,			/* positions count sixteenths of a column */
	WIDTH = COLUMNS * PART,
	ROOM = WIDTH * 5 / 6,		/* without the least width of the held stage */
	FLOOR = 86,			/* the line of level 0 */
	PIXELS = 82,			/* from there to level 1 */
	LABEL_Y = 89,
	LABEL_WIDTH = 56,		/* with a gap; the least width of the held stage has room for it */
	FULL_WEIGHT = 2263,		/* four stages of two seconds take all of the room */
	LOOP_Y = FLOOR + 1,		/* a line below the stages that a loop repeats */
	LOOP_HEIGHT = 2,
};

/* Goes through the columns of pixels. One is drawn when it is left, with all the heights that the curve had in it: a peak
   keeps its height, however thin it is. */
struct Pen {
	const MainView *view;
	int at, level, low, high;

	void draw(const Stage &s, int to)
	{
		int from = at, first = level;

		do {
			int step = PART - at % PART;

			at += step < to - at ? step : to - at;
			level = stage_level(first, s, at - from, to - from);
			int height = level * PIXELS >> LEVEL_BITS;

			low = height < low ? height : low;
			high = height > high ? height : high;
			if (at != from && at % PART == 0) {
				int x = view->x + LEFT - 1 + at / PART, y = view->y + FLOOR;

				lcd_draw_vline(view->display, x, y - low, low, COLOR_GOLD);
				lcd_draw_vline(view->display, x, y - high, high - low + 1, COLOR_YELLOW);
				low = high = height;
			}
		} while (at < to);
	}
};

/* The width of a stage: the held one has what the others leave. */
struct Widths {
	const Envelope &e;
	uint32_t scale;

	explicit Widths(const Envelope &e) : e(e), scale(e.stages.weight > FULL_WEIGHT ? e.stages.weight : FULL_WEIGHT) {}
	int of(int i) const
	{
		if (i == e.held)
			return e.loop == NO_LOOP ? WIDTH - e.stages.weight * ROOM / scale : 0;
		return (e.stages.stage[i].weight * ROOM + scale - 1) / scale;
	}
};

EnvelopeNow envelope_now(const Envelope &e)
{
	const Widths width(e);
	const NoteTime note = note_time();
	uint32_t t = note.ticks, start = 0, loop_start = 0;
	int at = 0, level = 0, loop_at = 0, loop_level = 0;

	for (int i = 0; i < e.stages.count; i++) {
		const Stage &s = e.stages.stage[i];
		const uint32_t ticks = s.weight * s.weight / 64;

		if (i == e.loop)
			loop_start = start, loop_at = at, loop_level = level;
		if (note.held && i == e.held) {
			if (e.loop == NO_LOOP || start == loop_start)
				return {at, level};
			t %= start - loop_start;
			start = 0;
			loop_start = -1;	/* not twice */
			at = loop_at;
			level = loop_level;
			i = e.loop - 1;
			continue;
		}
		if (note.held || i > e.held) {
			if (t < ticks) {
				enum { WHOLE = 1 << 10 };
				const int part = ticks > 1u << 21 ? t / (ticks >> 10) : t * WHOLE / ticks;

				return {at + (width.of(i) * part >> 10), stage_level(level, s, part, WHOLE)};
			}
			t -= ticks;
			start += ticks;
		}
		at += width.of(i);
		level = s.to;
	}
	return {NOWHERE, 0};
}

bool envelope_picture_draw(MainView *view, int kind)
{
	if (kind < GRAPH_AMP_ENV || kind > GRAPH_FREE_ENV)
		return false;

	Envelope e;

	envelope_read(part_records[part_state[SEL_PART]].params, kind, e);
	const Widths width(e);
	int loop_x = 0;

	lcd_fill_rect(view->display, view->x, view->y, view->width, view->height, COLOR_BLACK);
	Pen pen = {view, 0, 0, 0, 0};

	for (int i = 0; i < e.stages.count; i++) {
		const Stage &s = e.stages.stage[i];

		if (i == e.loop)
			loop_x = LEFT + pen.at / PART;
		if (i != e.held) {
			pen.draw(s, pen.at + width.of(i));
			continue;
		}
		/* A loop stands still nowhere: its stages show once, with a line below them. */
		int end = pen.at + width.of(i);

		if (e.loop == NO_LOOP)
			pen.draw(s, end);
		else
			lcd_fill_rect(view->display, loop_x, view->y + LOOP_Y, LEFT + end / PART - loop_x, LOOP_HEIGHT, COLOR_WHITE);
		int x = LEFT + end / PART;

		picture_ruler(view, x);
		lcd_draw_glyph_string(view->display, x < LEFT + LABEL_WIDTH ? LEFT : x - LABEL_WIDTH, view->y + LABEL_Y, str_note_off, &font_main, COLOR_YELLOW,
				      COLOR_BLACK);
	}
	const EnvelopeNow now = envelope_now(e);

	if (now.at != NOWHERE && !pictures_still())
		picture_mark(view, now.at / PART, view->y + FLOOR - (now.level * PIXELS >> LEVEL_BITS));
	return true;
}

bool envelope_picture_choose(MainView *view, const PartRecord *, int kind)
{
	if (kind < GRAPH_AMP_ENV || kind > GRAPH_FREE_ENV)
		return false;
	view->kind = kind;
	view->drawn = 0;
	return true;
}

/* ---- the ENV page ---- */

void EnvPage::update_graph()
{
	/* The last one is the sub-page with the parameters that the envelopes share. */
	static const uint8_t kinds[] = {GRAPH_FILTER_ENV, GRAPH_AMP_ENV, GRAPH_WAVE_ENV, GRAPH_FREE_ENV, GRAPH_AMP_ENV};
	enum { OLD_GROUP = 33, GROUP = 34 };	/* page bytes: the envelope of the sub-page before and of this one */
	int group = at<uint8_t>(this, GROUP);

	if (group != at<uint8_t>(this, OLD_GROUP))
		main_view_text_build(sound_edit_page.main_view, &part_records[part_state[SEL_PART]], kinds[group]);
}

/* PUNCH and the curves show at the envelope that they bend, on whatever sub-page. */
void EnvPage::param_changed(int param)
{
	static const uint8_t bent[] = {GRAPH_AMP_ENV, GRAPH_AMP_ENV, GRAPH_AMP_ENV, GRAPH_FILTER_ENV, GRAPH_FILTER_ENV, GRAPH_WAVE_ENV,
				       GRAPH_FREE_ENV};
	MainView *view = sound_edit_page.main_view;
	const unsigned shape = param - (SP_EFFECT + SHAPE_PUNCH);

	if (shape < sizeof bent && view->kind != bent[shape] && !(shape == 0 && view->kind == GRAPH_FILTER_ENV))
		main_view_text_build(view, &part_records[part_state[SEL_PART]], bent[shape]);
	else if (shape < sizeof bent || (param >= SP_AENV_ATTACK && param <= SP_FREEENV_RELEASE_LEVEL))
		view->drawn = 0;
}
