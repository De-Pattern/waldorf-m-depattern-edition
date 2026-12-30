/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"

// (sustain - 1) * factor. 1.11 has this in double precision; what the difference loses as a float comes back here.
static inline float fall_rate(float sustain, float factor)
{
	float way = sustain - 1.0f;
	__asm__("" : "+t"(way));	// as a float: fast math would take the rest for 0
	float back = way + 1.0f;
	__asm__("" : "+t"(back));

	return __builtin_fmaf(way, factor, (sustain - back) * factor);
}

class ADSR {
	public:
	// Stage bits of state; 0 is idle.
	enum {
		STAGE_RELEASE = 4,
		STAGE_DECAY = 16,
		STAGE_ATTACK = 32,
	};
	virtual ~ADSR();
	virtual void slot1();
	virtual void slot2();
	virtual void set_stage(int stage) LABEL(ADSR_set_stage);
	virtual void slot4();
	virtual void slot5();
	virtual void slot6();
	virtual void slot7();
	float out;            // output level 0-1
	float remain;         // 1 - level during the attack
	int state;            // STAGE_*, 0 idle
	float coef_attack;    // multiplier of the running stage
	float coef_decay;
	float coef_release;
	float switch_level;   // level that ends the running stage
	float attack_set;
	float decay_set;
	float sustain;
	float release_set;
	uint32_t other48[2];
};
