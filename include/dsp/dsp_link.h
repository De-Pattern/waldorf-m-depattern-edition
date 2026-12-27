/* What src/ uses of firmware 1.11. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "voice.h"
#include "part_params.h"
void dsp_cmd_dispatch(uint8_t type, uint8_t b1, uint8_t b2, uint8_t b3) LABEL(dsp_cmd_dispatch);
