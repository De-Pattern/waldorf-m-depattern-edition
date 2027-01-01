/* The effect on the MIX page: sub-pages 8 to 13, behind the digital filter. */
#include <stdio.h>
#include <string.h>
#include "effect_slot.h"
#include "host_constants.h"
#include "midi_edit.h"
#include "screens.h"
#include "sound_edit_ui.h"
#include "ui_views.h"

using namespace k;

enum {
	DIGIVCF_SUBPAGE = 3,
	EFFECT_SUBPAGE = 8,		/* 1.11 has eight */
	SUBPAGES = 6,
	SLOTS = 4,
	KNOB_SUBPAGES = 2,
	PAGE_LAST_GROUP = 32,		/* page bytes: the group of the picture before and now */
	PAGE_GROUP = 33,
	EFFECT_GROUP = 3,
	NAME_SIZE = 8,
	TEXT_SIZE = 10,
	MOD_NAMES = 7,
};

static int current_type()
{
	return part_records[part_state[SEL_PART]].params[SP_EFFECT];
}

/* Where a setting does nothing: at its middle, or at 0. Pitch, Size of a grain, Tone and Formant count from their middle. */
static int rest_of(int type, int setting)
{
	static const uint8_t centred[EFFECT_PLACES] = {0, 0, 1 << EFFECT_SHIFT | 1 << EFFECT_SPREAD, 1 << EFFECT_DAMPING,
		1 << EFFECT_TIME | 1 << EFFECT_SHIFT | 1 << EFFECT_DAMPING, 1 << EFFECT_FEEDBACK | 1 << EFFECT_SHIFT};

	return setting < EFFECT_KNOBS && centred[effect_place(type)] >> setting & 1 ? EFFECT_CENTRE : 0;
}

static int default_of(int type, int setting)
{
	/* These have settings of their own to begin with. */
	static const uint8_t first[][EFFECT_KNOBS] = {{EFFECT_OFF, EFFECT_CENTRE, 36, EFFECT_CENTRE, EFFECT_CENTRE, EFFECT_CENTRE, 60},
		{EFFECT_OFF, 50, EFFECT_CENTRE, EFFECT_CENTRE, EFFECT_CENTRE + 20, 70, 60}};
	const int rest = rest_of(type, setting);

	if (type > EFFECT_HALL && setting < EFFECT_KNOBS)
		return first[effect_place(type) - EFFECT_PLACE_VOCKEYS][setting];
	return rest != 0 ? rest : effect_defaults.v[setting];
}

int effect_param_default(int param)
{
	return param == SP_EFFECT_LOCK ? 0 : default_of(current_type(), effect_index(param));
}

bool effect_param_name(int param, const char **name)
{
	/* The first three letters also name the source and the amount of a setting. */
	static const char names[][NAME_SIZE] = {"TIME", "FEEDBCK", "MIX", "WALK", "DAMPING", "SPREAD",
						"PITCH", "SCATTER", "SIZE", "SHIMMER", "TONE", "LOWCUT", "DECAY", "FORMANT",
						"DEPTH", "SHIFT", "BEND", "CARRIER"};
	enum { TIME, FEEDBACK, MIX, WALK, DAMPING, SPREAD, PITCH, SCATTER, SIZE, SHIMMER, TONE, LOW_CUT, DECAY, FORMANT, DEPTH, SHIFT, BEND, CARRIER };
	static const uint8_t used[EFFECT_PLACES][EFFECT_KNOBS - EFFECT_TIME] = {
		{TIME, FEEDBACK, MIX, WALK, DAMPING, SPREAD}, {TIME, FEEDBACK, MIX, WALK, DAMPING, SPREAD},
		{TIME, FEEDBACK, MIX, PITCH, SCATTER, SIZE},
		{SIZE, FEEDBACK, MIX, SHIMMER, TONE, LOW_CUT}, {PITCH, DECAY, MIX, FORMANT, CARRIER, SPREAD},
		{DEPTH, SHIFT, MIX, BEND, SIZE, SPREAD}};
	FEATURE_RAM static char mod_names[MOD_NAMES][NAME_SIZE];	/* those of a page, and of the one before it */
	const uint8_t *row = used[effect_place(current_type())];
	int n = param - SP_EFFECT, mod = n - EFFECT_KNOBS, pair = mod / 2;

	if (!is_effect_param(param))
		return false;
	if (is_shape_param(param)) {
		*name = shape_param_name(param);
	} else if (param == SP_EFFECT_LOCK || param == SP_EFFECT) {
		*name = param == SP_EFFECT ? "EFFECT" : "LOCK";
	} else if (mod < 0) {
		*name = names[row[n - EFFECT_TIME]];
	} else {
		/* SIZMOD1, SIZAMT1, SIZMOD2, SIZAMT2, FEEMODS, FEEMODA */
		char *text = mod_names[mod % MOD_NAMES];

		memcpy(text, names[row[pair < 2 ? 0 : pair - 1]], 3);
		memcpy(text + 3, pair >= 2 || mod % 2 == 0 ? "MODS" : "AMT\0", 5);
		if (pair < 2)
			text[6] = '1' + pair;
		else if (mod % 2)
			text[6] = 'A';
		*name = text;
	}
	return true;
}

bool effect_param_text(int param, int value, char *out)
{
	static const char types[EFFECT_PLACES][NAME_SIZE] = {"Off", "Trap", "Grains", "Hall", "VocKeys", "Water"};
	int like = param_like(param);

	if (!is_effect_param(param))
		return false;
	const int rest = rest_of(current_type(), effect_index(param));

	if (rest != 0) {
		like = SP_VCF_MOD2_AMOUNT;
		value -= rest;
	}
	if (param == SP_EFFECT && static_cast<unsigned>(value) < EFFECT_TYPES)
		memcpy(out, types[effect_place(value)], NAME_SIZE);
	else if (param == SP_EFFECT + EFFECT_MIX)	/* the sound and the effect */
		snprintf(out, TEXT_SIZE, "%d:%d", 127 - value, value);
	else
		sound_param_format_value(&like, value, out);
	return true;
}

void effect_bar_scale(BarWidget *bar)
{
	if (!is_effect_param(bar->param))
		return;
	if (rest_of(current_type(), effect_index(bar->param)) != 0) {
		bar->param = SP_VCF_MOD2_AMOUNT;
		bar->value -= EFFECT_CENTRE;
	} else {
		if (bar->param == SP_EFFECT)
			bar->value = effect_place(bar->value) * 127 / (EFFECT_PLACES - 1);
		bar->param = param_like(bar->param);
	}
}

bool effect_page_set_subpage(SectionPage *page, unsigned subpage)
{
	static const char titles[SUBPAGES][16] = {"MIX>Effect", "MIX>Effect2", "MIX>EffectMod1", "MIX>EffectMod2",
						  "MIX>EffectMod3", "MIX>EffectMod4"};
	unsigned n = subpage - EFFECT_SUBPAGE;
	int param = SP_EFFECT + SLOTS * n;
	MainView *view = sound_edit_page.main_view;

	at<uint32_t>(page, PAGE_SUBPAGE_COUNT) = EFFECT_SUBPAGE + SUBPAGES;
	if (n >= SUBPAGES)
		return false;
	page_set_title(page, titles[n]);
	if (n >= KNOB_SUBPAGES)
		param -= KNOB_SUBPAGES * SLOTS - EFFECT_KNOBS;
	for (int slot = 0; slot < SLOTS; slot++) {
		int bound = param++;

		if (n == KNOB_SUBPAGES - 1 && slot == SLOTS - 1)
			bound = SP_EFFECT_LOCK;
		else if (bound >= SP_EFFECT + EFFECT_SLOT_PARAMS)
			bound = SP_NONE;
		cell_forget(slot);
		page_bind_slot(page, slot, bound);
	}
	view->full_redraw = 1;
	main_view_text_build(view, &part_records[part_state[SEL_PART]], GRAPH_EFFECT);
	at<uint8_t>(page, PAGE_LAST_GROUP) = at<uint8_t>(page, PAGE_GROUP);
	at<uint8_t>(page, PAGE_GROUP) = EFFECT_GROUP;
	at<uint32_t>(page, PAGE_SUBPAGE) = subpage;
	screen_queue_post_update();
	return true;
}

/* What each effect was set to, so that going through them on the dial leaves none with the settings of another. For the part whose
   effect was changed last, until another sound comes. Time is kept as ~Time, so 0 there says that nothing is. */
FEATURE_RAM static struct {
	int8_t settings[EFFECT_PLACES - 1][EFFECT_SLOT_PARAMS - EFFECT_TIME];
	uint8_t part;
} kept;

void effect_settings_forget()
{
	for (int8_t *settings : {kept.settings[0], kept.settings[1], kept.settings[2], kept.settings[3], kept.settings[4]})
		settings[0] = 0;
}

void effect_settings_change(PartRecord *part, int old_type)
{
	const int type = part->params[SP_EFFECT], from = effect_place(old_type), to = effect_place(type);

	if (from == to)
		return;
	if (kept.part != part->index) {
		effect_settings_forget();
		kept.part = part->index;
	}
	for (int i = 0; i < EFFECT_SLOT_PARAMS - EFFECT_TIME; i++) {
		const int param = SP_EFFECT + EFFECT_TIME + i, flip = i == 0 ? -1 : 0;

		if (from != 0)
			kept.settings[from - 1][i] = part->params[param] ^ flip;
		if (to == 0)
			continue;
		const int8_t *settings = kept.settings[to - 1];
		const int value = settings[0] < 0 ? settings[i] ^ flip : default_of(type, EFFECT_TIME + i);

		if (part->params[param] != value) {
			sound_set_param(part, param, value);
			midi_sound_param_out(param, value);
		}
	}
}

/* The levels draw their picture again after an edit, and so does the effect. */
void MixPage::param_changed(int param)
{
	const PartRecord *part = &part_records[part_state[SEL_PART]];
	MainView *view = sound_edit_page.main_view;

	if (at<uint32_t>(this, PAGE_SUBPAGE) >= EFFECT_SUBPAGE) {
		if (param == SP_EFFECT)
			for (int slot = 0; slot < SLOTS; slot++)
				cell_forget(slot);
		if (is_effect_param(param))
			view->drawn = 0;
	} else if (at<uint8_t>(this, PAGE_GROUP) != 0) {
		main_view_text_build(view, part, GRAPH_NONE);
	} else if (param >= SP_MIX_OSC1_LEVEL && param <= SP_MIX_NOISE_LEVEL) {
		main_view_text_build(view, part, GRAPH_MIX);
	}
}

int mix_page_next_subpage(int subpage)
{
	return subpage < DIGIVCF_SUBPAGE ? DIGIVCF_SUBPAGE : subpage < EFFECT_SUBPAGE ? EFFECT_SUBPAGE : 0;
}

#ifdef WM_PATCH
bool mix_page_next_group(SectionPage *page)
{
	page->set_subpage(mix_page_next_subpage(at<int>(page, PAGE_SUBPAGE)));
	return true;
}
#endif
