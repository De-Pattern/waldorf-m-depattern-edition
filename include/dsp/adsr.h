/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"

class ADSR {
	public:
	virtual ~ADSR();
	virtual void slot1();
	virtual void slot2();
	virtual void set_stage(int stage) LABEL(ADSR_set_stage);
	virtual void slot4();
	virtual void slot5();
	virtual void slot6();
	virtual void slot7();
	uint32_t other4[2];
	int state;            // STAGE_*, 0 idle
	uint32_t other16[10];
};
