/* The sound parameters that choose a modulation source. */
#pragma once
#include "effect_slot.h"

enum { PARAM_TYPE_MOD_SOURCE = 7 };

inline bool is_mod_source(int param)
{
	return param_type(param) == PARAM_TYPE_MOD_SOURCE;
}
