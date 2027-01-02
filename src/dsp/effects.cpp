/* The effects between the voices and the converters: parameters, modulation, levels. Carter, Grains, Hall,
   VocKeys and Water (carter.cpp, grains.cpp, tank.cpp, vocoder.cpp, water.cpp) are one stereo effect for all voices of a DSP. */
#include <math.h>
#include <string.h>
#include "../effect.h"
#include "carter.h"
#include "echo_ring.h"
#include "effects.h"
#include "fastmath.h"
#include "grains.h"
#include "load_meter.h"
#include "mod_sources.h"
#include "sample_format.h"
#include "send.h"
#include "tank.h"
#include "vocoder.h"
#include "voice.h"
#include "water.h"
#include "wavetable.h"

extern const float sound_amount_curve_bipolar[];

namespace {

constexpr int VOICES = 8, PARTS = 4, SENDERS = EFFECT_FIRST_VOICE;
constexpr int BLOCK = 16;
constexpr float KNOB_END = 127, AMOUNT_ONE = 128;	/* a full amount goes over the whole knob */
constexpr float KNOB_SMOOTHING = 0.06f;		/* of the way to the knob in a block: 7 ms */
constexpr float KNOB_NEAR = 0.06f;
constexpr float SEMITONES = 12, SAMPLE_RATE = 40000;

/* The effects as the XT has them. */
constexpr float TIME_FIRST = 10.124f;		/* samples at 0, a semitone longer with each step */
constexpr float WINDOW_HALF = 1024, WINDOW_STEP = 109, WINDOW_LEAST = 64, WINDOW_STEPS = 16;	/* Grains */
constexpr float CARTER_TIMES = 2;		/* the last tap is so much later than one echo */
constexpr float HALL_LATE = 32;	/* samples that the end of the ring moves */
constexpr float LINE_MIX = 64, TANK_MIX = 96;	/* the knob with all of the effect and all of the sound */

/* The analog filter of a voice: its pole for a cutoff of 0 to 1 and its resonance. */
constexpr float FILTER_MIDDLE = 1063.68f, FILTER_OCTAVES = 10.836f, FILTER_RESONANCE = 6.4f, FILTER_RESONANCE_MAX = 3.5f;
constexpr float OFFSET_PART = 1.0f / 64;	/* the mean of the input, 6 Hz: a Spiral would shift it to a tone */
/* One converter plays the echoes of six voices. A loud chord turns them down. The output waits for a block, 0.4 ms, so that the
   level is down when the peak comes. It stays down for 30 ms after the last peak that came near the end, so that it does not
   move with the wave of a low note, and then comes back by 20 dB in a second. The end is the loudest sample of a voice. */
constexpr float MASTER_SMOOTHING = 0.08f;	/* of the way to the master volume in a block: 5 ms */
constexpr float OUTPUT_MOST = 1, OUTPUT_RETURNS = 1.001f, OUTPUT_NEAR = 1.12f;
constexpr int OUTPUT_HOLD = 75;			/* blocks */
/* Three notes of these were far too much for the converter. */
constexpr float TRAP_LEVEL = 0.5f, VOCKEYS_LEVEL = 0.3f, WATER_LEVEL = 0.4f;
constexpr float DAC_FULL = 65535;		/* the code of an open amplifier */
constexpr int LEAVE_BLOCKS = 32;		/* an effect that ends or gives way to another fades in 13 ms */

struct Part {
	int8_t value[EFFECT_PARAMS];
	float knob[EFFECT_KNOBS];
};

struct Ram {
	Part part[PARTS];
	union {
		carter::State carter;
		grains::State grains;
		tank::State tank;
		vocoder::State vocoder;
		water::State water;
	} shared;
	send::Filter filter[SENDERS];
	float level[SENDERS];
	float mean, gain, master;
	float held[2][BLOCK], held_peak;	/* the output that waits */
	struct {
		float time, feedback, shift, damping, spread;
	} set;				/* the settings with their modulation, 0 to 127 */
	uint8_t stage[SENDERS];		/* of the amplifier envelope in the last block */
	uint8_t newest;			/* the voice whose sources move the settings */
	uint8_t owner;			/* the part whose effect plays */
	uint8_t type;			/* what played in the last block */
	bool shared_on;
	uint8_t hold;			/* blocks before the level of the output comes back */
	uint8_t leaving;		/* blocks that the old effect still fades */
	bool gone;			/* the voices are given back after them */
	bool filled;			/* the delay lines have only what this effect put there */
};
FEATURE_RAM Ram ram;

inline float limited(float v, float low, float high)
{
	return fminf(fmaxf(v, low), high);
}

/* What a source adds to its knob. */
inline float modulation(const Part &p, int voice, int mod)
{
	const int amount = p.value[mod + 1];

	return amount ? sound_amount_curve_bipolar[amount + EFFECT_CENTRE] * mod_sources[p.value[mod]].values[voice] * AMOUNT_ONE : 0;
}

/* A setting with its modulation, 0 to 127. */
inline float setting(const Part &p, int voice, int knob, int mod)
{
	return limited(p.knob[knob] + modulation(p, voice, mod), 0, KNOB_END);
}

inline float time(const Part &p, int voice)
{
	return p.knob[EFFECT_TIME] + modulation(p, voice, EFFECT_TIME_MOD1) + modulation(p, voice, EFFECT_TIME_MOD2);
}

void scale_block(uint16_t *block, float gain)
{
	constexpr int CENTRE = 0x7fff, GAIN_BITS = 15;
	const int whole = (int)(gain * (1 << GAIN_BITS));

	for (int i = 0; i < BLOCK; i++)
		block[i] = CENTRE + ((block[i] - CENTRE) * whole >> GAIN_BITS);
}

/* The amplifier code of a gain ends at DAC_FULL. master: what the master volume makes of a gain of 1. */
inline float heard(float gain, float scale, float master)
{
	const float code = gain * scale;

	return code * master > 1 ? 1 / master : code;
}

/* A voice into the input: with the levels of its amplifier, so that the effect hears its envelope and both its sides. Mix
   opens the effect up to a point and then takes the voice out. */
void voice_send(const Part &p, int voice, uint16_t *block, float *input)
{
	const bool line = ram.type != EFFECT_HALL;
	const float mix = setting(p, voice, EFFECT_MIX, EFFECT_MIX_MOD), both = line ? LINE_MIX : TANK_MIX;
	const float master = fmaxf(ram.master, 1 / DAC_FULL), scale = voice_vca_scale[voice];
	const float hz = FILTER_MIDDLE * fastpow2(FILTER_OCTAVES * (voice_dac_cutoff[voice] - 0.5f));
	const float resonance = fminf(voice_dac_res[voice] * FILTER_RESONANCE, FILTER_RESONANCE_MAX);
	const float level = fminf(mix * (1 / both), 1) *
		(heard(voice_vca_gain_left[voice], scale, master) + heard(voice_vca_gain_right[voice], scale, master));

	send::add(ram.filter[voice], send::filter_settings(hz, resonance), block, input, ram.level[voice], level);
	ram.level[voice] = level;
	if (mix > both)
		scale_block(block, (KNOB_END - mix) * (1 / (KNOB_END - both)));
}

inline float time_samples(float steps)
{
	return TIME_FIRST * fastpow2(steps * (1 / SEMITONES));
}

/* Half the way of a head: four octaves below the middle of the knob, straight on above it. */
inline float window_samples(float knob)
{
	return knob < 0 ? WINDOW_LEAST * fastpow2((knob + EFFECT_CENTRE) * (1 / WINDOW_STEPS)) : WINDOW_HALF + WINDOW_STEP * knob;
}

void shared_clear()
{
	uint16_t *const ring[tank::HALVES] = {reinterpret_cast<uint16_t *>(calib_fft_im),
		reinterpret_cast<uint16_t *>(curve_ram + echo::CURVE_FLOATS_USED)};

	ram.filled = true;
	if (ram.type == EFFECT_CARTER)
		carter::clear(ram.shared.carter);
	else if (ram.type == EFFECT_GRAINS)
		grains::clear(ram.shared.grains);
	else if (ram.type == EFFECT_HALL)
		tank::clear(ram.shared.tank, ring);
	else if (effect_place(ram.type) == EFFECT_PLACE_WATER)
		water::clear(ram.shared.water);
	else
		vocoder::clear(ram.shared.vocoder);
}

void shared_settings(const Part &p, int voice)
{
	ram.set = {limited(time(p, voice), 0, KNOB_END), setting(p, voice, EFFECT_FEEDBACK, EFFECT_FEEDBACK_MOD),
		setting(p, voice, EFFECT_SHIFT, EFFECT_SHIFT_MOD), setting(p, voice, EFFECT_DAMPING, EFFECT_DAMPING_MOD),
		setting(p, voice, EFFECT_SPREAD, EFFECT_SPREAD_MOD)};
}

/* Carrier: at its middle saws at the pitch of each voice, to the left the sound itself, to the right with saws an octave below. */
void vocoder_keys(const float *input, float (*out)[BLOCK])
{
	const auto &set = ram.set;
	const float carrier = (set.damping - EFFECT_CENTRE) * (1.0f / EFFECT_CENTRE);
	vocoder::Keys keys;

	static_assert(vocoder::VOICES == SENDERS, "the voices that sound");
	for (int voice = 0; voice < SENDERS; voice++) {
		keys.step[voice] = mdual_osc_voice[voice].freq_out_1 * (1 / SAMPLE_RATE);
		keys.level[voice] = ram.level[voice];
	}
	vocoder::run(ram.shared.vocoder, input, out, {set.time - EFFECT_CENTRE, set.feedback, set.shift - EFFECT_CENTRE,
		fmaxf(-carrier, 0), fmaxf(carrier, 0) * (1.0f * EFFECT_CENTRE / (EFFECT_CENTRE - 1)), set.spread}, keys);
}

void shared_effect(const float *input, float (*out)[BLOCK])
{
	uint16_t *const ring[tank::HALVES] = {reinterpret_cast<uint16_t *>(calib_fft_im),
		reinterpret_cast<uint16_t *>(curve_ram + echo::CURVE_FLOATS_USED)};
	const auto &set = ram.set;
	const float shift = set.shift - EFFECT_CENTRE, tone = set.damping - EFFECT_CENTRE;

	if (ram.type == EFFECT_CARTER)
		carter::run(ram.shared.carter, input, out,
			{time_samples(set.time) * CARTER_TIMES, set.feedback, set.shift, set.damping, set.spread});
	else if (ram.type == EFFECT_GRAINS)
		grains::run(ram.shared.grains, input, out, {time_samples(set.time), set.feedback,
			fastpow2(shift * (1 / SEMITONES)), set.damping, window_samples(set.spread - EFFECT_CENTRE)});
	else if (ram.type == EFFECT_HALL)
		tank::run(ram.shared.tank, ring, tank::hall, input, out, {set.time, set.feedback, set.shift, HALL_LATE, tone, set.spread});
	else if (effect_place(ram.type) == EFFECT_PLACE_WATER)
		water::run(ram.shared.water, input, out, {set.time, set.feedback - EFFECT_CENTRE, shift, set.damping, set.spread});
	else
		vocoder_keys(input, out);
}

/* Without the mean of the voices. */
void input_level(float *input)
{
	float sum = 0;

	for (int i = 0; i < BLOCK; i++)
		sum += input[i];
	ram.mean += (sum * (1.0f / BLOCK) - ram.mean) * OFFSET_PART;
	for (int i = 0; i < BLOCK; i++)
		input[i] -= ram.mean;
}

inline float effect_level(int type)
{
	return type == EFFECT_CARTER ? TRAP_LEVEL : type < EFFECT_OLD_VOCODER ? 1 :
		effect_place(type) == EFFECT_PLACE_WATER ? WATER_LEVEL : VOCKEYS_LEVEL;
}

/* Both sides to the converters of the last two voices, whose filters and amplifiers are open. The master volume is in the
   samples, for the amplifiers of the voices have an end. */
void shared_output(uint16_t (*blocks)[BLOCK], const float (*out)[BLOCK], float wanted)
{
	const float master = ram.master + (wanted - ram.master) * MASTER_SMOOTHING;
	float peak = 0;

	for (int side = 0; side < 2; side++)
		_Pragma("GCC unroll 4")
		for (int i = 0; i < BLOCK; i++)
			peak = fmaxf(peak, fabsf(out[side][i]));
	const float own = effect_level(ram.type);
	peak *= own;
	const float before = ram.gain, most = OUTPUT_MOST / fmaxf(fmaxf(peak, ram.held_peak) * master, OUTPUT_MOST / 2);
	if (most < before * OUTPUT_NEAR)
		ram.hold = OUTPUT_HOLD;
	else if (ram.hold)
		ram.hold--;
	ram.gain = fminf(fminf(ram.hold ? before : before * OUTPUT_RETURNS, 1), most);
	ram.held_peak = peak;
	const float from = before * ram.master, step = (ram.gain * master - from) * (1.0f / BLOCK);
	ram.master = master;
	for (int side = 0; side < 2; side++) {
		const int voice = EFFECT_LEFT_VOICE + side;
		float level = from;

		_Pragma("GCC unroll 4")
		for (int i = 0; i < BLOCK; i++) {
			level += step;
			blocks[voice][i] = (uint16_t)(uint32_t)(SAMPLE_CENTRE + limited(ram.held[side][i] * level, -OUTPUT_MOST, OUTPUT_MOST) * SAMPLE_SCALE);
			ram.held[side][i] = out[side][i] * own;
		}
		if (voice_state[voice].solo)
			continue;
		/* The converter gets the gain times the master volume. At 0 that would close the amplifier, and the first touch of the knob
		   would throw it open with a loud click. The least that keeps it open leaves the other voices at -90 dB or below. */
		if (voice_vca_scale[voice] * master_gain < 1)
			master_gain = 1 / fmaxf(voice_vca_scale[voice], 0.1f);
		const float open = DAC_FULL / fmaxf(voice_vca_scale[voice] * master_gain, 1);
		voice_dac_cutoff[voice] = 1;
		voice_dac_res[voice] = 0;
		voice_vca_gain_left[voice] = side == 0 ? open : 0;
		voice_vca_gain_right[voice] = side == 0 ? 0 : open;
	}
}

/* Nothing of the effect is left. notes: those on its voices end, as when an effect begins. */
void voices_back(bool notes)
{
	ram.gone = false;
	ram.leaving = 0;
	ram.type = EFFECT_OFF;
	ram.filled = false;
	ram.held_peak = 0;
	memset(ram.held, 0, sizeof ram.held);
	if (notes)
		for (int voice = EFFECT_FIRST_VOICE; voice < VOICES; voice++)
			adsr_voice[voice].state = 0;
}

void smooth_knobs()
{
	for (Part &p : ram.part) {
		if (p.value[EFFECT_TYPE] == EFFECT_OFF)
			continue;
		for (int i = EFFECT_TIME; i < EFFECT_KNOBS; i++) {
			const float to = p.value[i], left = to - p.knob[i];
			p.knob[i] = fabsf(left) < KNOB_NEAR ? to : p.knob[i] + left * KNOB_SMOOTHING;
		}
	}
}

}

void effects_init()
{
	ram.gain = 1;
}

static void effect_block(uint16_t (*blocks)[16])
{
	smooth_knobs();
	if (!ram.shared_on)
		return;
	const int type = ram.part[ram.owner].value[EFFECT_TYPE];
	const bool plays = type != EFFECT_OFF;
	bool other = plays && type != ram.type;
	float input[BLOCK] = {}, out[2][BLOCK];

	/* What rings goes out softly before another effect clears it, or before the voices play notes again. A note on one of
	   them ends it at once. */
	if (ram.gone && (adsr_voice[EFFECT_LEFT_VOICE].state > 0 || adsr_voice[EFFECT_RIGHT_VOICE].state > 0)) {
		ram.shared_on = false;
		voices_back(false);
		return;
	}
	if (other && ram.type != EFFECT_OFF && ram.filled && ram.leaving == 0)
		ram.leaving = LEAVE_BLOCKS;
	const bool fading = ram.leaving != 0;

	if (fading)
		other = false;
	if (other)
		ram.type = type;
	for (int voice = 0; voice < SENDERS; voice++) {
		const Part &p = ram.part[voice_state[voice].part];
		const int stage = adsr_voice[voice].state;

		/* The stages go down in number; only a new note goes up. */
		if (stage > ram.stage[voice] && voice_state[voice].part == ram.owner)
			ram.newest = voice;
		ram.stage[voice] = stage;
		/* The effect plays on the output of its part. A part on another output would lose its sound there to Mix and be
		   heard on this one: it stays as it is. */
		if (stage > 0 && !voice_state[voice].solo && p.value[EFFECT_TYPE] != EFFECT_OFF &&
		    voice_state[voice].aux_out == voice_state[EFFECT_LEFT_VOICE].aux_out)
			voice_send(p, voice, blocks[voice], input);
		else
			ram.level[voice] = 0;
	}
	/* After Off the last effect rings on, with its settings. */
	if (ram.type == EFFECT_OFF)
		return;
	if (plays && !fading)
		shared_settings(ram.part[ram.owner], ram.newest);
	if (!fading && (other || !ram.filled))
		shared_clear();
	if (fading)
		memset(input, 0, sizeof input);
	input_level(input);
	shared_effect(input, out);
	if (fading) {
		const float from = ram.leaving * (1.0f / LEAVE_BLOCKS), step = -1.0f / (LEAVE_BLOCKS * BLOCK);

		for (int side = 0; side < 2; side++)
			for (int i = 0; i < BLOCK; i++)
				out[side][i] *= from + step * (i + 1);
		if (--ram.leaving == 0)
			ram.filled = false;	/* the next block clears it, for the effect that follows */
	}
	shared_output(blocks, out, master_gain * (1 / DAC_FULL));
	if (ram.gone && ram.leaving == 0) {
		ram.shared_on = false;
		voices_back(false);
	}
}

void effects_run(uint16_t (*blocks)[16])
{
	effect_block(blocks);
	load_mark();
}

void effect_param_set(unsigned part, unsigned param, int8_t value)
{
	if (part >= PARTS || param >= EFFECT_PARAMS)
		return;
	const bool source = is_added_source(param) || (param >= EFFECT_KNOBS && param < EFFECT_SLOT_PARAMS && (param - EFFECT_KNOBS) % 2 == 0);
	Part &p = ram.part[part];

	if (source ? value < 0 || value >= MOD_SOURCES : value < -EFFECT_CENTRE)
		return;
	/* An effect starts with its values: the type comes after them. */
	if (param == EFFECT_TYPE && p.value[EFFECT_TYPE] == EFFECT_OFF)
		for (int i = EFFECT_TIME; i < EFFECT_KNOBS; i++)
			p.knob[i] = p.value[i];
	p.value[param] = value;
}

const int8_t *effect_values(unsigned part)
{
	return ram.part[part].value;
}

void effects_part_copy(unsigned from, unsigned to)
{
	ram.part[to] = ram.part[from];
}

void effect_voices_set(unsigned part, bool on)
{
	if (part < PARTS)
		ram.owner = part;
	if (on == (ram.shared_on && !ram.gone))
		return;
	/* A tail fades first (effects_run). */
	if (!on && ram.type != EFFECT_OFF && ram.filled) {
		ram.gone = true;
		ram.leaving = LEAVE_BLOCKS;
		return;
	}
	ram.shared_on = on;
	voices_back(true);
}

bool effect_voice(unsigned voice)
{
	return ram.shared_on && voice >= EFFECT_FIRST_VOICE;
}

void effect_ram_lost()
{
	ram.filled = false;
	ram.leaving = 0;	/* there is nothing left to fade */
}
