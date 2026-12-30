/* Sound parameters that the current settings of a part leave without effect, as the DSP renders them:
   the panel greys their cells and ignores their encoders. */
#include "effect_slot.h"
#include "screens.h"
#include "sound.h"
#include "host_constants.h"
#include "system.h"
#include "voices.h"
#include "warp.h"
#include "warp_page.h"

using namespace k;

enum { CELL_SOUND = 0 /* ParamCell::kind */ };

static bool between(int param, int first, int last)
{
	return param >= first && param <= last;
}

static bool transition_param(int param)
{
	return between(param, SP_TRANSITION_NUMBER, SP_TRANSITION_END_SAMPLE);
}

/* The digital filter parameters only the Modern and MVA paths read. */
static bool digivcf_modern_param(int param)
{
	return between(param, SP_DIGIVCF_ENV_AMOUNT, SP_DIGIVCF_RESMOD_AMOUNT) || param == SP_DIGIVCF_EXTRA_MOD_SRC
		|| param == SP_DIGIVCF_EXTRA_MOD_AMOUNT;
}

static bool digivcf_param(int param)
{
	return param == SP_DIGIVCF_CUTOFF || param == SP_DIGIVCF_RESONANCE || param == SP_DIGIVCF_TYPE
		|| param == SP_DIGIVCF_MOD2_SOURCE || param == SP_DIGIVCF_MOD2_AMOUNT || param == SP_DIGIVCF_EXTRAPARAM
		|| digivcf_modern_param(param);
}

static bool algorithm_param(int param)
{
	return between(param, SP_WAVE1_METAPARAM_ALGO, SP_WAVE2_METAPARAM_MOD_AMOUNT);
}

/* The Meta parameters outside MVA: amount, source and depth of the warp of an oscillator, if it has one. */
static bool warped(const int16_t *params, int param)
{
	unsigned mode = params[param < SP_WAVE2_METAPARAM_ALGO ? SP_WAVE1_WARP : SP_WAVE2_WARP];

	return mode != WARP_OFF && mode < WARP_MODES;
}

bool sound_param_inactive(const PartRecord *part, int param)
{
	const int16_t *p = part->params;
	int engine = p[SP_MMWMODE];
	bool transition = engine == ENGINE_CLASSIC && p[SP_TRANSITION_ENABLE] == 1;
	bool fm = engine == ENGINE_MODERN && p[SP_FM_ENABLE_MM] == 1;

	if (is_shape_param(param))
		return false;
	if (is_effect_param(param)) {
		return param != SP_EFFECT && param != SP_EFFECT_LOCK && p[SP_EFFECT] == EFFECT_OFF;
	}
	if (digivcf_param(param) && p[SP_DIGIVCF_ENABLED] == 0)
		return true;
	if (param == SP_VOICESTEALMODE || param == SP_VOICE_LIMIT)
		return global_settings.multi_mode != 0 || !part_is_poly(*part);
	/* With a transition, oscillator 2 plays a sample. */
	if (is_warp_mode(param))
		return engine == ENGINE_MVA || (transition && param == SP_WAVE2_WARP);
	if (param == SP_WAVE1_METAPARAM_ALGO || param == SP_WAVE2_METAPARAM_ALGO)
		return engine != ENGINE_MVA;
	if (algorithm_param(param))
		return engine != ENGINE_MVA && ((transition && param > SP_WAVE2_METAPARAM_ALGO) || !warped(p, param));
	if (param == SP_TRANSITION_ENABLE)
		return engine != ENGINE_CLASSIC;
	if (transition_param(param))
		return !transition;
	if (param == SP_OSC_ASICBUG)
		return engine != ENGINE_CLASSIC || transition;
	if (param == SP_FM_ENABLE_MM)
		return engine != ENGINE_MODERN;
	if (param == SP_FM_DEPTH_MM)
		return !fm;
	if (param == SP_SMOOTH_SCAN_WT)
		return engine != ENGINE_MODERN || fm;
	if (param == SP_OSCS_DEREZ)
		return engine != ENGINE_MODERN;
	if (param == SP_WAVE1_WAVETRAVELMODE || param == SP_WAVE2_WAVETRAVELMODE || digivcf_modern_param(param))
		return engine == ENGINE_CLASSIC;
	if (param == SP_WAVE1_WAVETABLE)
		return engine == ENGINE_MVA;
	if (param == SP_WAVE2_WAVETABLE)
		return engine == ENGINE_MVA || transition;
	return false;
}

void param_cell_dim(ParamCell *cell)
{
	bool dimmed = cell->kind == CELL_SOUND && cell->param >= 0 && cell->record && sound_param_inactive(cell->record, cell->param);

	if (dimmed == cell->dimmed)
		return;
	cell->dimmed = dimmed;
	for (LabelWidget *label : {&cell->name_label, &cell->value_label}) {
		label->foreground = dimmed ? COLOR_INACTIVE : COLOR_LIGHT_GREY;
		label->last_b = WIDGET_NONE;	/* set again: a value text lives only during one update */
	}
	cell->name_done = 0;
}
