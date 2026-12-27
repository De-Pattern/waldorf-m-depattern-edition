/* The columns of the value bar. 1.11 filled each of the 127 columns by itself and left out the one right of the marker,
   which kept the colour it had. */
#include "host_constants.h"
#include "lcd_frame.h"
#include "ui.h"

using namespace k;

enum {
	COLUMNS = 128,		/* inside the frame; black in the last one */
	CENTRE = 64,
	MARKER = 2,		/* columns */
	TOP = 2,
	HEIGHT = 11,
};

/* Filled between the columns origin and origin + value, dotted elsewhere, with a marker at the value. */
static void columns_draw(const BarWidget *bar, int origin)
{
	int end = origin + bar->value, y = bar->y + TOP;
	int low = end < origin ? end : origin, high = end < origin ? origin : end;

	for (int c = 0; c < COLUMNS; c++) {
		int color = c & 1 && c != COLUMNS - 1 ? COLOR_ORANGE : COLOR_BLACK;

		if (c >= low && c < high)
			color = c & 2 ? COLOR_ORANGE : COLOR_AMBER;
		lcd_draw_pixel(bar->display, bar->x + 1 + c, y, color);
	}
	if (origin != 0)
		lcd_draw_hline(bar->display, bar->x + origin, y, MARKER, COLOR_YELLOW);
	lcd_draw_hline(bar->display, bar->x + end, y, MARKER, COLOR_YELLOW);
	lcd_repeat_row(bar->x, y, 1 + COLUMNS, HEIGHT);
}

void widget_draw_value_bar(BarWidget *bar)
{
	columns_draw(bar, 0);
}

void bipolar_bar_draw(BarWidget *bar)
{
	columns_draw(bar, CENTRE);
}
