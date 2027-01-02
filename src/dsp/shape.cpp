/* Punch and curves of the envelopes, and Detune as a modulation destination.
   1.11 moves each envelope once a block, 2500 times a second: the attack, decay and release of the VCA and VCF envelopes take a
   part of the distance that is left, the segments of Wave and Free are straight lines. Here only the result is bent, from the
   way that a stage has gone, so times, loops and the end of a voice stay as they are. */
#include "shape.h"
#include <math.h>
#include <stddef.h>
#include "../effect.h"
#include "dsp_feature.h"
#include "effects.h"
#include "fastmath.h"
#include "mod_sources.h"
#include "voice.h"

extern const float sound_amount_curve_bipolar[];

/* What 1.11 keeps of an envelope. */
struct EnvelopeState {		/* of the VCA */
	uint32_t table;
	float level, left;		/* left: of an attack, 1 - level */
	int stage;
	float attack, decay, release, sustain_reached;
	float to_attack, to_decay, sustain, to_release;
	uint32_t other48[2];
};
struct FilterEnvelopeState {	/* of the VCF: another class, with a delay before the attack */
	uint32_t table;
	float level, delay_left, left;
	int stage;			/* half of the numbers above */
	float attack, decay, release, sustain_reached;
	float to_delay, to_attack, to_decay, sustain, to_release;
	uint32_t other56[2];
};
struct WaveEnvelopeState {
	uint32_t table;
	float level;
	uint16_t end, other10;		/* the stages up to here run */
	float speeds[8], levels[8];
	uint16_t stage, other78;
	float speed, target;
	uint32_t other88[4];
};
struct FreeEnvelopeState {
	uint32_t table;
	float level;
	int end;
	float speeds[4], levels[4];
	int stage;
	float speed, target;
	uint32_t other56[6];
};
/* Both LFOs of a voice. */
struct LfoState {
	uint8_t other0[14];
	int16_t shape1;
	uint8_t other16[20];
	float symmetry1;
	uint8_t other40[10];
	int16_t shape2;
	uint8_t other52[16];
	float symmetry2;
};
static_assert(offsetof(LfoState, symmetry1) == 36 && offsetof(LfoState, shape2) == 50 && offsetof(LfoState, symmetry2) == 68, "as 1.11 has them");
static_assert(sizeof(EnvelopeState) == 56 && sizeof(FilterEnvelopeState) == 64, "as 1.11 has them");
static_assert(sizeof(WaveEnvelopeState) == 104 && sizeof(FreeEnvelopeState) == 80, "as 1.11 has them");

extern EnvelopeState env_amp[8];
extern FilterEnvelopeState env_filter[8];
extern WaveEnvelopeState env_wave[8];
extern FreeEnvelopeState env_free[8];
extern float env_out_amp[8], env_out_filter[8], env_out_wave[8], env_out_free[8];

namespace {

constexpr int VOICES = 8;
/* As the envelope of the VCA counts them. The delay of the filter would be 64. */
enum { STAGE_RELEASE = 4, STAGE_SUSTAIN = 8, STAGE_DECAY = 16, STAGE_ATTACK = 32 };
constexpr float CURVE_OCTAVE = 1 / 10.5f;	/* a curve of 63 bends by 6 octaves, almost to a step */
constexpr float NOWHERE = -1000;		/* no level of an envelope */
constexpr float NEAR = 1e-4f, ATTACK_END = 0.99f;
constexpr float QUICKEST = 0.25f;		/* an attack of 0 leaves 0.2 in a block, one of 1 a half */
constexpr float PUNCH_BLOCKS = 125.0f / (127 * 127);	/* 50 ms at the end, 12 ms in the middle */
constexpr float DETUNE_OCTAVES = 1.0f / 12;	/* a full amount: the way of the knob, a semitone */

struct Way {		/* a stage, from where it began */
	float raw, out;		/* the level of 1.11 there, and the one heard */
	float last_raw, last_out;
};
struct Adsr : Way {
	int stage;
	float hold;		/* blocks */
};
struct Segments : Way {
	int stage;
	float target;
	bool runs;
};
FEATURE_RAM struct {
	Adsr amp[VOICES], filter[VOICES];
	Segments wave[VOICES], free[VOICES];
	bool bends[VOICES];		/* the voice had a punch or a curve in the last block */
} ram;

/* 0 to 1 on a bent way: above the straight one for a k below 1. */
inline float bent(float x, float k)
{
	return x <= 0 ? 0 : x >= 1 ? 1 : x / (x + (1 - x) * k);
}

inline float bend_of(int curve)
{
	return fastpow2((float)-curve * CURVE_OCTAVE);
}

/* x bent by a curve. Most sounds with PUNCH have none, and a voice comes here for each envelope in each block. */
inline float curved(float x, int curve)
{
	return curve != 0 ? bent(x, bend_of(curve)) : x <= 0 ? 0 : x >= 1 ? 1 : x;
}

inline void begin(Way &w, float raw)
{
	w.out = fabsf(raw - w.last_raw) < NEAR ? w.last_out : raw;
	w.raw = raw;
}

inline void end(Way &w, float raw, float &out, float heard)
{
	w.last_raw = raw;
	w.last_out = heard;
	out = heard;
}

template <typename State>
void shape_adsr(Adsr &a, State &e, const int stage, float &out, int punch, int rise, int fall)
{
	const float level = e.level;
	float heard = out;

	if ((punch | rise | fall) == 0 && a.hold <= 0) {
		a.stage = stage;
		a.last_raw = a.last_out = a.raw = a.out = out;
		return;
	}
	if (stage == STAGE_ATTACK) {
		const float from = 1 - (1 - level) / fmaxf(e.attack, NEAR);

		a.hold = (float)(punch * punch) * PUNCH_BLOCKS;
		if (a.stage != stage || level < a.last_raw)
			begin(a, fmaxf(from, 0));
		if (punch != 0 && e.attack < QUICKEST) {
			/* Attack 0 opens at once, not in three steps. */
			e.left = 0;
			heard = 1;
		} else {
			/* 1.11 ends an attack at 0.99. A bent one has to be at the top by then, or it would jump. */
			const float top = rise != 0 ? ATTACK_END : 1;

			heard = a.raw < top ? a.out + (1 - a.out) * curved((level - a.raw) / (top - a.raw), rise) : level;
		}
	} else if (stage == STAGE_DECAY || stage == STAGE_SUSTAIN) {
		if (a.hold > 0) {
			a.hold -= 1;
			if (stage == STAGE_DECAY)
				e.level = 1;
			a.stage = stage;
			end(a, e.level, out, 1);
			return;
		}
		if (stage == STAGE_DECAY && e.sustain < 1)
			heard = e.sustain + (1 - e.sustain) * curved((level - e.sustain) / (1 - e.sustain), -fall);
	} else if (stage == STAGE_RELEASE) {
		if (a.stage != stage) {
			/* The first step is gone already. */
			a.raw = level / fmaxf(e.release, NEAR);
			a.out = a.last_out;
			a.hold = 0;
		}
		heard = a.raw > 0 ? a.out * curved(level / a.raw, -fall) : 0;
	} else {
		a.hold = 0;
	}
	a.stage = stage;
	end(a, level, out, heard);
}

/* Without a curve the level stays, and a curve that comes later begins where the envelope then is. */
inline void forget(Segments &s)
{
	s.runs = false;
	s.last_raw = NOWHERE;
}

void shape_segments(Segments &s, float &out, int stage, bool runs, float speed, float target, int curve)
{
	const float level = out;
	float heard = level;

	if (curve != 0 && runs) {
		const bool next = stage != s.stage || target != s.target || !s.runs;

		if (next || fabsf(level - speed - s.last_raw) > NEAR) {
			/* At the end of a segment the level stands on its target. After a jump it has gone a step. */
			const bool arrived = s.runs && next && level == s.target;

			if (arrived)
				s.raw = s.out = level;
			else
				begin(s, level - speed);
		}
		const float way = target - s.raw;

		if (fabsf(way) > NEAR)
			heard = s.out + (target - s.out) * bent((level - s.raw) / way, bend_of(curve));
	}
	s.stage = stage;
	s.target = target;
	s.runs = runs;
	end(s, level, out, heard);
}

}

void shape_envelopes(int voice)
{
	const int8_t *p = effect_values(voice_state[voice].part);
	const int punch = p[SHAPE_PUNCH];
	const int any = p[SHAPE_PUNCH] | p[SHAPE_AMP_ATTACK] | p[SHAPE_AMP_DECAY] | p[SHAPE_FILTER_ATTACK] | p[SHAPE_FILTER_DECAY] |
			p[SHAPE_WAVE] | p[SHAPE_FREE];
	if (any == 0 && !ram.bends[voice])
		return;
	if (!ram.bends[voice]) {
		/* From here on, whatever the envelopes are doing. */
		ram.amp[voice] = {};
		ram.filter[voice] = {};
		ram.wave[voice] = {};
		ram.free[voice] = {};
		ram.amp[voice].stage = env_amp[voice].stage;
		ram.filter[voice].stage = 2 * env_filter[voice].stage;
		ram.amp[voice].raw = ram.amp[voice].out = ram.amp[voice].last_raw = ram.amp[voice].last_out = env_out_amp[voice];
		ram.filter[voice].raw = ram.filter[voice].out = ram.filter[voice].last_raw = ram.filter[voice].last_out = env_out_filter[voice];
	}
	ram.bends[voice] = any != 0 || ram.amp[voice].hold > 0 || ram.filter[voice].hold > 0;

	const WaveEnvelopeState &w = env_wave[voice];
	const FreeEnvelopeState &f = env_free[voice];

	shape_adsr(ram.amp[voice], env_amp[voice], env_amp[voice].stage, env_out_amp[voice], punch, p[SHAPE_AMP_ATTACK], p[SHAPE_AMP_DECAY]);
	shape_adsr(ram.filter[voice], env_filter[voice], 2 * env_filter[voice].stage, env_out_filter[voice], punch,
		p[SHAPE_FILTER_ATTACK], p[SHAPE_FILTER_DECAY]);
	if (p[SHAPE_WAVE] != 0)
		shape_segments(ram.wave[voice], env_out_wave[voice], w.stage, w.stage < w.end, w.speed, w.target, p[SHAPE_WAVE]);
	else
		forget(ram.wave[voice]);
	if (p[SHAPE_FREE] != 0)
		shape_segments(ram.free[voice], env_out_free[voice], f.stage, f.stage < f.end, f.speed, f.target, p[SHAPE_FREE]);
	else
		forget(ram.free[voice]);
}

void shape_detune(int voice)
{
	const int8_t *p = effect_values(voice_state[voice].part);
	MDualOsc &osc = mdual_osc_voice[voice];

	for (int i = 0; i < 2; i++) {
		const int source = p[DETUNE1_MOD + 2 * i], amount = p[DETUNE1_MOD + 2 * i + 1];

		if (source == 0 || amount == 0)
			continue;
		osc.pitch[i] *= fastpow2(sound_amount_curve_bipolar[amount + EFFECT_CENTRE] * mod_sources[source].values[voice] * DETUNE_OCTAVES);
	}
}

/* 1.11 counts a symmetry from 1 to 127, in steps of its own for each shape. */
static void symmetry_move(float &symmetry, int shape, const int8_t *mod, int voice)
{
	enum { LOWEST = 1, HIGHEST = 127 };
	static const struct { float from, step; } laws[] = {{-1, 1.0f / 64}, {0.01f, 0.00765625f}, {0.05f, 0.00703125f}};
	const int source = mod[0], amount = mod[1];

	if (source == 0 || amount == 0)
		return;
	const auto &law = laws[shape == 1 || shape == 2 ? shape : 0];
	const float low = law.from + LOWEST * law.step, high = law.from + HIGHEST * law.step;
	const float moved = symmetry + sound_amount_curve_bipolar[amount + EFFECT_CENTRE] * mod_sources[source].values[voice] * (high - low);

	symmetry = moved > low ? moved < high ? moved : high : low;
}

void shape_symmetry(LfoState *lfos, int voice)
{
	const int8_t *p = effect_values(voice_state[voice].part);

	symmetry_move(lfos->symmetry1, lfos->shape1, &p[LFO1_SYMMETRY_MOD], voice);
	symmetry_move(lfos->symmetry2, lfos->shape2, &p[LFO2_SYMMETRY_MOD], voice);
}
