/* The App task's main loop: where the features see each event and each round. */
#include "main_loop.h"
#include "app_task.h"
#include "arp_midi.h"
#include "dsp_files.h"
#include "dsp_update.h"
#include "event_ring.h"
#include "file_change.h"
#include "host_update.h"
#include "midi.h"
#include "midi_edit.h"
#include "mode_led.h"
#include "notice.h"
#include "panel_encoders.h"
#include "panel_settings.h"
#include "part_midi.h"
#include "selection_log.h"
#include "store_page.h"
#include "ui_views.h"
#include "usb_midi_in.h"
#include "voices.h"

static void main_loop_event(uint8_t *frame, uint32_t code, uint32_t value, uint32_t type)
{
	if (type <= UI_EVT_POT && standby_input(type, value))
		return;
	if (type == UI_EVT_BUTTON ? value == 1 : type <= UI_EVT_POT)
		notice_end();
	code = panel_control(frame, code, type);
	if (type == UI_EVT_SET_SOUND_PARAM) {
		midi_edit_apply(code, value);
		return;
	}
	if (type == UI_EVT_KNOB)
		code = midi_knob_out(code, value);
	/* Before the event goes on: the first press opens the page. */
	if (type == UI_EVT_BUTTON && code == BTN_STORE && value == 1)
		store_page_last(frame);
	ui_dispatch_event(frame, code, value, type);
}

/* What the last MIDI message and the panel asked for. In 1.11 an edit waited here, one event was handled in a round of
   1 ms, and notes and dumps went past it: they found the old value, and the edit then went into the new sound. */
void waiting_events_handle(uint8_t *frame)
{
	SystemEvent event;

	while (system_event_pop(&event))
		main_loop_event(frame, event.code, event.value, event.type);
}

/* All that wait, but for no longer than this millisecond: the display is drawn between two rounds. */
void main_loop_events(uint8_t *frame, uint32_t code, uint32_t value, uint32_t type)
{
	const uint32_t now = Milliseconds::now();
	SystemEvent event;

	main_loop_event(frame, code, value, type);
	while (Milliseconds::now() == now && system_event_pop(&event))
		main_loop_event(frame, event.code, event.value, event.type);
}

/* The clock of another device is none for the arpeggiator while the internal one runs: 1.11 played it on both. */
void midi_in_message(uint8_t *frame, uint32_t message)
{
	if (static_cast<uint8_t>(message) == MIDI_CLOCK && !midi_clock.external)
		return;
	waiting_events_handle(frame);
	midi_event_queue_and_flush(reinterpret_cast<uintptr_t>(frame), message);
}

void usb_in_message(uint8_t *frame, uint32_t message)
{
	/* A Program Change finds the sound that was stored before it. Notes go past the stores. */
	usb_sysex_before(frame, (message & MIDI_STATUS_TYPE_MASK) == MIDI_PROGRAM_CHANGE);
	midi_in_message(frame, message);
}

void main_loop_end(uint32_t ticks)
{
	standby_check();
	display_color_keep();
	midi_clock_check();
	mode_led_update();
	arp_page_check();
	lfo_sync_check();
	update_check();
	dsp_update_check();
	selection_log_check();
	midi_state_out();
	midi_later_out();
	file_change_step();
	effect_tail_check();
	if (!files_step())
		vTaskDelay(ticks);
}
