/* A line of text, or a popup, over the page for a time. */
#include <string.h>
#include "host_data.h"
#include "lcd_frame.h"
#include "micros.h"
#include "notice.h"

enum {
	MS_SHIFT = 10,		/* 1024 us */
	LINE_MS = 700,
	POPUP_MS = 1500,
	TEXT_SIZE = 34,		/* the longest line that a popup makes */
	/* Where 1.11 has its progress dialog. */
	Y = 80, HEIGHT = 44, PAD_Y = 14,
};
enum Kind : uint8_t { NOTHING, LINE, POPUP };

FEATURE_RAM static struct {
	volatile Kind kind;
	volatile uint32_t end;
	const char *line, *title;
	char line1[TEXT_SIZE], line2[TEXT_SIZE];
} notice;

static uint32_t now()
{
	return micros_since_boot() >> MS_SHIFT;
}

static void show(Kind kind, uint32_t ms)
{
	notice.end = now() + ms;
	notice.kind = kind;
	screen_queue_post_update();
}

void notice_show(const char *text)
{
	notice.line = text;
	show(LINE, LINE_MS);
}

/* Their memory is often the stack of who shows the popup. */
static void keep(char *text, const LabelWidget &label)
{
	strncpy(text, label.text != nullptr ? label.text : "", TEXT_SIZE - 1);
}

void popup_draw_begin(StatusPanel *popup)
{
	lcd_hold();
	if (popup != &popup_window)
		return;
	notice.title = popup->title.text;
	keep(notice.line1, popup->line1);
}

void popup_say(const char *title, const char *line1, const char *line2)
{
	ui_set_text(&popup_window.title, title);
	ui_set_text(&popup_window.line1, line1);
	ui_set_text(&popup_window.line2, line2);
	popup_window.StatusPanel::draw();
}

void popup_stay()
{
	keep(notice.line2, popup_window.line2);
	show(POPUP, POPUP_MS);
	screen_queue_post_redraw();
}

void popup_done()
{
	ui_set_text(&popup_window.line2, str_done);
	popup_stay();
}

void notice_end()
{
	notice.end = now();
}

bool notice_over()
{
	if (notice.kind == NOTHING || static_cast<int32_t>(now() - notice.end) < 0)
		return false;
	notice.kind = NOTHING;
	return true;
}

/* A line looks like the first one of a popup, over the whole dialog. */
void notice_draw()
{
	if (notice.kind == NOTHING)
		return;
	alignas(StatusPanel) uint8_t bytes[sizeof(StatusPanel)];
	StatusPanel &popup = *reinterpret_cast<StatusPanel *>(bytes);

	memcpy(bytes, &popup_window, sizeof bytes);
	if (notice.kind == POPUP) {
		popup.title.text = notice.title;
		popup.line1.text = notice.line1;
		popup.line2.text = notice.line2;
		popup.StatusPanel::draw();
		return;
	}
	popup.line1.y = Y;
	popup.line1.height = HEIGHT;
	popup.line1.pad_y = PAD_Y;
	popup.line1.text = notice.line;
	popup.line1.LabelWidget::draw();
}
