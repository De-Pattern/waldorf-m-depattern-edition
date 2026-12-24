/* The voices of a Multi part. 1.11 gives a part 8 at most, also with 16 in the unit. Here is the place of the limit,
   which 1.11 has in r3. */
#include "voice_alloc.h"

#ifdef WM_PATCH
void part_voices_limit() LABEL(part_voices_limit);
__attribute__((naked)) void part_voices_limit()
{
	__asm__("ldr r3, =voice_alloc_table\n\t"
		"ldrb.w r3, [r3, %0]\n\t"
		"b.w pset_clamp_max" ::"i"(offsetof(VoiceAllocTable, count)));
}
#endif
