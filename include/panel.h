/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "display.h"
#include "pin.h"
#include "event_ring.h"
#include "delay.h"
void panel_led_set_level(uint32_t led, uint32_t on, uint32_t level) LABEL(panel_led_set_level);
constexpr uint32_t PANEL_LED_COUNT = 28;

/* Every record starts at full level with a 500 ms blink period and a 50 ms timed blink. */
struct PanelLedRecord {
	uint32_t mode;	/* 0 off, 1 on, 2 blinking */
	uint8_t level;
	uint8_t other5;
	uint16_t other6;
	uint32_t other8[2];
};

constexpr uint32_t LED_MULTI = 20;	/* the Single/Multi encoder */
constexpr uint32_t LED_ON = 1, LED_BLINKING = 2;	/* PanelLedRecord::mode */
constexpr uint32_t LED_LFO1 = 25;	/* these two are PWM outputs, not in the scan */
constexpr uint32_t LED_LFO2 = 26;
extern PanelLedRecord button_led[PANEL_LED_COUNT];	/* one record per button LED */
