/* The effect slot of a sound in the host: its 21 parameters, their numbers from SP_EFFECT on. */
#pragma once
#include "effect.h"
#include "sound.h"
#include "storage_files.h"
#include "ui.h"

/* 1.11 has 238 parameters. The others lie behind them in a part record, where 1.11 has nothing: params[] of a part goes
   on to SP_EFFECT_END. A SoundRecord alone ends before them. */
enum { SP_EFFECT = SOUND_PARAM_COUNT, SP_EFFECT_END = SP_EFFECT + EFFECT_PARAMS };
/* On: another sound in the part leaves the effect as it is, and a store gives the sound its own one. The lock belongs to the
   part and to no sound, only the panel sets it, and it is off after power-on. */
enum { SP_EFFECT_LOCK = SP_EFFECT_END };
struct EffectValues {
	int8_t v[EFFECT_PARAMS];
};

inline bool is_effect_param(int param)
{
	return param >= SP_EFFECT;
}
/* A parameter of 1.11 with the same range, value text and bar. */
int param_like(int param);
/* The type of a parameter (sound_param_type_table). */
int param_type(int param);
/* A value within the range of its parameter. */
int param_limited(int param, int value);

extern const EffectValues effect_defaults;
/* The effect of the sound with these parameters: of a part, or behind the sound in the slot; Off for a sound that was
   stored without one. */
void effect_read(const SoundSlot &slot, const int16_t *params, EffectValues &effect);
/* Puts it behind the sound in the slot. */
void effect_write(SoundSlot &slot, const int16_t *params, const EffectValues &effect);
/* Into a part and the DSPs, whether it is locked or not. */
void effect_apply(PartRecord *part, const EffectValues &effect);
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
/* Before the value bar draws. */
void effect_bar_scale(BarWidget *bar);
bool effect_picture_draw(MainView *view, int kind);
/* The panel has changed the type: settings 4 to 6 that stood where they do nothing do so again. */
void effect_settings_rest(PartRecord *part, int old_type);
/* The value that a push of the dial gives. */
int effect_param_default(int param);
