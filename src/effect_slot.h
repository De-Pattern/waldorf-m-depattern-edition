/* The effect slot of a sound in the host: its parameters, their numbers from SP_EFFECT on. The effect has the first 21; the
   shape of the envelopes and the modulation of Detune follow (effect.h). */
#pragma once
#include "effect.h"
#include "sound.h"
#include "storage_files.h"
#include "ui.h"

/* 1.11 has 238 parameters. The others lie behind them in a part record, where 1.11 has nothing: params[] of a part goes
   on to SP_EFFECT_END. A SoundRecord alone ends before them. The record is full then: the modulation of the symmetry has
   numbers that 1.11 does not use. */
enum { SP_EFFECT = SOUND_PARAM_COUNT, SP_EFFECT_END = SP_EFFECT + EFFECT_PARAMS_BEFORE, SP_SYMMETRY_MOD = 192 };
/* On: another sound in the part leaves the effect as it is, and a store gives the sound its own one. The lock belongs to the
   part and to no sound, only the panel sets it, and it is off after power-on. */
enum { SP_EFFECT_LOCK = SP_EFFECT_END };
struct EffectValues {
	int8_t v[EFFECT_PARAMS];
};

/* The Tallent Edition has its modulation of Detune there, a source and an amount for each oscillator. */
enum { SP_TALLENT_DETUNE = SP_SYMMETRY_MOD, TALLENT_DETUNE_PARAMS = 4 };
inline bool is_tallent_detune(int param)
{
	return param >= SP_TALLENT_DETUNE && param < SP_TALLENT_DETUNE + TALLENT_DETUNE_PARAMS;
}

inline bool is_effect_param(int param)
{
	return param >= SP_EFFECT || is_tallent_detune(param);
}
/* The number of an EffectParam as a parameter of a part, and back. */
inline int effect_param(int i)
{
	return i < EFFECT_PARAMS_BEFORE ? SP_EFFECT + i : SP_SYMMETRY_MOD + i - EFFECT_PARAMS_BEFORE;
}
inline int effect_index(int param)
{
	return param >= SP_EFFECT ? param - SP_EFFECT : param - SP_SYMMETRY_MOD + EFFECT_PARAMS_BEFORE;
}
/* A parameter of 1.11 with the same range, value text and bar. */
int param_like(int param);
/* Whether it is one of those that follow the effect. */
inline bool is_shape_param(int param)
{
	return (param >= SP_EFFECT + EFFECT_SLOT_PARAMS && param < SP_EFFECT_END) || is_tallent_detune(param);
}
/* The type of a parameter (sound_param_type_table). */
int param_type(int param);
/* A value within the range of its parameter. */
int param_limited(int param, int value);

extern const EffectValues effect_defaults;
/* The effect of the sound with these parameters: of a part, or behind the sound in the slot; Off for a sound that was
   stored without one. */
void effect_read(const SoundSlot &slot, const int16_t *params, EffectValues &effect);
/* An effect of the Tallent Edition as this version plays it: Hall for Room, Carter for Spiral, Grains without Scatter for
   Crystal. */
void effect_from_tallent(EffectValues &effect, const int16_t *params, int attack, int decay);
/* The effect of a sound that came without one: Off. */
void effect_from_stock(EffectValues &effect, const int16_t *params);
/* One of a release up to 0.6.0. */
void effect_from_before(EffectValues &effect);
/* Puts it behind the sound in the slot. */
void effect_write(SoundSlot &slot, const int16_t *params, const EffectValues &effect);
/* Into a part and the DSPs, whether it is locked or not; the parameters from first on. */
void effect_apply(PartRecord *part, const EffectValues &effect, int first = 0);
/* The effect that plays in a part. */
EffectValues effect_heard(const PartRecord &part);
/* The effect that belongs to the sound of a part. It is another one than plays when the sound came with the lock on. */
EffectValues &effect_own(const PartRecord &part);
/* After a change of the effect: without the lock it belongs to the sound. */
void effect_edited(const PartRecord &part);
/* Before a sound goes into a slot of a bank, and before a slot gets the Init Sound. */
void effect_store(SoundIo *io, int bank, const SoundRecord *sound);
void effect_erase(SoundIo *io, int bank);

/* ---- the panel (effect_page.cpp) ---- */
enum { GRAPH_EFFECT = 22 };	/* the main view with the picture of the effect, after GRAPH_WARP2 */
/* The sub-pages of the effect follow those of the digital filter on the MIX page; true when it is done. */
bool effect_page_set_subpage(SectionPage *page, unsigned subpage) LABEL(effect_page_set_subpage);
/* The MIX button on the MIX page: mixer, digital filter, effect. */
int mix_page_next_subpage(int subpage);
bool mix_page_next_group(SectionPage *page) LABEL(mix_page_next_group);
bool effect_param_name(int param, const char **name);
bool effect_param_text(int param, int value, char *out);
/* Their pages, behind those of 1.11 (shape_page.cpp); true when it is done. */
bool added_page_set_subpage(SectionPage *page, unsigned subpage) LABEL(added_page_set_subpage);
const char *shape_param_name(int param);
/* What a control of the panel sets: with Shift, the times of the envelopes before the release are their curves. */
int panel_param(int param);
/* Before the value bar draws. */
void effect_bar_scale(BarWidget *bar);
bool effect_picture_draw(MainView *view, int kind);
int effect_moved(const int16_t *params, int knob);
/* After a change of the effect on the panel: the settings that it had, or its first ones. And: another sound came. */
void effect_settings_change(PartRecord *part, int old_type);
void effect_settings_forget();
/* The value that a push of the dial gives. */
int effect_param_default(int param);
