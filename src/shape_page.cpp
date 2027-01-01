/* The pages behind those of 1.11: ENV>Punch and ENV>Curves, OSC>DetuneMod and LFO>SymmetryMod. Their parameters go the way of the effect. */
#include "effect_slot.h"
#include "host_constants.h"
#include "mod_order.h"
#include "mod_source.h"
#include "sound_edit_ui.h"
#include "voice_spread.h"

using namespace k;

enum { SLOTS = 4, NAME_SIZE = 8 };

/* One page. */
struct AddedPage {
	uint8_t before;			/* so many pages has the section in 1.11, by which it is known, */
	uint8_t pages;			/* and so many with the added ones */
	uint8_t number;
	uint8_t group_byte;		/* of the page: the group of the picture before; the one now follows */
	uint8_t group;
	int8_t param[SLOTS];		/* EffectParam */
	char title[16];
};

bool added_page_set_subpage(SectionPage *page, unsigned subpage)
{
	enum { LFO_GROUP = 33, ENV_GROUP = 33, OSC_GROUP = 32, LFO1 = 0, VCF = 0, VCA = 1, OSC1 = 0 };
	static const AddedPage added_pages[] = {
		{7, 8, 7, LFO_GROUP, LFO1, {LFO1_SYMMETRY_MOD, LFO1_SYMMETRY_AMOUNT, LFO2_SYMMETRY_MOD, LFO2_SYMMETRY_AMOUNT}, "LFO>SymmetryMod"},
		{12, 13, 12, OSC_GROUP, OSC1, {DETUNE1_MOD, DETUNE1_AMOUNT, DETUNE2_MOD, DETUNE2_AMOUNT}, "OSC>DetuneMod"},
		{18, 20, 18, ENV_GROUP, VCA, {SHAPE_PUNCH, SHAPE_AMP_ATTACK, SHAPE_AMP_DECAY, -1}, "ENV>Punch"},
		{18, 20, 19, ENV_GROUP, VCF, {SHAPE_FILTER_ATTACK, SHAPE_FILTER_DECAY, SHAPE_WAVE, SHAPE_FREE}, "ENV>Curves"}};
	uint32_t &count = at<uint32_t>(page, PAGE_SUBPAGE_COUNT);

	for (const AddedPage &added : added_pages) {
		if (count != added.before && count != added.pages)
			continue;
		count = added.pages;
		if (subpage != added.number)
			continue;
		uint8_t *group = &at<uint8_t>(page, added.group_byte);

		page_set_title(page, added.title);
		for (int slot = 0; slot < SLOTS; slot++)
			page_bind_slot(page, slot, added.param[slot] < 0 ? static_cast<int>(SP_NONE) : effect_param(added.param[slot]));
		group[0] = group[1];
		group[1] = added.group;
		/* OSC and LFO take their picture by the page: that of the first one. */
		at<uint32_t>(page, PAGE_SUBPAGE) = 0;
		page->update_graph();
		at<uint32_t>(page, PAGE_SUBPAGE) = subpage;
		screen_queue_post_update();
		return true;
	}
	return false;
}

const char *shape_param_name(int param)
{
	static const char names[][NAME_SIZE] = {"PUNCH", "VCA.ATK", "VCA.DEC", "VCF.ATK", "VCF.DEC", "WAV.CRV", "FRE.CRV",
						"DT1MODS", "DT1MODA", "DT2MODS", "DT2MODA",
						"SY1MODS", "SY1MODA", "SY2MODS", "SY2MODA"};

	return names[effect_index(param) - EFFECT_SLOT_PARAMS];
}

/* ---- the source and the control of a modulation ---- */

int mod_step(int param, int value, int step)
{
	if (param == SP_EFFECT) {
		const int place = effect_place(value) + step;

		return effect_at_place(place < 0 ? 0 : place);
	}
	if (!is_mod_source(param))
		return value + step;
	/* Off, MAX, and then the others as they are. */
	int place = value == MOD_SOURCE_MAX ? 1 : value > 0 && value < MOD_SOURCE_MAX ? value + 1 : value;

	place += step;
	if (place < 0)
		place = 0;
	return place == 1 ? static_cast<int>(MOD_SOURCE_MAX) : place > 1 && place <= MOD_SOURCE_MAX ? place - 1 : place;
}

/* ---- Shift with the times of the envelopes ---- */

int panel_param(int param)
{
	enum { ADSR_TIMES = 2, WAVE_STAGES = 8, FREE_STAGES = 3 };

	if (part_state[SEL_SHIFT_HELD] == 0)
		return param;
	int stage = param - SP_AENV_ATTACK;

	if (stage >= 0 && stage < ADSR_TIMES)
		return SP_EFFECT + SHAPE_AMP_ATTACK + stage;
	stage = param - SP_FENV_ATTACK;
	if (stage >= 0 && stage < ADSR_TIMES)
		return SP_EFFECT + SHAPE_FILTER_ATTACK + stage;
	/* Time and level take turns. */
	stage = param - SP_WENV_P1_TIME;
	if (stage >= 0 && stage < 2 * WAVE_STAGES && stage % 2 == 0)
		return SP_EFFECT + SHAPE_WAVE;
	stage = param - SP_FREEENV_TIME1;
	if (stage >= 0 && stage < 2 * FREE_STAGES && stage % 2 == 0)
		return SP_EFFECT + SHAPE_FREE;
	return param;
}
