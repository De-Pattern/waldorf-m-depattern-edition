/* A line of text, or a popup, over the page for a time. */
#pragma once
#include "feature.h"
#include "ui.h"

/* The M goes on meanwhile; in 1.11 it waited. The next press or turn on the panel takes them away. */
void notice_show(const char *text);
/* popup_window with these lines, drawn at once. */
void popup_say(const char *title, const char *line1, const char *line2);
/* popup_window as it was drawn, in place of a wait and widget_clear. */
void popup_stay() LABEL(popup_stay);
/* The same with "Done!". */
void popup_done() LABEL(popup_done);
/* Before each popup is drawn. It keeps the first line: who shows a popup writes the progress of the second one over it. */
void popup_draw_begin(StatusPanel *popup) LABEL(popup_draw_begin);
void notice_end();
/* For the Screen Task: the time is over, and the page has to be drawn again; and the line or popup itself, last of all. */
bool notice_over();
void notice_draw();
