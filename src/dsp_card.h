/* System > System Service > Update DSP Firmware. */
#pragma once
#include "feature.h"

/* Installs M_DSP_Firmware.dfu from the SD card in all DSPs, after a question. The M restarts then. */
void dsp_card_update() LABEL(dsp_firmware_update);
