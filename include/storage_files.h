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
#include "host_data.h"
#include "storage_api.h"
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
struct GlobalsRec {
	uint8_t other0;
	uint8_t display_brightness;
	uint8_t leds_brightness;
	uint8_t popup_time;
	uint8_t midi_channel;
	uint8_t device_id;
	uint16_t master_tune;
	int16_t transpose;
	uint8_t velocity_curve;
	uint8_t midi_clock_mode;
	uint8_t control_send;
	uint8_t control_receive;
	uint8_t stereo_width;
	uint8_t arp_notes_out;
	uint8_t midi_clock_send;
	uint8_t ctrl[8];                /* A, B, C, D, W, X, Y, Z */
	uint8_t wt_load_slot;
	uint8_t wt_load_skip;
	uint8_t test_mode;
	uint8_t master_volume;
	int16_t vcf_tune[16];
	uint8_t serial_digits[11];
	uint8_t rnd[8];                 /* mod enable, LFO, ENV, OSC, WAV, MIX, VCF, VCA spreads */
	uint8_t instant_load;
	uint16_t transition_file;
	uint8_t transition_slot;
	int16_t vca_scale[16];
	uint8_t lfo_leds_brightness;
	uint8_t global_pc_filter;
	uint8_t rnd_def_middle;
	uint8_t mpe_enabled;
	uint8_t mpe_bendrange;
	uint8_t mpe_bend_override;
	uint8_t tt_note;
	uint16_t tt_freq_int;
	uint16_t tt_freq_frac;
	uint8_t tt_file_num;
	uint8_t mpe_master_pitchbend_add;
	uint8_t knobs_single;		/* 132: knob pickup, 0 Jump (also an older file) */
	uint8_t other133[145];
};

extern GlobalsRec globals_rec;

extern uint8_t serial_digits[11] __attribute__((aligned(1)));

int globals_save_with_progress(void) LABEL(globals_save_with_progress);
void sd_card_detect_and_init(void) LABEL(sd_card_detect_and_init);

constexpr int32_t SOUND_SLOT_SIZE = 1024;

constexpr int32_t SOUNDIO_PATH_SIZE = 10;

/* The first 64 bytes of a stored sound: the name, the valid flag and the parameter sum. Starts empty and
   marked valid. */
struct SoundHeader {
	char name[26];              /* NUL-terminated, up to SOUND_NAME_LEN characters */
	uint8_t valid;              /* 1 once stored */
	uint32_t sum;               /* sum of the SOUND_PARAM_COUNT parameters */
	uint8_t other32[32];
};

/* A sound as stored in "sbank%04i": SOUND_SLOT_SIZE bytes. */
struct SoundSlot : SoundHeader {
	int16_t params[SOUND_PARAM_COUNT];  /* SysEx parameter order */
	uint8_t unused[SOUND_SLOT_SIZE - 64 - 2 * SOUND_PARAM_COUNT];
};

static_assert(sizeof(SoundSlot) == SOUND_SLOT_SIZE, "sound slot size");
constexpr int32_t MULTI_SLOT_SIZE = 512;
constexpr int32_t MULTI_SLOT_HEADER_SIZE = 64;
constexpr int32_t MULTI_SLOT_PART_RECORDS = 8;
constexpr int32_t MULTI_SLOT_TAIL_SIZE = 192;

/* multi_rec (96 bytes): the boot default multi header and part record, and scratch for multibank copies. */
extern uint8_t multi_rec[96];

constexpr int32_t FS_NAME_TRANS_SIZE = 25;

constexpr int32_t TRANSFER_BLOCK_BYTES = 512;
extern char fs_name_buf_trans[FS_NAME_TRANS_SIZE];
extern char fs_name_buf_wt[16];
extern int16_t trans_read_buf[TRANSFER_BLOCK_BYTES / 2];
extern int16_t wt_read_buf[TRANSFER_BLOCK_BYTES / 2];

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
	uint8_t enable;
	uint8_t midi_channel;
	uint8_t bank;
	uint8_t sound;
	uint8_t key_low;
	uint8_t key_high;
	uint8_t velocity_low;
	uint8_t velocity_high;
	uint8_t velocity_curve;
	uint8_t reserved9;
	int16_t transpose;
	int16_t detune;
	uint8_t filter_bank_select;
	uint8_t volume;
	int16_t pan;
	uint8_t pan_mod;
	uint8_t aux_out;
	uint8_t filter_program_change;
	uint8_t filter_pitch_bend;
	uint8_t filter_mod_wheel;
	uint8_t filter_channel_pressure;
	uint8_t filter_poly_pressure;
	uint8_t filter_volume;
	uint8_t filter_pan;
	uint8_t reserved27;               /* no part field; written as 0 and read back ignored */
	uint8_t steal_mode;
	uint8_t voices;
	uint8_t lock_vcf;
	uint8_t reserved31;
};

/* The I/O buffer of the sound slot calls: the 1024-byte record, then the path string at +1088. */
struct SoundIo {
	SoundSlot record;
	uint32_t other1024[16];
	char path[SOUNDIO_PATH_SIZE];
};

/* The sound I/O buffer of the sound views, the SysEx handler and the bank copies. */
extern SoundIo sound_file_rec;
