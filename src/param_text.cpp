/* The value texts of the sound parameters and modulation sources that this project adds. */
#include <string.h>
#include "effect_slot.h"
#include "mod_source.h"
#include "screens.h"
#include "voice_spread.h"
#include "warp_page.h"

static bool mod_source_text(int param, int value, char *text)
{
	if (value != MOD_SOURCE_VOICE_SPREAD || !is_mod_source(param))
		return false;
	memcpy(text, "Spread", sizeof "Spread");
	return true;
}

bool added_param_text(const int *param, int value, char *text)
{
	return voice_limit_text(param, value, text) || warp_param_text(param, value, text) || mod_source_text(*param, value, text) ||
		effect_param_text(*param, value, text);
}
