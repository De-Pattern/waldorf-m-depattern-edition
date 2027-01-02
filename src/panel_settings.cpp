/* Global parameters 57 to 63 and 86 to 88, which 1.11 numbers but does not use: the LED of the Single/Multi encoder, the notes
   at a change of the sound, the places of the encoders, the knobs in Single and in Multi mode, and standby. */
#include <stdio.h>
#include "panel_settings.h"
#include "lcd_frame.h"
#include "moving.h"
#include "mode_led.h"
#include "panel_encoders.h"
#include "screens.h"
#include "global_param.h"
#include "host_data.h"
#include "sound_change.h"
#include "storage_files.h"
#include "ui_views.h"
#include "voices.h"

enum { KNOB_MODES = 3, LED_MODES = 2, STANDBY_MINUTES_MAX = 120, FIRST_ROW = 4, ROWS = 4,
       ENCODER_ROW = 4, ENCODER_ROWS = 4, SYSTEM_ROWS = 8,
       COLOR_ROW = 7 };	/* of settings[] */

const char str_mpe_panel[] = "S4 MPE/Panel";
const char str_tuning_encoders[] = "S6 Tuning/Encoders";
/* Row names fill 18 columns, as those of 1.11 do: the colons stand in line. */
const char str_knobs_single[] = "Knobs in Single   ";
const char str_knobs_multi[] = "Knobs in Multi    ";
const char str_standby[] = "Standby           ";
const char str_multi_led[] = "Single/Multi LED  ";
const char str_program_change[] = "Program Change    ";
const char str_main_encoders[] = "Main Encoders     ";
const char str_envelope_dials[] = "Envelope Dials    ";
const char str_display_color[] = "Display Color     ";
const char str_pictures[] = "Screen Follows    ";
const char str_mva_engine[] = "MVA Engine        ";

FEATURE_RAM uint8_t mva_off;

/* In the order of the bytes in the settings file, and the first four in that of the rows on page S4. Then one on S5
   and two on S6, and one on S8. */
static const struct {
	uint8_t param, highest;
	uint8_t *value;
} settings[] = {
	{GLOBAL_PARAM_KNOBS_SINGLE, KNOB_MODES - 1, &knob_modes[0]},
	{GLOBAL_PARAM_KNOBS_MULTI, KNOB_MODES - 1, &knob_modes[1]},
	{GLOBAL_PARAM_STANDBY, STANDBY_MINUTES_MAX, &standby_minutes},
	{GLOBAL_PARAM_MULTI_LED, LED_MODES - 1, &multi_led_fades},
	{GLOBAL_PARAM_PROGRAM_CHANGE, SOUND_CHANGES - 1, &notes_at_change},
	{GLOBAL_PARAM_MAIN_ENCODERS, 1, &main_encoders_swapped},
	{GLOBAL_PARAM_ENVELOPE_DIALS, 1, &envelope_dials_grouped},
	{GLOBAL_PARAM_DISPLAY_COLOR, DISPLAY_COLORS - 1, &display_color},
	{GLOBAL_PARAM_PICTURES, FOLLOWED - 1, &screen_follows},
	{GLOBAL_PARAM_MVA_ENGINE, 1, &mva_off},
};

/* The parts that play MVA go on with Modern. */
static void mva_engine_leave()
{
	for (PartRecord &part : part_records)
		if (part.params[SP_MMWMODE] == ENGINE_MVA) {
			part.params[SP_MMWMODE] = ENGINE_MODERN;
			part_engine_changed(part);
		}
}

__attribute__((naked)) void mode_button_last()
{
	static_assert(ENGINE_MVA == 2 && ENGINE_MODERN == 1, "2 without the setting");
	__asm__("movw r3, #:lower16:mva_off\n\tmovt r3, #:upper16:mva_off\n\tldrb r3, [r3]\n\trsb.w r3, r3, #2\n\tmov r7, r3\n\tbx lr");
}

bool panel_setting_set(int param, int value)
{
	if (param <= GLOBAL_PARAM_LEDS_BRIGHTNESS)
		standby_wake();		/* a new brightness shows */
	for (const auto &setting : settings)
		if (setting.param == param) {
			*setting.value = value < 0 ? 0 : value > setting.highest ? setting.highest : value;
			if (param == GLOBAL_PARAM_DISPLAY_COLOR)
				lcd_recolor();
			if (mva_off)
				mva_engine_leave();
			return true;
		}
	return false;
}

int panel_setting(int param)
{
	for (const auto &setting : settings)
		if (setting.param == param)
			return *setting.value;
	return 0;
}

#ifdef WM_PATCH
/* The end of 1.11's global_param_get for a number it does not know, still in r0. Its callers count on r1
   and r2. */
extern "C" __attribute__((naked)) void panel_setting_return()
{
	__asm__("push {r1, r2}\n\tbl panel_setting\n\tpop {r1, r2}\n\tpop {r3, pc}");
}
#endif

void panel_setting_text(int param, int value, char text[8])
{
	static const char modes[KNOB_MODES][8] = {"Jump", "Pickup", "Scale"};

	switch (param) {
	case GLOBAL_PARAM_KNOBS_SINGLE:
	case GLOBAL_PARAM_KNOBS_MULTI:
		snprintf(text, 8, modes[value]);
		break;
	case GLOBAL_PARAM_STANDBY:
		snprintf(text, 8, value ? "%3i min" : "off", value);
		break;
	case GLOBAL_PARAM_MULTI_LED:
		snprintf(text, 8, value ? "Fade" : "Blink");
		break;
	case GLOBAL_PARAM_PROGRAM_CHANGE:
		snprintf(text, 8, value == NOTES_KEEP ? "Tallent" : "Stock");
		break;
	case GLOBAL_PARAM_MAIN_ENCODERS:
		snprintf(text, 8, value ? "Swapped" : "Stock");
		break;
	case GLOBAL_PARAM_ENVELOPE_DIALS:
		snprintf(text, 8, value ? "Grouped" : "Stock");
		break;
	case GLOBAL_PARAM_DISPLAY_COLOR: {
		static const char colors[DISPLAY_COLORS][8] = {"Blue", "Red", "Amber", "Maroon", "Teal"};

		snprintf(text, 8, colors[value]);
		break;
	}
	case GLOBAL_PARAM_MVA_ENGINE:
		snprintf(text, 8, value ? "Off" : "On");
		break;
	case GLOBAL_PARAM_PICTURES: {
		static const char followed[FOLLOWED][8] = {"All", "Off", "Knobs", "Notes"};

		snprintf(text, 8, followed[value]);
		break;
	}
	}
}

void panel_setting_rows(void *page, uint32_t row, uint32_t param)
{
	system_page_row_set(page, row, param);
	for (int i = 0; i < ROWS; i++)
		system_page_row_set(page, FIRST_ROW + i, settings[i].param);
}

void encoder_setting_rows(void *page, uint32_t row, uint32_t param)
{
	system_page_row_set(page, row, param);
	for (int i = 0; i < ENCODER_ROWS; i++)
		system_page_row_set(page, ENCODER_ROW + i, GLOBAL_PARAM_MAIN_ENCODERS + i);
}

void engine_setting_page(ListPage *page)
{
	list_page_set_title(page, "S8 Engines");
	system_page_row_set(page, 0, GLOBAL_PARAM_MVA_ENGINE);
	for (int row = 1; row < SYSTEM_ROWS; row++) {
		list_page_set_name(page, row, str_empty);
		list_page_set_value(page, row, str_empty);
	}
}

void panel_settings_store()
{
	uint8_t *stored = &globals_rec.knobs_single;

	for (const auto &setting : settings)
		*stored++ = *setting.value;
}

/* 1.11 keeps a setting only after Store on a System page. Nobody expects that of a colour: it and the two settings behind it are
   stored by themselves, with the other settings, once the panel has been left alone for a moment. */
void display_color_keep()
{
	const uint8_t *stored = &globals_rec.knobs_single + COLOR_ROW;

	if ((display_color != stored[0] || screen_follows != stored[1] || mva_off != stored[2]) && standby_quiet()) {
		globals_save_with_progress();
		screen_queue_post_redraw();
	}
}

void panel_settings_recall(File *file)
{
	const uint8_t *stored = &globals_rec.knobs_single;

	for (const auto &setting : settings)
		panel_setting_set(setting.param, *stored++);
	File_dtor(file);
}
