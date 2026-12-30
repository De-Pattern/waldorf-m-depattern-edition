/* The pages behind those of 1.11: ENV>Shape and ENV>Curves, and OSC>DetuneMod. Their parameters go the way of the effect. */
#include "effect_slot.h"
#include "host_constants.h"
#include "mod_order.h"
#include "sound_edit_ui.h"
#include "voice_spread.h"

using namespace k;

enum { SLOTS = 4, NAME_SIZE = 8 };

/* One page. */
struct AddedPage {
	uint8_t number;			/* 1.11 has the numbers below the first one */
	uint8_t pages;			/* of the section, with these */
	uint8_t group_byte;		/* of the page: the group of the picture before; the one now follows */
	uint8_t group;
	int8_t param[SLOTS];		/* EffectParam */
	char title[16];
};

static bool added_page_set(SectionPage *page, unsigned subpage, const AddedPage *added, int count)
{
	at<uint32_t>(page, PAGE_SUBPAGE_COUNT) = added->pages;
	for (; count > 0; count--, added++) {
		if (subpage != added->number)
			continue;
		uint8_t *group = &at<uint8_t>(page, added->group_byte);

		page_set_title(page, added->title);
		for (int slot = 0; slot < SLOTS; slot++)
			page_bind_slot(page, slot, added->param[slot] < 0 ? static_cast<int>(SP_NONE) : SP_EFFECT + added->param[slot]);
		group[0] = group[1];
		group[1] = added->group;
		/* OSC takes its picture by the page: that of the first one shows the Detune of both. */
		at<uint32_t>(page, PAGE_SUBPAGE) = 0;
		page->update_graph();
		at<uint32_t>(page, PAGE_SUBPAGE) = subpage;
		screen_queue_post_update();
		return true;
	}
	return false;
}

bool shape_page_set_subpage(SectionPage *page, unsigned subpage)
{
	enum { GROUP = 33, VCF = 0, VCA = 1 };
	static const AddedPage pages[] = {
		{18, 20, GROUP, VCA, {SHAPE_PUNCH, SHAPE_AMP_ATTACK, SHAPE_AMP_DECAY, -1}, "ENV>Punch"},
		{19, 20, GROUP, VCF, {SHAPE_FILTER_ATTACK, SHAPE_FILTER_DECAY, SHAPE_WAVE, SHAPE_FREE}, "ENV>Curves"}};

	return added_page_set(page, subpage, pages, 2);
}

bool detune_page_set_subpage(SectionPage *page, unsigned subpage)
{
	enum { GROUP = 32, OSC1 = 0 };
	static const AddedPage pages[] = {{12, 13, GROUP, OSC1, {DETUNE1_MOD, DETUNE1_AMOUNT, DETUNE2_MOD, DETUNE2_AMOUNT}, "OSC>DetuneMod"}};

	return added_page_set(page, subpage, pages, 1);
}

const char *shape_param_name(int param)
{
	static const char names[][NAME_SIZE] = {"PUNCH", "VCA.ATK", "VCA.DEC", "VCF.ATK", "VCF.DEC", "WAV.CRV", "FRE.CRV",
						"DT1MODS", "DT1MODA", "DT2MODS", "DT2MODA"};

	return names[param - SP_EFFECT - EFFECT_SLOT_PARAMS];
}

/* ---- the control of a modulation ---- */

/* OSC, WAV, VCF and VCA Mod1 and the digital filter multiply their source by a control. */
static bool is_control(int param)
{
	static const uint8_t controls[] = {7, 21, 37, 50, 76, 87, 224};

	for (int control : controls)
		if (param == control)
			return true;
	return false;
}

int mod_step(int param, int value, int step)
{
	if (!is_control(param))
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
