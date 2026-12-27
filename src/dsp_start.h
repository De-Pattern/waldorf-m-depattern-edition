/* The start of the DSPs, at power-on. */
#pragma once
#include "feature.h"

/* Waits for the DSPs and asks for their versions. False: the main DSP does not answer, and 1.11 goes on from there. Its code
   after that finds an address in one of its variables. */
bool dsps_start(void **system_place) LABEL(dsps_start);
