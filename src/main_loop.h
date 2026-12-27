/* The App task's main loop: where the features see each event and each round. */
#pragma once
#include "feature.h"

/* ui_dispatch_event for the main loop. 1.11 handled one event in a round, and what a pot changes takes two. */
void main_loop_events(uint8_t *frame, uint32_t code, uint32_t value, uint32_t type) LABEL(main_loop_events);
/* Handles every event that waits, before the next MIDI message. */
void waiting_events_handle(uint8_t *frame);
/* midi_event_queue_and_flush for a message from DIN, and for one from USB: what came before it has taken effect. */
void midi_in_message(uint8_t *frame, uint32_t message) LABEL(midi_in_message);
void usb_in_message(uint8_t *frame, uint32_t message) LABEL(usb_in_message);
/* The wait between two rounds. */
void main_loop_end(uint32_t ticks) LABEL(main_loop_end);
