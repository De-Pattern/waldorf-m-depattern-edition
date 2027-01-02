/* The effect slot of a sound: its parameters in a part, in a slot of a bank file and on the way to the DSPs. */
#include <string.h>
#include "bank_files.h"
#include "effect_slot.h"
#include "host_constants.h"
#include "host_data.h"
#include "voice_spread.h"
#include "voices.h"

/* Time 26 ms, Feedback 90, and with Mix 64 all of the sound and all of a Spiral or Crystal. */
const EffectValues effect_defaults = {{EFFECT_OFF, 80, 90, EFFECT_CENTRE}};

int param_like(int param)
{
	unsigned n = effect_index(param);

	if (!is_effect_param(param))
		return param;
	if (param == SP_EFFECT_LOCK)
		return SP_DIGIVCF_ENABLED;	/* off, on */
	if (is_shape_param(param))
		return n == SHAPE_PUNCH ? SP_VCF_CUTOFF : is_added_source(n) ? SP_VCF_MOD2_SOURCE : SP_VCF_MOD2_AMOUNT;
	if (n < EFFECT_KNOBS)
		return SP_VCF_CUTOFF;
	return (n - EFFECT_KNOBS) % 2 ? SP_VCF_MOD2_AMOUNT : SP_VCF_MOD2_SOURCE;
}

int param_type(int param)
{
	return static_cast<int8_t>(sound_param_type_table[param_like(param) + 1]);
}

void sound_set_param_clamped(SoundRecord *sound, int32_t param, int32_t value)
{
	value = param_limited(param, value);
	/* The numbers of effects that are gone stay out of a sound: stored, they would be converted. */
	sound->params[param] = param == SP_EFFECT ? effect_at_place(effect_place(value)) : value;
}

int param_limited(int param, int value)
{
	const int32_t type = param_type(param);
	Range range = param_type_range(type);

	if (param == SP_EFFECT)
		range.max = EFFECT_TYPES - 1;
	if (param == SP_MMWMODE && mva_off)
		range.max = ENGINE_MODERN;
	return value < range.min ? range.min : value > range.max ? range.max : value;
}

/* ---- behind the sound in its slot ---- */

/* 1.11 and the releases before this one write a slot with whatever was behind the last sound. The check belongs to the
   238 parameters too, so that the effect of another sound is not taken. */
struct StoredEffect {
	uint32_t check;		/* of the parameters up to 0.11.2, which reads these sounds too */
	EffectValues effect;
	uint32_t rest_check;	/* of the others: the word that they are, and the check */
};

static uint32_t rest_check_of(const StoredEffect &stored)
{
	static_assert(EFFECT_PARAMS - EFFECT_PARAMS_BEFORE == sizeof(uint32_t), "one word");
	uint32_t rest;

	memcpy(&rest, &stored.effect.v[EFFECT_PARAMS_BEFORE], sizeof rest);
	return ~(rest ^ stored.check);
}

static StoredEffect &stored_effect(SoundSlot &slot)
{
	return *reinterpret_cast<StoredEffect *>(slot.unused);
}

static uint32_t check_of(const int16_t *params, const int8_t *values, int count)
{
	enum { SEED = 5381, FACTOR = 33 };	/* the string hash of D. J. Bernstein */
	uint32_t check = SEED;

	for (int i = 0; i < SOUND_PARAM_COUNT; i++)
		check = check * FACTOR ^ static_cast<uint16_t>(params[i]);
	for (int i = 0; i < count; i++)
		check = check * FACTOR ^ static_cast<uint8_t>(values[i]);
	return check;
}

/* The curves of the Tallent Edition 1.4.0 as ours: there one of each kind bends all four envelopes, by another law. */
static int curve_from_tallent(int curve)
{
	const int ours = curve > 0 ? curve / 4 : curve * 3 / 4;

	return ours < -EFFECT_CENTRE ? -EFFECT_CENTRE : ours;
}

/* Its modulation of Detune lies in four parameters that 1.11 does not use. There the amount counts 64ths of a semitone, here
   it goes with its square. */
static void detune_from_tallent(EffectValues &effect, const int16_t *params)
{
	enum { SQUARE = 64 };

	for (int i = 0; i < TALLENT_DETUNE_PARAMS; i += 2) {
		const int source = params[SP_TALLENT_DETUNE + i], amount = params[SP_TALLENT_DETUNE + i + 1], size = amount < 0 ? -amount : amount;
		int root = 0;

		if (source <= 0 || source > MOD_SOURCE_VOICE_SPREAD || size > SQUARE)
			continue;
		while (root < SQUARE - 1 && root * root < size * SQUARE)
			root++;
		effect.v[DETUNE1_MOD + i] = source;
		effect.v[DETUNE1_AMOUNT + i] = amount < 0 ? -root : root;
	}
}

void effect_from_stock(EffectValues &effect, const int16_t *params)
{
	effect = effect_defaults;
	detune_from_tallent(effect, params);
}

void effect_from_tallent(EffectValues &effect, const int16_t *params, int attack, int decay)
{
	enum { CRYSTAL = EFFECT_GRAINS, ROOM = 4 };
	int8_t *v = effect.v;

	memset(&v[EFFECT_SLOT_PARAMS], 0, EFFECT_PARAMS - EFFECT_SLOT_PARAMS);
	/* + is exponential there: an attack that starts slowly. */
	v[SHAPE_AMP_ATTACK] = v[SHAPE_FILTER_ATTACK] = curve_from_tallent(-attack);
	v[SHAPE_AMP_DECAY] = v[SHAPE_FILTER_DECAY] = curve_from_tallent(decay);
	v[SHAPE_WAVE] = v[SHAPE_FREE] = (decay - attack) / 4;
	detune_from_tallent(effect, params);
	if (v[EFFECT_TYPE] == EFFECT_HALL)
		return;
	if (v[EFFECT_TYPE] == ROOM)
		v[EFFECT_TYPE] = EFFECT_HALL;
	/* What has another meaning now: Shift and Chorus, and the Damping of a Crystal. */
	const bool crystal = v[EFFECT_TYPE] == CRYSTAL;

	v[crystal ? EFFECT_DAMPING : EFFECT_SHIFT] = 0;
	v[crystal ? EFFECT_DAMPING_MOD : EFFECT_SHIFT_MOD] = 0;
}

/* The Vocoder: its pitch was that of a note, now it lies on the notes. Water had the
   number of its bubbles where it has Shift. */
void effect_from_before(EffectValues &effect)
{
	int8_t *v = effect.v;

	if (v[EFFECT_TYPE] == EFFECT_OLD_VOCODER) {
		v[EFFECT_TYPE] = EFFECT_VOCKEYS;
		v[EFFECT_TIME] = EFFECT_CENTRE;
		v[EFFECT_DAMPING] = EFFECT_CENTRE;
	} else if (v[EFFECT_TYPE] == EFFECT_OLD_WATER) {
		v[EFFECT_TYPE] = EFFECT_WATER;
		v[EFFECT_FEEDBACK] = EFFECT_CENTRE;
		v[EFFECT_FEEDBACK_MOD + 1] = 0;
	}
}

void effect_read(const SoundSlot &slot, const int16_t *params, EffectValues &effect)
{
	const StoredEffect &stored = stored_effect(const_cast<SoundSlot &>(slot));

	for (const PartRecord &part : part_records)
		if (params == part.params) {
			effect = effect_heard(part);
			return;
		}
	effect = stored.effect;
	if (stored.check == check_of(params, effect.v, EFFECT_PARAMS_BEFORE)) {
		if (stored.rest_check != rest_check_of(stored))
			memset(&effect.v[EFFECT_PARAMS_BEFORE], 0, EFFECT_PARAMS - EFFECT_PARAMS_BEFORE);
		effect_from_before(effect);
		return;
	}
	if (stored.check == check_of(params, effect.v, EFFECT_SLOT_PARAMS)) {
		/* 1.4.0 has a check and two curves behind it. */
		enum { CURVES_CHECK = 24, CURVES = 28, CURVE_COUNT = 2 };
		EffectValues curves = {};
		uint32_t check;

		memcpy(&check, &effect.v[CURVES_CHECK], sizeof check);
		memcpy(curves.v, &effect.v[CURVES], CURVE_COUNT);
		if (check != check_of(params, curves.v, CURVE_COUNT))
			curves = {};
		effect_from_tallent(effect, params, curves.v[0], curves.v[1]);
	} else {
		effect_from_stock(effect, params);
	}
}

void effect_write(SoundSlot &slot, const int16_t *params, const EffectValues &effect)
{
	StoredEffect &stored = stored_effect(slot);

	stored.check = check_of(params, effect.v, EFFECT_PARAMS_BEFORE);
	stored.effect = effect;
	stored.rest_check = rest_check_of(stored);
}

void effect_store(SoundIo *io, int bank, const SoundRecord *sound)
{
	EffectValues effect;

	effect_read(io->record, sound->params, effect);
	for (const PartRecord &part : part_records)
		if (sound->params == part.params) {
			effect_edited(part);
			effect = effect_own(part);
		}
	sound_bank_ensure(io, bank);
	effect_write(io->record, sound->params, effect);
}

void effect_erase(SoundIo *io, int bank)
{
	stored_effect(io->record).check = 0;
	sound_bank_ensure(io, bank);
}

/* ---- in a part ---- */

FEATURE_RAM static EffectValues own_effects[PART_COUNT];

EffectValues effect_heard(const PartRecord &part)
{
	EffectValues effect;

	for (int i = 0; i < EFFECT_PARAMS; i++)
		effect.v[i] = part.params[effect_param(i)];
	return effect;
}

EffectValues &effect_own(const PartRecord &part)
{
	return own_effects[part.index];
}

void effect_edited(const PartRecord &part)
{
	const EffectValues heard = effect_heard(part);

	/* The lock is for the effect alone. */
	for (int i = part.params[SP_EFFECT_LOCK] ? EFFECT_SLOT_PARAMS : 0; i < EFFECT_PARAMS; i++)
		effect_own(part).v[i] = heard.v[i];
}

/* The type goes last: the DSPs then start an effect with its values. */
void effect_apply(PartRecord *part, const EffectValues &effect, int first)
{
	if (first == 0)
		effect_settings_forget();
	for (int i = EFFECT_PARAMS - 1; i >= first; i--)
		sound_set_param(part, effect_param(i), effect.v[i]);
}
