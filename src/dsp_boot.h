/* The system bootloader of a DSP (ST AN3155) on UART4. 115200 baud is the highest rate ST tests it with, and AN2606
   already warns of a rate up to 5 % off there. */
#pragma once
#include <stdint.h>

enum : uint32_t {
	DSP_FLASH_BASE = 0x08000000,
	DSP_BOOT_BYTES = 256,		/* the most one Read or Write Memory takes */
};

/* Restarts a DSP in its bootloader. All of these return false when the DSP does not acknowledge. */
bool dsp_boot_enter(unsigned unit);
bool dsp_boot_read(uint32_t address, uint8_t *data, unsigned count);
/* The count is a multiple of 4. */
bool dsp_boot_write(uint32_t address, const void *data, unsigned count);
bool dsp_boot_go(uint32_t address);
/* Restarts both DSPs from their flash and the host, as at power-on. */
[[noreturn]] void dsp_boot_leave();

/* The next byte from a DSP, or -1 when none comes within `ms`. */
int dsp_uart_byte(uint32_t ms);
