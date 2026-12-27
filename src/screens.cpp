/* Drawing fixes of the sound edit screens. */
#include <string.h>
#include "screens.h"
#include "name_editor.h"
#include "effect_slot.h"
#include "warp_page.h"

enum {
	TITLES_Y = 167,
	READOUT_Y = 2,
	NAME_X = 88,	/* 82 in 1.11: "00.001" and "1st Pad" read as one number */
	NAME_WIDTH = LCD_WIDTH - NAME_X,
};

void sound_edit_layout()
{
	SoundViewRoot &page = sound_edit_page;

	page.title.y = TITLES_Y;
	page.page_title.y = TITLES_Y;
	page.readout.y = READOUT_Y;
	page.readout.title.y = READOUT_Y;
	page.readout.value.y = READOUT_Y;
	page.sound_name.y = READOUT_Y + 1;
	page.arrangement.x = NAME_X;
	page.arrangement.width = NAME_WIDTH;
	value_bar.y = READOUT_Y + 1;
}

void sound_edit_readout_on_top()
{
	sound_edit_page.readout.pending = 1;
	sound_edit_page.readout.update();
}

bool main_view_draw_first(MainView *view)
{
	view->drawn = 1;
	view->redraw = 0;
	view->data_changed = 0;
	const int kind = view->kind;	/* once: the App task may open another page while this one is drawn */

	return effect_picture_draw(view, kind) || warp_picture_draw(view, kind) || envelope_picture_draw(view, kind) ||
	       curve_picture_draw(view, kind);
}

void cell_forget(int slot)
{
	ParamCell &cell = sound_edit_page.strip.cells[slot];

	cell.name_label.last_b = WIDGET_NONE;
	cell.value_label.last_b = WIDGET_NONE;
}

/* The mark goes before drawing: a text set meanwhile draws again. */
void widget_redraw_and_clear(LabelWidget *w)
{
	w->dirty = 0;
	widget_draw(w);
}

void main_view_parts_forget(MainView *view)
{
	memset(view->part_off_drawn.bytes, 0, sizeof view->part_off_drawn);
}

/* 1.11 lost a character set past the end of a name: it landed behind the end mark. */
char *name_undo_copy(char *undo, const char *name, size_t length)
{
	const NameEditor *editor = reinterpret_cast<const NameEditor *>(undo - offsetof(NameEditor, undo));

	strncpy(undo, name, length);
	for (unsigned i = strlen(undo); i < editor->cursor; i++)
		undo[i] = ' ';
	return undo;
}
