/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include <string.h>
#include "label.h"
#include "storage.h"
#include "ram.h"
#include "ui.h"
#include "sound.h"
#include "part_record.h"
#include "dsp_link.h"
#include "transfer.h"
#include "host_data.h"
#include "storage_api.h"
#include "dfuse.h"
#include "global_param.h"
#include "lfo_led.h"
#include "event_ring.h"
#include "qspi_command.h"
#include "delay.h"
#include "FreeRTOS.h"
#include "task.h"

constexpr int32_t TUNING_PATH_SIZE = 22;

constexpr int32_t TUNING_LINE_SIZE = 15;
constexpr int32_t MIDI_NOTE_COUNT = 128;

uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t length) LABEL(crc32_update);

/* The "globalsset" file, by field; each is the Global parameter of the same name. */
/* The settings record starts at the factory settings. */
struct alignas(2) GlobalsRec {
	uint8_t other0[132];
	uint8_t knobs_single;		/* 132: knob pickup, 0 Jump (also an older file) */
	uint8_t knobs_multi;
	uint8_t standby_minutes;	/* 134: 0 off (also an older file) */
	uint8_t other135[143];
};

extern GlobalsRec globals_rec;

extern uint8_t serial_digits[11] __attribute__((aligned(1)));

int globals_save_with_progress(void) LABEL(globals_save_with_progress);
constexpr int32_t SOUNDIO_PATH_SIZE = 10;

/* The first 64 bytes of a stored sound: the name, the valid flag and the parameter sum. Starts empty and
   marked valid. */
struct alignas(4) SoundHeader {
	char name[26];              /* NUL-terminated, up to SOUND_NAME_LEN characters */
	uint8_t other26[38];
};

struct SoundSlot : SoundHeader {
	int16_t params[SOUND_PARAM_COUNT];  /* SysEx parameter order */
	uint8_t other540[484];
};

constexpr int32_t MULTI_SLOT_HEADER_SIZE = 64;

/* multi_rec (96 bytes): the boot default multi header and part record, and scratch for multibank copies. */
extern uint8_t multi_rec[96];

constexpr int32_t USER_WAVETABLE_FIRST = 96;

constexpr int32_t MULTI_DEFAULT_CHANNEL = 1;
constexpr int32_t MULTI_DEFAULT_KEY_LOW = 1;
constexpr int32_t MULTI_DEFAULT_KEY_HIGH = 108;
constexpr int32_t MULTI_DEFAULT_VELOCITY_LOW = 1;
constexpr int32_t MULTI_DEFAULT_VELOCITY_HIGH = 127;
constexpr int32_t MULTI_DEFAULT_VOLUME = 100;
constexpr int32_t MULTI_SLOT_NAME = 1;

/* A part record inside a multisbank slot. */
struct MultiSlotPart {
	uint8_t other0;
	uint8_t midi_channel;
	uint8_t other2;
	uint8_t sound;
	uint8_t key_low;
	uint8_t key_high;
	uint8_t velocity_low;
	uint8_t velocity_high;
	uint16_t other8[3];
	uint8_t other14;
	uint8_t volume;
	uint16_t other16;
	uint8_t pan_mod;
	uint8_t other19;
	uint16_t other20[4];
	uint8_t steal_mode;
	uint8_t voices;
	uint16_t other30;
};

/* The I/O buffer of the sound slot calls: the 1024-byte record, then the path string at +1088. */
struct SoundIo {
	SoundSlot record;
	uint32_t other1024[16];
	char path[SOUNDIO_PATH_SIZE];
};

/* The sound I/O buffer of the sound views, the SysEx handler and the bank copies. */
extern SoundIo sound_file_rec;
