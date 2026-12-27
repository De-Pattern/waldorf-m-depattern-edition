/* The serial flash of the M, by address. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "qspi_command.h"

void flash_read(uint32_t address, void *bytes, uint32_t size);
/* Bytes of one page, 256 bytes from a multiple of 256. Returns while the chip still writes them, 0.4 ms. */
void flash_program(uint32_t address, const void *bytes, uint32_t size);
/* 4096 bytes from a multiple of 4096. Returns while the chip still erases them, 45 ms. */
void flash_erase(uint32_t address);
bool flash_busy();
/* These 4096 bytes are being erased. */
bool flash_erases(uint32_t address);
/* An erase that stands still for the reads of a round goes on. In each round of the main loop. */
void flash_erase_resume();

/* After the reset of the chip, at the start. */
void qspi_flash_wait_ready(QspiDevice *) LABEL(qspi_flash_wait_ready);
