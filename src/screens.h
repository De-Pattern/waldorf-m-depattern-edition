/* What the features change on the sound edit screens. */
#pragma once
#include "feature.h"
#include "ui.h"

/* ---- drawing (screens.cpp) ---- */
/* Moves the readout to the top row and the two titles to just above the encoder cells, beside the values
   they name. Runs once, before the Screen Task. */
void sound_edit_layout();
/* The sound name was drawn: draws the readout again if it shows, which shares the top row. 1.11 left the
   name over the parameter and its value beside it. */
void sound_edit_readout_on_top();
/* The main view is about to draw: clears its change marks first, so a change the App task makes meanwhile
   draws again on the next update. 1.11 cleared them afterwards and lost it. True when it drew an effect, a warp or a
   curve. */
bool main_view_draw_first(MainView *view) LABEL(main_view_draw_first);
/* The curve of the filter or an LFO (curve_picture.cpp); false for another picture. */
bool curve_picture_draw(MainView *view, int kind);
/* A dotted line over the height of the view. */
void picture_ruler(const MainView *view, int x);
/* An envelope (envelope_picture.cpp), drawn from the sound; false for another picture. */
bool envelope_picture_draw(MainView *view, int kind);
/* In place of 1.11's texts and curve values for a picture; true for an envelope. */
bool envelope_picture_choose(MainView *view, const PartRecord *part, int kind) LABEL(envelope_picture_choose);

/* Draws the name and the value of an encoder cell again: a cell does it only for another parameter or number. */
void cell_forget(int slot);

/* ---- the sound view (sound_view.cpp) ---- */
/* Sees every event of the sound view first; true when it is done. */
bool sound_view_event(SoundView *view, int code, int value, int type) LABEL(sound_view_event);
/* A dial below the display moved: the page stays as it is for a moment. */
void page_hold();
/* Another step of this encoder is in the event queue. */
bool encoder_waits(unsigned code);
/* The title of a sound was drawn: draws the Recall row for the same sound. */
void sound_view_recall_row(void *view) LABEL(sound_view_recall_row);

/* ---- parameters without effect (param_inactive.cpp) ---- */
/* Whether the current settings of a part leave a sound parameter without effect. */
bool sound_param_inactive(const PartRecord *part, int param);
/* Before an encoder cell draws: grey for a parameter without effect. */
void param_cell_dim(ParamCell *cell) LABEL(param_cell_dim);

/* ---- the voice limit of a sound (voice_limit.cpp) ---- */
extern const char str_v_max[];
/* The value text of the voice limit at 0; false for any other value or parameter. */
bool voice_limit_text(const int *param, int value, char *text);
/* Before the value bar draws. */
void voice_limit_bar_scale(BarWidget *bar);
/* param_text.cpp */
bool added_param_text(const int *param, int value, char *text) LABEL(added_param_text);

/* ---- knob pickup (knob_pickup.cpp) ---- */
extern uint8_t knob_modes[2];	/* Global parameters 86 and 87: Single, Multi */
/* Draws the value bar, with a white mark at the knob while it has not reached the value. */
void value_bar_draw(BarWidget *bar) LABEL(value_bar_draw);
/* The names of the parts that are off are drawn again after the main view has cleared its area. */
void main_view_parts_forget(MainView *view) LABEL(main_view_parts_forget);
/* The strncpy at the start of a name edit: the name to the undo copy, with spaces up to the cursor. */
char *name_undo_copy(char *undo, const char *name, size_t length) LABEL(name_undo_copy);
