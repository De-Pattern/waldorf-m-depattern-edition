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

/* The rows between two heights, both included. */
static void column(const MainView *view, int x, int from, int to, int color)
{
	int top = from > to ? from : to, bottom = from > to ? to : from;

	lcd_draw_vline(view->display, x, view->y + view->height - 2 - top, top - bottom + 1, color);
}

void picture_ruler(const MainView *view, int x)
{
	for (int y = 1; y < view->height; y += TICK_SPACING)
		lcd_draw_vline(view->display, x, view->y + y, TICK_LENGTH, COLOR_YELLOW);
}

bool curve_picture_draw(MainView *view, int kind)
{
	bool lfo = kind >= GRAPH_LFO1 && kind <= GRAPH_GLOBAL_LFO;

	if (!lfo && kind != GRAPH_VCF_MAIN)
		return false;
	int pixels = view->height - (lfo ? 2 : 15);
	int foot = lfo ? LFO_CENTRE : -1;
	int from = height_of(view->curve[0], pixels);

	lcd_fill_rect(view->display, view->x, view->y, view->width, view->height, COLOR_BLACK);
	for (int i = 0; i < POINTS; i++) {
		int to = i + 1 < POINTS ? height_of(view->curve[i + 1], pixels) : from;

		for (int c = 0; c < POINT_WIDTH; c++) {
			int x = LEFT + POINT_WIDTH * i + c, step = to - from;
			int left = (from + step * c / POINT_WIDTH) >> PART_BITS;
			int right = (from + step * (c + 1) / POINT_WIDTH) >> PART_BITS;

			column(view, x, foot, left, COLOR_GOLD);
			column(view, x, left, right, COLOR_YELLOW);
		}
		from = to;
	}
	if (kind < GRAPH_GLOBAL_LFO && !pictures_still) {
		const int column = lfo_column(kind - GRAPH_LFO1);

		picture_mark(view, column, view->y + view->height - 2 - (height_of(view->curve[column / POINT_WIDTH], pixels) >> PART_BITS));
	}
	if (!lfo) {
		picture_ruler(view, ONE_KHZ_X);
		lcd_draw_glyph_string(view->display, ONE_KHZ_X + LABEL_GAP, view->y, str_1k, &font_default, COLOR_YELLOW, COLOR_BLACK);
	}
	lcd_fill_rect(view->display, READOUT_X, view->y + 1, view->x + view->width - READOUT_X, READOUT_HEIGHT, COLOR_BLACK);
	lcd_draw_glyph_string(view->display, READOUT_X, view->y + 1, view->rate_text.bytes, &font_default, COLOR_YELLOW, COLOR_BLACK);
	return true;
}
