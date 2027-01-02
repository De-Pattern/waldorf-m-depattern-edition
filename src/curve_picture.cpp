/* The curves of the filter and LFO pages. 1.11 painted bars of three pixels, each up to four times over the
   whole height of the view, and left bits of the last curve at its foot. Here the view is cleared once, and each column
   of pixels is drawn once. */
#include <string.h>
#include "host_constants.h"
#include "host_data.h"
#include "moving.h"
#include "screens.h"

using namespace k;

enum {
	POINTS = 100,		/* of the curve; a copy of the last one follows them */
	POINT_WIDTH = 3,
	LEFT = 10,
	PART_BITS = 8,		/* heights count 256 for a pixel */
	LFO_CENTRE = 49,
	READOUT_X = 240,
	READOUT_HEIGHT = 18,
	TICK_SPACING = 10,
	TICK_LENGTH = 6,
	LABEL_GAP = 2,		/* between a ruler and its label */
	ONE_KHZ_X = 157,
	FLOAT_SIGN = 31,
	FLOAT_FRACTION_BITS = 23,
	FLOAT_BIAS = 127,
	MARK_HALF = 2,		/* columns on each side of the middle of the mark */
};

/* A curve value from 0 to 1 times the pixels of 1. The code of the host has no floating point. */
static int height_of(float value, int pixels)
{
	uint32_t bits;

	memcpy(&bits, &value, sizeof bits);
	int shift = FLOAT_BIAS + FLOAT_FRACTION_BITS - PART_BITS - static_cast<int>(bits >> FLOAT_FRACTION_BITS);
	uint32_t digits = (bits & ((1u << FLOAT_FRACTION_BITS) - 1)) | 1u << FLOAT_FRACTION_BITS;

	return bits >> FLOAT_SIGN || shift > 31 ? 0 : digits * pixels >> shift;
}

struct Rows { int low, high; };		/* heights; only what lies between them is drawn */

/* The rows between two heights, both included. */
static void column(const MainView *view, int x, int from, int to, int color, Rows rows)
{
	int top = from > to ? from : to, bottom = from > to ? to : from;

	top = top > rows.high ? rows.high : top;
	bottom = bottom < rows.low ? rows.low : bottom;
	if (top < bottom)
		return;
	lcd_draw_vline(view->display, x, view->y + view->height - 2 - top, top - bottom + 1, color);
}

void picture_ruler(const MainView *view, int x)
{
	for (int y = 1; y < view->height; y += TICK_SPACING)
		lcd_draw_vline(view->display, x, view->y + y, TICK_LENGTH, COLOR_YELLOW);
}

/* The columns of some points of the curve. */
static void curve_columns(const MainView *view, int first, int last, int foot, int pixels, Rows rows)
{
	int from = height_of(view->curve[first], pixels);

	for (int i = first; i <= last; i++) {
		int to = i + 1 < POINTS ? height_of(view->curve[i + 1], pixels) : from;

		for (int c = 0; c < POINT_WIDTH; c++) {
			int x = LEFT + POINT_WIDTH * i + c, step = to - from;
			int left = (from + step * c / POINT_WIDTH) >> PART_BITS;
			int right = (from + step * (c + 1) / POINT_WIDTH) >> PART_BITS;

			column(view, x, foot, left, COLOR_GOLD, rows);
			column(view, x, left, right, COLOR_YELLOW, rows);
		}
		from = to;
	}
}

static void readout_draw(const MainView *view)
{
	lcd_fill_rect(view->display, READOUT_X, view->y + 1, view->x + view->width - READOUT_X, READOUT_HEIGHT, COLOR_BLACK);
	lcd_draw_glyph_string(view->display, READOUT_X, view->y + 1, view->rate_text.bytes, &font_default, COLOR_YELLOW, COLOR_BLACK);
}

/* The height of the middle of the mark: whole inside the picture. */
static int mark_height(const MainView *view, int at)
{
	const int height = height_of(view->curve[at / POINT_WIDTH], view->height - 2) >> PART_BITS, most = view->height - 2 - MARK_HALF;

	return height < MARK_HALF ? MARK_HALF : height > most ? most : height;
}

static void lfo_mark(const MainView *view, int at)
{
	picture_mark(view, at, view->y + view->height - 2 - mark_height(view, at));
}

/* Draws the few pixels that the mark leaves, and the mark. The whole picture would take the time of several marks. */
void lfo_mark_move(MainView *view, int from, int to)
{
	const int first = (from - MARK_HALF) / POINT_WIDTH, last = (from + MARK_HALF) / POINT_WIDTH, height = mark_height(view, from);
	const Rows rows = {height - MARK_HALF, height + MARK_HALF};

	lcd_fill_rect(view->display, LEFT + first * POINT_WIDTH, view->y + view->height - 2 - rows.high, (last - first + 1) * POINT_WIDTH, 2 * MARK_HALF + 1, COLOR_BLACK);
	curve_columns(view, first, last, LFO_CENTRE, view->height - 2, rows);
	lfo_mark(view, to);
	if (LEFT + (from > to ? from : to) + 2 * MARK_HALF >= READOUT_X)
		readout_draw(view);
}

bool curve_picture_draw(MainView *view, int kind)
{
	bool lfo = kind >= GRAPH_LFO1 && kind <= GRAPH_GLOBAL_LFO;

	if (!lfo && kind != GRAPH_VCF_MAIN)
		return false;
	int pixels = view->height - (lfo ? 2 : 15);
	int foot = lfo ? LFO_CENTRE : -1;

	lcd_fill_rect(view->display, view->x, view->y, view->width, view->height, COLOR_BLACK);
	curve_columns(view, 0, POINTS - 1, foot, pixels, {-1, view->height});
	if (!lfo) {
		picture_ruler(view, ONE_KHZ_X);
		lcd_draw_glyph_string(view->display, ONE_KHZ_X + LABEL_GAP, view->y, str_1k, &font_default, COLOR_YELLOW, COLOR_BLACK);
	}
	if (kind < GRAPH_GLOBAL_LFO && lfo && !pictures_still())
		lfo_mark(view, lfo_mark_at(kind - GRAPH_LFO1));
	readout_draw(view);
	return true;
}
