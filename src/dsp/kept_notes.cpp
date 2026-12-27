/* The notes that ring through a change of the sound. */
#include "kept_notes.h"
#include "../sound_change.h"
#include "dsp_link.h"
#include "dual_osc.h"
#include "effects.h"
#include "part_float_params.h"
#include "part_params.h"
#include "ram.h"
#include "sample_files.h"
#include "voice.h"
#include "wave_build.h"

enum { VOICES = 8, PARTS = 4, TRANSITION_ON = 1 };
/* Where an oscillator starts after a reset of the voices. */
static constexpr float RESET_PHASE = 127;

struct SampleRange {
	int16_t start;
	int16_t end;
	uint8_t unknown_4[4];    // UNKNOWN
};
extern SampleRange part_sample_range[8];
extern uint8_t part_aux_out[4];
extern int16_t part_pitch_bend[4], part_lfo_resync[4];
extern float part_lfo_aux[4];
extern uint16_t part_modsrc_ModWh[4], part_modsrc_AftTch[4];
extern uint8_t part_modsrc_SusPdl[4], part_modsrc_VolCtr[4], part_modsrc_PanCtr[4], part_modsrc_BrthCtr[4];
extern uint8_t part_modsrc_FootCtr[4], part_modsrc_ExprCtr[4], part_modsrc_CtrA[4], part_modsrc_CtrB[4];
extern uint8_t part_modsrc_CtrC[4], part_modsrc_CtrD[4], part_modsrc_CtrW[4], part_modsrc_CtrX[4];
extern uint8_t part_modsrc_CtrY[4], part_modsrc_CtrZ[4];
/* Values that 1.11 smooths for each voice. */
extern float dsp_voice_vcf_env_velocity[8], dsp_voice_vcf_env_amount[8], dsp_voice_vcf_resonance[8], dsp_voice_vcf_cutoff[8];
extern float dsp_voice_mix_osc1[8], dsp_voice_mix_osc2[8], dsp_voice_mix_ringmod[8];

FEATURE_RAM static struct {
	uint32_t since[PARTS];	/* the millisecond of the change */
	uint8_t home[VOICES];	/* 1 + the part of a voice whose note is kept in another one */
	uint8_t of[PARTS];	/* 1 + the part whose old sound is in this one */
	uint8_t spare;		/* a bit for each part that the unit does not use */
} kept;

static bool rings(unsigned voice) { return adsr_voice[voice].state > 0; }

static bool part_rings(unsigned part)
{
	for (unsigned voice = 0; voice < VOICES; voice++)
		if (voice_state[voice].part == part && rings(voice))
			return true;
	return false;
}

bool note_kept(unsigned voice)
{
	return kept.home[voice] != 0 && rings(voice);
}

unsigned voice_home(unsigned voice)
{
	return kept.home[voice] ? kept.home[voice] - 1 : voice_state[voice].part;
}

bool plays_transition(unsigned part)
{
	return part_params[part].mode == MDualOsc::ENGINE_CLASSIC && part_params[part].transition_enable == TRANSITION_ON;
}

bool kept_transition(unsigned part)
{
	return kept.of[part] != 0 && plays_transition(part) && part_rings(part);
}

bool needs_transition(unsigned part)
{
	return plays_transition(part) && (!(kept.spare >> part & 1) || part_rings(part));
}

void voice_stop(unsigned voice)
{
	voice_note_off(voice, 0);
	adsr_voice[voice].set_stage(0);
	mdual_osc_voice[voice].reset_phase1(RESET_PHASE);
	mdual_osc_voice[voice].reset_phase2(RESET_PHASE);
}

static void wave_bases_set(unsigned voice)
{
	const unsigned part = voice_state[voice].part;

	mdual_osc_voice[voice].set_wave_bases(reinterpret_cast<const uint8_t *>(part_wave_buf_osc1[part]),
		reinterpret_cast<const uint8_t *>(part_wave_buf_osc2[part]));
}

void voice_go_home(unsigned voice)
{
	if (kept.home[voice] == 0)
		return;
	const unsigned part = kept.home[voice] - 1;
	const float *values = part_float_params[part];
	VoiceState &v = voice_state[voice];

	kept.home[voice] = 0;
	own_waves_end(voice);
	v.part = part;
	v.render_path = part_params[part].mode;
	mdual_osc_voice[voice].set_engine(v.render_path);
	wave_bases_set(voice);
	if (v.aux_out != part_aux_out[part]) {
		v.aux_out = part_aux_out[part];
		voice_state_shift_out();
	}
	dsp_voice_vcf_env_velocity[voice] = values[SF_VCF_ENV_VELOCITY];
	dsp_voice_vcf_env_amount[voice] = values[SF_VCF_ENV_AMOUNT];
	dsp_voice_vcf_resonance[voice] = values[SF_VCF_RESONANCE];
	dsp_voice_vcf_cutoff[voice] = values[SF_VCF_CUTOFF];
	dsp_voice_mix_osc1[voice] = values[SF_MIX_OSC1_LEVEL];
	dsp_voice_mix_osc2[voice] = values[SF_MIX_OSC2_LEVEL];
	dsp_voice_mix_ringmod[voice] = values[SF_MIX_RINGMOD_LEVEL];
}

void voice_give(unsigned voice, unsigned part)
{
	if (part >= PARTS)
		return;
	if (voice_home(voice) != part)
		voice_stop(voice);
	kept.home[voice] = part + 1;
	voice_go_home(voice);
}

void kept_notes_end()
{
	for (unsigned voice = 0; voice < VOICES; voice++)
		if (!rings(voice))
			voice_go_home(voice);
}

void kept_notes_forget()
{
	for (unsigned voice = 0; voice < VOICES; voice++)
		voice_go_home(voice);
	for (uint8_t &of : kept.of)
		of = 0;
}

static void part_stop(unsigned part)
{
	for (unsigned voice = 0; voice < VOICES; voice++)
		if (voice_state[voice].part == part)
			voice_stop(voice);
}

/* All that the voices of a part read. */
static void part_copy(unsigned from, unsigned to)
{
	uint8_t *const bytes[] = {
		part_modsrc_SusPdl, part_modsrc_VolCtr, part_modsrc_PanCtr, part_modsrc_BrthCtr, part_modsrc_FootCtr,
		part_modsrc_ExprCtr, part_modsrc_CtrA, part_modsrc_CtrB, part_modsrc_CtrC, part_modsrc_CtrD, part_modsrc_CtrW,
		part_modsrc_CtrX, part_modsrc_CtrY, part_modsrc_CtrZ, part_aux_out,
	};

	for (uint8_t *each : bytes)
		each[to] = each[from];
	part_modsrc_ModWh[to] = part_modsrc_ModWh[from];
	part_modsrc_AftTch[to] = part_modsrc_AftTch[from];
	part_pitch_bend[to] = part_pitch_bend[from];
	part_lfo_resync[to] = part_lfo_resync[from];
	part_lfo_aux[to] = part_lfo_aux[from];
	part_sample_range[to] = part_sample_range[from];
	part_params[to] = part_params[from];
	dsp_part_mix[to] = dsp_part_mix[from];
	dsp_part_multi[to] = dsp_part_multi[from];
	words_copy(reinterpret_cast<uint32_t *>(part_float_params[to]), reinterpret_cast<uint32_t *>(part_float_params[from]),
		sizeof part_float_params[0]);
	words_copy(reinterpret_cast<uint32_t *>(velocity_curve[to]), reinterpret_cast<uint32_t *>(velocity_curve[from]),
		sizeof velocity_curve[0]);
	effects_part_copy(from, to);
}

/* The notes of a part and their sound go to another part. The voices without a note stay. */
static void notes_move(unsigned from, unsigned to)
{
	const unsigned home = kept.of[from] ? kept.of[from] : from + 1;

	if (plays_transition(from))
		transition_copy(from, to);
	part_copy(from, to);
	classic_swap(from, to);
	kept.of[to] = home;
	kept.since[to] = kept.of[from] ? kept.since[from] : uwTick;
	for (unsigned voice = 0; voice < VOICES; voice++)
		if (voice_state[voice].part == from && rings(voice)) {
			kept.home[voice] = home;
			voice_state[voice].part = to;
		} else {
			wave_bases_set(voice);
		}
}

/* A part without notes, or else the one with the oldest, which end. */
static int room_find(unsigned spare)
{
	int oldest = -1;

	for (unsigned part = 0; part < PARTS; part++) {
		if (!(spare >> part & 1))
			continue;
		if (!part_rings(part))
			return part;
		if (oldest < 0 || static_cast<int32_t>(kept.since[part] - kept.since[oldest]) < 0)
			oldest = part;
	}
	if (oldest >= 0)
		part_stop(oldest);
	return oldest;
}

void sound_change(unsigned part, unsigned how, unsigned spare_parts)
{
	if (part >= PARTS)
		return;
	kept.spare = spare_parts & ~(1u << part);
	if (how == PARTS_UNUSED)
		return;
	kept_notes_end();
	const int room = how == NOTES_KEEP && part_rings(part) ? room_find(kept.spare) : -1;

	kept_notes_end();
	if (room >= 0)
		notes_move(part, room);
	else
		part_stop(part);
}

void transition_end(unsigned part)
{
	if (!plays_transition(part) || kept_transition(part))
		return;
	part_stop(part);
	transition_lost(part);
}

void kept_transitions_leave(uint32_t slots)
{
	for (unsigned part = 0; part < PARTS; part++) {
		if (!(slots >> part & 1) || !kept_transition(part))
			continue;
		const unsigned room = room_find((kept.spare & ~slots) | 1u << part);

		if (room != part)
			notes_move(part, room);
	}
}

void kept_notes_follow(uint8_t type, uint8_t part, uint8_t second, uint8_t third)
{
	for (unsigned room = 0; room < PARTS; room++)
		if (kept.of[room] == part + 1 && room != part && part_rings(room))
			dsp_cmd_dispatch(type, room, second, third);
}
