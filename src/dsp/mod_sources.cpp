/* The modulation source Voice Spread. The host counts the notes of a part, because the voices of a part can be on
   both DSPs. As 1.11 does with every source, Quantize of a pitch modulation writes the coarser value back here. */
#include <string.h>
#include "mod_sources.h"

enum { VOICES = 8 };

static_assert(sizeof mod_source_table == MOD_SOURCE_VOICE_SPREAD * sizeof(ModSource), "the added sources follow those of 1.11");
FEATURE_RAM ModSource mod_sources[MOD_SOURCES];
FEATURE_RAM static float spread[VOICES];

void mod_sources_init()
{
	memcpy(mod_sources, mod_source_table, sizeof mod_source_table);
	mod_sources[MOD_SOURCE_VOICE_SPREAD].values = spread;
}

void voice_place_set(unsigned voice, unsigned place)
{
	static const float places[SPREAD_PLACES] = {-1, 1, -0.6f, 0.6f, -0.2f, 0.2f};

	if (voice < VOICES && place < SPREAD_PLACES)
		spread[voice] = places[place];
}
