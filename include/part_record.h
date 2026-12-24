/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
constexpr int PART_COUNT = 4;
constexpr int SOUND_PARAM_COUNT = 238;
constexpr int SOUND_NAME_SIZE = 26;
constexpr int SOUND_NAME_LEN = 25;	/* characters of a name, without the NUL */

// A Sound: name and 238 signed halfword parameters (the record of a patch, 502 bytes).
struct SoundRecord {
	char name[SOUND_NAME_SIZE];
	int16_t params[SOUND_PARAM_COUNT];  // parameter N at 26 + 2 * N
};

static_assert(sizeof(SoundRecord) == 502, "sound record");

// A Sound, then the part's Multi fields.
struct PartRecord : SoundRecord {
	uint8_t other502[66];
	uint8_t voice;                     // allocated voice slot, 255 none
	uint8_t other569;
	uint16_t other570;
	uint8_t other572;
	uint8_t index;                     // the part's own number
	uint8_t enable;
	uint8_t midi_channel;
	uint8_t bank;
	uint8_t sound_slot;
	uint8_t other578;
	uint8_t aux_out;
	int16_t pan;
	uint8_t other582;
	uint8_t key_low;
	uint8_t key_high;
	uint8_t velocity_low;
	uint8_t velocity_high;
	uint8_t other587;
	uint16_t other588[2];
	uint8_t steal_mode;
	uint8_t voices;
	uint8_t other594;
	uint8_t lock_vcf;
	uint8_t filter_pitch_bend;
	uint8_t filter_mod_wheel;
	uint8_t filter_volume;
	uint8_t filter_pan;
	uint8_t filter_bank_select;
	uint8_t filter_program_change;
	uint8_t filter_channel_pressure;
	uint8_t filter_poly_pressure;
	uint8_t other604[8];
};

static_assert(sizeof(PartRecord) == 612, "part record");

/* Multi (part) field numbers of part_set_field. */
enum {
	MP_MIDI_CHANNEL = 0, MP_VOLUME = 1, MP_BANK = 2, MP_SOUND = 3, MP_ENABLE = 4, MP_AUX_OUT = 5,
	MP_PAN = 6, MP_PAN_MOD = 7, MP_KEY_LOW = 8, MP_KEY_HIGH = 9, MP_VELOCITY_LOW = 10,
	MP_VELOCITY_HIGH = 11, MP_TRANSPOSE = 12, MP_DETUNE = 13, MP_VELOCITY_CURVE = 14,
	MP_FILTER_BANK_SELECT = 15, MP_FILTER_PROGRAM_CHANGE = 16, MP_FILTER_PITCH_BEND = 17,
	MP_FILTER_MOD_WHEEL = 18, MP_FILTER_CHANNEL_PRESSURE = 19, MP_FILTER_POLY_PRESSURE = 20,
	MP_FILTER_VOLUME = 21, MP_FILTER_PAN = 22, MP_UNUSED = 23, MP_VOICE_STEAL = 24,
	MP_VOICE_TOTAL = 25, MP_LOCK_VCF = 26
};

constexpr uint8_t PART_FIELD_PAN = 1;

/* A pan of -64 to 63 for the DSP, which has its right end at 128. 1.11 sent 127 for R63, and the left output
   kept 1.6 % of the sound. */
constexpr int PAN_RIGHT_END = 63;

inline uint8_t pan_to_dsp(int pan) { return pan + 64 + (pan == PAN_RIGHT_END); }
extern PartRecord part_records[PART_COUNT];

// One per voice (8 with one DSP, 16 with two), 16 bytes.
struct alignas(4) VoiceObject {
	uint8_t other0[12];
	uint8_t dsp_port;    // 0 main, 1 expansion
	uint8_t local_index; // voice number on that DSP
	uint8_t other14[2];
};

static_assert(sizeof(VoiceObject) == 16, "voice object");
extern VoiceObject voice_objects[16];
