/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "ring.h"
#include "uart_ring.h"
#include "usb.h"
#include "ram.h"
#include "part_record.h"
#include "global_param.h"
#include "dsp_link.h"
constexpr uint8_t MIDI_STATUS_CHANNEL_MASK = 0x0F;
constexpr uint8_t MIDI_STATUS_TYPE_MASK = 0xF0;
constexpr uint8_t MIDI_NOTE_OFF = 0x80;
constexpr uint8_t MIDI_NOTE_ON = 0x90;
constexpr uint8_t MIDI_POLY_PRESSURE = 0xA0;
constexpr uint8_t MIDI_CONTROL_CHANGE = 0xB0;
constexpr uint8_t MIDI_PROGRAM_CHANGE = 0xC0;
constexpr uint8_t MIDI_CHANNEL_PRESSURE = 0xD0;
constexpr uint8_t MIDI_PITCH_BEND = 0xE0;
constexpr uint8_t MIDI_STATUS_SYSEX = 0xF0;
constexpr uint8_t MIDI_STATUS_EOX = 0xF7;
constexpr uint8_t MIDI_CLOCK = 0xF8;
constexpr uint8_t MIDI_START = 0xFA;
constexpr uint8_t MIDI_STOP = 0xFC;
constexpr uint8_t MIDI_RELEASE_VELOCITY_DEFAULT = 64;
constexpr uint8_t MIDI_DATA_MAX = 127;
constexpr uint32_t OUTPUT_DIN = 1;
constexpr uint32_t OUTPUT_USB = 2;
constexpr uint32_t PS_PART = 0;
constexpr uint8_t DSP_COUNT_DUAL = 2;	/* system_dsp_count with the expansion DSP */
void arp_process_message(const uint8_t *message) LABEL(arp_process_message);
void midi_event_queue_and_flush(uint32_t unused, uint32_t message) LABEL(midi_event_queue_and_flush);

struct MidiClockTracker {
	uint32_t ppq;	/* clocks per beat; the arp tempo sets tick_us = 60000000 / (ppq * tempo) */
	uint32_t other4;
	uint8_t automatic;	/* 1 while MIDI Clock Mode is Auto and no clock has arrived */
	uint8_t running;	/* 1 after Start or Continue, 0 after Stop */
	uint32_t external;	/* 1: the tempo follows the incoming clock */
	uint8_t other16[8];
	uint64_t last_clock_us;	/* time of the last F8; 0.3 s later Auto mode takes its own tempo again */
	uint8_t other32[4];
	uint32_t position_scaled;	/* position * divisor after Song Position */
	uint32_t tick_us;	/* microseconds per tick, averaged over 12 clocks / divisor */
	uint64_t next_tick_us;	/* when the internal clock ticks next; Start and Continue set it to the time they come */
	uint8_t other56[4];
	uint32_t tempo_bpm;	/* arp tempo setting */
};

extern MidiClockTracker midi_clock;
void midi_realtime_handler(uint32_t message) LABEL(midi_realtime_handler);
struct PartRecord;
void midi_part_channel_message(PartRecord *part, uint32_t message) LABEL(midi_part_channel_message);
extern uint8_t midi_sysex_active;	/* 1 while a SysEx message is being collected */
extern uint16_t sysex_in_len;	/* length of the last complete SysEx message */
extern ByteTripletQueue din_event_queue;
void midi_in_and_panel_poll() LABEL(midi_in_and_panel_poll);
