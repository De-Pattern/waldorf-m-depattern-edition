/* The effect slot of a sound: its parameters in a part, in a slot of a bank file and on the way to the DSPs. */
#include <string.h>
#include "bank_files.h"
#include "effect_slot.h"
#include "host_constants.h"
#include "host_data.h"
#include "voices.h"

/* Time 26 ms, Feedback 90, and with Mix 64 all of the sound and all of a Spiral or Crystal. */
const EffectValues effect_defaults = {{EFFECT_OFF, 80, 90, EFFECT_CENTRE}};

int param_like(int param)
{
	unsigned n = param - SP_EFFECT;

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
	sound->params[param] = param_limited(param, value);
}

int param_limited(int param, int value)
{
	const int32_t type = param_type(param);
	Range range = param_type_range(type);

	if (param == SP_EFFECT)
		range.max = EFFECT_TYPES - 1;
	return value < range.min ? range.min : value > range.max ? range.max : value;
}

/* ---- behind the sound in its slot ---- */

/* 1.11 and the releases before this one write a slot with whatever was behind the last sound. The check belongs to the
   238 parameters too, so that the effect of another sound is not taken. */
struct StoredEffect {
	uint32_t check;
	EffectValues effect;
};

static StoredEffect &stored_effect(SoundSlot &slot)
{
	return *reinterpret_cast<StoredEffect *>(slot.unused);
}

static uint32_t check_of(const int16_t *params, const EffectValues &effect, int count = EFFECT_PARAMS)
{
	enum { SEED = 5381, FACTOR = 33 };	/* the string hash of D. J. Bernstein */
	uint32_t check = SEED;

	for (int i = 0; i < SOUND_PARAM_COUNT; i++)
		check = check * FACTOR ^ static_cast<uint16_t>(params[i]);
	for (int i = 0; i < count; i++)
		check = check * FACTOR ^ static_cast<uint8_t>(effect.v[i]);
	return check;
}

void effect_from_tallent(EffectValues &effect)
{
	enum { CRYSTAL = EFFECT_GRAINS, ROOM = EFFECT_VOCODER };
	int8_t *v = effect.v;

	memset(&v[EFFECT_SLOT_PARAMS], 0, EFFECT_PARAMS - EFFECT_SLOT_PARAMS);
	if (v[EFFECT_TYPE] == EFFECT_HALL)
		return;
	if (v[EFFECT_TYPE] == ROOM)
		v[EFFECT_TYPE] = EFFECT_HALL;
	/* What has another meaning now: Shift and Chorus, and the Damping of a Crystal. */
	const bool crystal = v[EFFECT_TYPE] == CRYSTAL;

	v[crystal ? EFFECT_DAMPING : EFFECT_SHIFT] = 0;
	v[crystal ? EFFECT_DAMPING_MOD : EFFECT_SHIFT_MOD] = 0;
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
	if (stored.check == check_of(params, effect))
		return;
	if (stored.check == check_of(params, effect, EFFECT_SLOT_PARAMS))
		effect_from_tallent(effect);
	else
		effect = effect_defaults;
}

void effect_write(SoundSlot &slot, const int16_t *params, const EffectValues &effect)
{
	stored_effect(slot) = {check_of(params, effect), effect};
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
		effect.v[i] = part.params[SP_EFFECT + i];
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
	for (int i = EFFECT_PARAMS - 1; i >= first; i--)
		sound_set_param(part, SP_EFFECT + i, effect.v[i]);
}
