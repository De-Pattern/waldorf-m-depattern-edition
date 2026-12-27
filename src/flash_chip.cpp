/* The serial flash of the M, a W25Q64JV on the QUADSPI (RM0394 chapter 15; data sheet of the W25Q64JV, revision K). It takes
   45 ms to erase a sector, and 1.11 waited for that before it read anything. Here the erase stands still while other sectors
   are read or written, and goes on in the next round of the main loop. */
#include "feature.h"
#include "flash_chip.h"
#include "micros.h"

using Registers = mcu::QUADSPI_Registers;
using Ccr = mcu::QUADSPI_Registers::CCR;

enum : uint32_t {
	SECTOR = 4096,
	/* Instructions. */
	READ_STATUS = 0x05,
	WRITE_ENABLE = 0x06,
	ERASE_SECTOR = 0x20,
	PROGRAM_FOUR_LINES = 0x32,
	READ_FOUR_LINES = 0x6B,
	SUSPEND = 0x75,
	RESUME = 0x7A,
	STATUS_BUSY = 1,
	/* The phases of a command in CCR. */
	INSTRUCTION = 1 << Ccr::IMODE_0,
	ADDRESS = 1 << Ccr::ADMODE_0 | 2 << Ccr::ADSIZE_0,	/* 24 bits */
	DUMMY = 8 << Ccr::DCYC_0,
	DATA_ONE_LINE = 1 << Ccr::DMODE_0,
	DATA_FOUR_LINES = 3 << Ccr::DMODE_0,
	RECEIVE = 1 << Ccr::FMODE_0,
	SUSPEND_US = 20,	/* until the erase stands still, and the least time from a resume to the next suspend */
	UNKNOWN_US = 100,	/* a chip without the command erases to the end */
};
enum Erase : uint8_t { NONE, RUNS, SUSPENDED };

FEATURE_RAM static struct {
	uint32_t sector;	/* the one that is erased */
	uint32_t resumed;	/* us */
	Erase erase;
} chip;

static uint32_t now()
{
	return micros_since_boot();
}

/* Starts a command; one with an address starts when AR is written. */
static Registers::Block &command(uint32_t ccr, uint32_t bytes = 1)
{
	Registers::Block &q = *Registers::get();

	while (q.SR & 1u << Registers::SR::BUSY)
		;
	q.DLR = bytes - 1;
	q.CCR = INSTRUCTION | ccr;
	return q;
}

/* A byte of the data phase. The bus waits for it, or for room in the FIFO. */
static volatile uint8_t &data(Registers::Block &q)
{
	return *reinterpret_cast<volatile uint8_t *>(&q.DR);
}

bool flash_busy()
{
	const bool busy = data(command(READ_STATUS | DATA_ONE_LINE | RECEIVE)) & STATUS_BUSY;

	if (!busy && chip.erase == RUNS)
		chip.erase = NONE;
	return busy;
}

bool flash_erases(uint32_t address)
{
	return address / SECTOR == chip.sector && (chip.erase == SUSPENDED || (chip.erase == RUNS && flash_busy()));
}

static void erase_suspend()
{
	while (now() - chip.resumed <= SUSPEND_US)
		;
	command(SUSPEND);
	chip.erase = SUSPENDED;
	const uint32_t start = now();

	while (flash_busy())
		if (now() - start > UNKNOWN_US)
			vTaskDelay(1);
}

void flash_erase_resume()
{
	if (chip.erase != SUSPENDED || flash_busy())	/* a page is still written */
		return;
	command(RESUME);
	chip.resumed = now();
	chip.erase = RUNS;
}

static void erase_finish()
{
	while (chip.erase != NONE) {
		flash_erase_resume();
		if (chip.erase == RUNS && flash_busy())
			vTaskDelay(1);
	}
}

static void ready_for(uint32_t address)
{
	if (address / SECTOR == chip.sector)
		erase_finish();
	else if (chip.erase == RUNS && flash_busy())
		erase_suspend();
	while (flash_busy())
		;
}

void flash_read(uint32_t address, void *bytes, uint32_t size)
{
	uint8_t *to = static_cast<uint8_t *>(bytes);

	ready_for(address);
	Registers::Block &q = command(READ_FOUR_LINES | ADDRESS | DUMMY | DATA_FOUR_LINES | RECEIVE, size);

	q.AR = address;
	while (size-- != 0)
		*to++ = data(q);
}

void flash_program(uint32_t address, const void *bytes, uint32_t size)
{
	const uint8_t *from = static_cast<const uint8_t *>(bytes);

	ready_for(address);
	command(WRITE_ENABLE);
	Registers::Block &q = command(PROGRAM_FOUR_LINES | ADDRESS | DATA_FOUR_LINES, size);

	q.AR = address;
	while (size-- != 0)
		data(q) = *from++;
}

void flash_erase(uint32_t address)
{
	erase_finish();
	while (flash_busy())
		;
	command(WRITE_ENABLE);
	command(ERASE_SECTOR | ADDRESS).AR = address;
	chip.sector = address / SECTOR;
	chip.erase = RUNS;
}

void qspi_flash_wait_ready(QspiDevice *)
{
	while (flash_busy())
		;
}
