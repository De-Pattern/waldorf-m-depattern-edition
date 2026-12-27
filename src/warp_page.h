/* The oscillator warps on the panel. */
#pragma once
#include "sound.h"
#include "ui.h"

/* The main view with the picture of a warp, after the GRAPH_* kinds of 1.11. */
enum { GRAPH_WARP1 = 20, GRAPH_WARP2 = 21 };

inline bool is_warp_mode(int param)
{
	return param == SP_WAVE1_WARP || param == SP_WAVE2_WARP;
}

/* The Meta sub-pages of the WAV page show the warp in the Classic and Modern engines; true when it is done. */
bool warp_page_set_subpage(WavPage *page, unsigned subpage) LABEL(warp_page_set_subpage);
/* A parameter of the current part changed. */
void warp_page_param_changed(SoundView *view, int param);
/* The name of a parameter that 1.11 does not have, and the value text of a warp parameter; false for the others. */
bool warp_param_name(const int *param, const char **name) LABEL(warp_param_name);
bool warp_param_text(const int *param, int value, char *out);
/* The section label of the readout. The name of a mode gets the place of the bar too, as the name of a wavetable. */
const char *readout_section_label(const int *param) LABEL(readout_section_label);
/* The value bar draws the centred amounts from its middle. */
void warp_bar_scale(BarWidget *bar);

/* ---- the picture (warp_picture.cpp) ---- */
enum { UNIT_TEXT_SIZE = 11 };
/* The amount of a mode in the unit of its effect; empty where the number says as much. */
void warp_unit_text(int mode, int amount, char *out);
/* Draws the main view when it shows a warp. */
bool warp_picture_draw(MainView *view, int kind);
