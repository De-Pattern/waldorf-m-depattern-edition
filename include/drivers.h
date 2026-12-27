/* What src/ uses of firmware 1.11. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "regs.h"
#include "pin.h"
#include "storage.h"
#include "ram.h"
#include "host_data.h"
#include "dsp_link.h"
#include "uart_ring.h"
#include "qspi_command.h"
static const uint32_t US_PER_SECOND = 1000000;

/* Pins. */
void dsp_pin_a_write(uint32_t unit, uint32_t level) LABEL(dsp_pin_a_write);

void dsp_pin_b_set(uint32_t unit) LABEL(dsp_pin_b_set);
void dsp_route_pin_write(uint32_t level) LABEL(dsp_route_pin_write);
