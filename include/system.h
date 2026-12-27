/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdio.h>
#include <stdint.h>
#include "label.h"
#include "sysex.h"
#include "regs.h"
#include "ui.h"
#include "sound.h"
#include "dsp_link.h"
#include "storage.h"
#include "global_param.h"

struct GlobalBrightness {
	uint8_t other0[2];
	uint8_t lfo_leds;
	uint8_t other3;
};

struct GlobalSettings {
	uint8_t midi_channel;
	uint8_t other1;
	uint16_t other2[4];
	uint8_t velocity_curve;
	uint8_t other11;
	uint8_t other12;
	uint8_t control_receive;
	uint16_t other14;
	uint8_t midi_clock_send;
	uint8_t ctrl[8];                       // A, B, C, D, W, X, Y, Z
	uint8_t other25;
	uint16_t other26;
	uint8_t other28;
	uint8_t global_pc_filter;
	uint8_t mpe_enabled;
	uint8_t other31;
	uint16_t other32[4];
	uint8_t other40;
	uint8_t lfo_midisynced;
	uint8_t lfo_sync_bar;
	uint8_t other43;
	uint8_t multi_mode;
	uint8_t other45[3];
};

extern GlobalBrightness global_brightness;
extern GlobalSettings global_settings;

struct SsLoadSlots {
	uint16_t other0;
	int16_t temperature;
};

struct SsBrightness {
	uint8_t display;
	uint8_t leds;
	uint8_t lfo_leds;
};

struct SsTuneMisc {
	uint16_t master_tune;
	uint16_t other2[2];
};

extern SsLoadSlots ss_load_slots;
extern SsBrightness ss_brightness;
extern SsTuneMisc ss_master_tune;
extern int16_t autotune_vcf_values[16] __attribute__((aligned(4)));
extern int16_t vca_scale_values[16] __attribute__((aligned(4)));
extern uint8_t ss_instant_load;
extern uint16_t dsp_fw_version[2] __attribute__((aligned(4)));
