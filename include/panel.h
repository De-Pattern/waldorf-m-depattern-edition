/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "display.h"
#include "pin.h"
#include "event_ring.h"
#include "delay.h"
constexpr uint32_t PANEL_IN_BYTES = 12;
constexpr uint32_t PANEL_LED_ROWS = 16;

union PanelInput {
	PanelInput() : words{ 0, 0, 0 } {}
	uint32_t words[PANEL_IN_BYTES / 4];
	uint8_t bytes[PANEL_IN_BYTES];
};

extern PanelInput panel_in;
extern uint8_t panel_led_rows[PANEL_LED_ROWS][PANEL_IN_BYTES];
extern mcu::Timer_Channel *panel_lfo_leds[2];	/* timer channels of the LFO1 and LFO2 LEDs */
void panel_led_set_level(uint32_t led, uint32_t on, uint32_t level) LABEL(panel_led_set_level);
void panel_led_shift_out(uint32_t value) LABEL(panel_led_shift_out);
void panel_scan_step() LABEL(panel_scan_step);

struct PanelMux {
	Pin address_pins[3];	/* the three address lines (PE13, PE14, PE15) */
	int32_t address;
	uint32_t other28[3];
};

extern PanelMux panel_mux;
void panel_mux_select(Pin *pins, uint32_t address) LABEL(panel_mux_select);

/* The pots: 20 records of 64 bytes, which 1.11 filtered in (panel_scan.cpp has its own there). */
constexpr uint32_t POT_SLOTS = 20;

struct PotSlot {
	uint32_t other0[16];
};

extern PotSlot panel_pot_slots[POT_SLOTS];

/* Encoder state of the quadrature decoder: 25 records of 24 bytes. */
constexpr uint32_t ENCODER_COUNT = 25;

struct EncoderConfig {
	uint16_t fast_ms;	/* a detent sooner than this after the previous one is accelerated */
	uint8_t slow_factor;	/* multiplier below fast_ms (slower) */
	uint16_t faster_ms;	/* below this the multiplier is fast_factor */
	uint8_t fast_factor;
	uint8_t steps_per_detent;
	uint16_t min_gap_ms;	/* a step sooner than this is folded into the pending count */
};

struct EncoderState {
	EncoderConfig *config;
	uint8_t phase;	/* previous two-bit quadrature phase */
	uint8_t other5[3];
	int32_t pending;	/* quadrature steps not yet making a detent */
	uint32_t last_step;
	uint32_t last_detent;
	uint32_t other20;
};

extern EncoderState panel_encoders[ENCODER_COUNT];

/* Debounce entry of a switch and the LED records. */
constexpr uint32_t SWITCH_COUNT = 40;

struct ButtonDebounce {
	uint8_t level;
	uint8_t other1[3];
	uint32_t tick;
};

extern ButtonDebounce panel_button_debounce[SWITCH_COUNT];
constexpr uint32_t PANEL_LED_COUNT = 28;

/* Every record starts at full level with a 500 ms blink period and a 50 ms timed blink. */
struct PanelLedRecord {
	uint32_t mode;	/* 0 off, 1 on, 2 blinking */
	uint8_t level;
	uint16_t period_ms;	/* blink period */
	uint8_t timed;	/* while set the opposite is shown until the expiry tick passes */
	uint32_t expiry;
};

constexpr uint32_t LED_MULTI = 20;	/* the Single/Multi encoder */
constexpr uint32_t LED_ON = 1, LED_BLINKING = 2;	/* PanelLedRecord::mode */
constexpr uint32_t LED_LFO1 = 25;	/* these two are PWM outputs, not in the scan */
constexpr uint32_t LED_LFO2 = 26;
extern PanelLedRecord button_led[PANEL_LED_COUNT];	/* one record per button LED */
