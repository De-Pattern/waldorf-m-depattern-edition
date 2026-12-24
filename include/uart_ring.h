/* What src/ uses of firmware 1.11. */
#pragma once
#include "regs.h"
#include "mcu/uart/UART_Receiver_INT.h"
#include "mcu/uart/UART_Transmitter_INT.h"
extern mcu::UART_Transmitter_INT *midi_din_tx_ring_ptr;
