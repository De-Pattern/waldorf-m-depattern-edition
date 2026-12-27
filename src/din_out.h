/* MIDI out on DIN. */
#pragma once
#include "feature.h"
#include "midi.h"

/* A SysEx message into the transmit ring: whole, or not at all when it has no room there. 1.11 wrote over
   what was still in the ring. */
void din_message(mcu::UART_Transmitter_INT *ring, const uint8_t *bytes, int length) LABEL(din_message);
