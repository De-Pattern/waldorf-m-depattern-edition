/* The program in the RAM of a DSP that installs its firmware (dsp_loader.h).

   ST's boot loader puts these bytes at another address than the linker gave them. So they all lie in one section, call no
   other code, and have no variables but those of `work`.

   The RAM has room for the sectors of 32 KiB and one of the bigger ones. An image that changes more of those takes a round
   for each. The first sector is erased before all others and written after them, its first word last: a DSP whose power
   failed in between does not start, and the M misses it. */
#include <stddef.h>
#include "dsp_loader.h"

#define LOADER __attribute__((section(".text.dsp_loader"), noclone, no_reorder))

/* ---- the STM32F767 (RM0410) ---- */

struct Rcc {
	volatile uint32_t control, pll, config, interrupts, ahb1_reset, reserved1[4], apb2_reset, reserved2[2], ahb1_enable,
		reserved3[4], apb2_enable, reserved4[18], clocks2;
};
struct Gpio {
	volatile uint32_t mode, type, speed, pull, input, output, set, lock, function[2];
};
struct Flash {
	volatile uint32_t access, key, option_key, status, control, option;
};
struct SlaveSpi {
	volatile uint32_t config1, config2, status;
	volatile uint16_t data;
};
struct Usart {
	volatile uint32_t config1, config2, config3, rate, reserved[3], status, clear, receive, send;
};
struct CrcUnit {
	volatile uint32_t data, reserved, config;
};
static_assert(offsetof(Rcc, apb2_reset) == 0x24 && offsetof(Rcc, ahb1_enable) == 0x30 && offsetof(Rcc, apb2_enable) == 0x44 &&
	      offsetof(Rcc, clocks2) == 0x90, "RM0410 5.3");
static_assert(offsetof(Usart, status) == 0x1C && offsetof(Usart, send) == 0x28, "RM0410 34.8");

static Rcc &rcc = *reinterpret_cast<Rcc *>(0x40023800);
static Gpio &gpio_a = *reinterpret_cast<Gpio *>(0x40020000), &gpio_b = *reinterpret_cast<Gpio *>(0x40020400);
static Flash &flash = *reinterpret_cast<Flash *>(0x40023C00);
static SlaveSpi &link = *reinterpret_cast<SlaveSpi *>(0x40015400);	/* SPI6 */
static Usart &serial = *reinterpret_cast<Usart *>(0x40011000);		/* USART1 */
static CrcUnit &crc = *reinterpret_cast<CrcUnit *>(0x40023000);
static volatile uint32_t &core_config = *reinterpret_cast<volatile uint32_t *>(0xE000ED14);
static volatile uint32_t &code_cache_empty = *reinterpret_cast<volatile uint32_t *>(0xE000EF50);

enum : uint32_t {
	HSI_ON = 1 << 0, HSI_READY = 1 << 1, HSE_ON = 1 << 16, HSE_READY = 1 << 17, PLL_ON = 1 << 24, PLL_READY = 1 << 25,
	/* The crystal of 8 MHz / 5 * 180 / 2: 144 MHz, which every setting of the voltage regulator allows. */
	PLL_144_MHZ = 5 | 180 << 6 | 1 << 22 | 4 << 24 | 2 << 28,
	WAIT_STATES = 4,		/* of the flash, up to 150 MHz (table 7) */
	APB1_QUARTER = 5 << 10, APB2_HALF = 4 << 13, CLOCK_PLL = 2, CLOCK_USED = 3 << 2, CLOCK_USES_PLL = 2 << 2,
	APB2_HZ = 72000000, SERIAL_RATE = 115200,
	CLOCK_GPIO_A = 1 << 0, CLOCK_GPIO_B = 1 << 1, CLOCK_CRC = 1 << 12,
	CLOCK_USART1 = 1 << 4, CLOCK_SPI6 = 1 << 21,
	USART1_CLOCK_MASK = 3,		/* 0: that of APB2 */

	/* PA4 select, PA7 data and PB3 clock of the link, PA9 the serial line. The data line back to the host, PB4, stays
	   an input: both DSPs are selected at once. */
	SELECT = 1 << 4,
	A_MODES = 0xA8000000 | 2 << 2 * 4 | 2 << 2 * 7 | 2 << 2 * 9,	/* the first three as after a reset: the debug port */
	A_FUNCTIONS_LOW = 8 << 4 * 4 | 8u << 4 * 7, A_FUNCTIONS_HIGH = 7 << 4 * (9 - 8), B_FUNCTIONS_LOW = 8 << 4 * 3,

	SPI_RECEIVE_ONLY = 1 << 10, SPI_ON = 1 << 6, SPI_8_BITS = 7 << 8,
	SPI_HAS_TWO = 1 << 0, SPI_LOST = 1 << 6, SPI_LEFT = 3 << 9,
	SERIAL_ON = 1 << 0, SERIAL_SENDS = 1 << 3, SERIAL_PARITY = 1 << 10, SERIAL_9_BITS = 1 << 12, SERIAL_ROOM = 1 << 7,

	CRC_START = 1 << 0, CRC_WORDS_TURNED = 3 << 5, CRC_RESULT_TURNED = 1 << 7,	/* as zlib does it */
	CODE_CACHE_ON = 1 << 17,

	FLASH_KEY1 = 0x45670123, FLASH_KEY2 = 0xCDEF89AB,
	FLASH_BUSY = 1 << 16, FLASH_ERRORS = 0xF2,
	FLASH_PROGRAM = 1 << 0, FLASH_ERASE = 1 << 1, FLASH_SECTOR_SHIFT = 3, FLASH_WORDS = 2 << 8, FLASH_START = 1 << 16,
	FLASH_LOCK = 1u << 31,
	FLASH_ONE_BANK = 1 << 29,
	ERASED = 0xFFFFFFFF,
	HIGHEST_BIT = 31,
};

/* ---- its memory ---- */

enum : uint32_t {
	FLASH_ADDRESS = 0x08000000,
	SECTORS = 8, SMALL_SECTORS = 4,		/* 32 KiB each, then one of 128 and three of 256 KiB (table 4) */
	SMALL_BLOCKS = 128, BIG_BLOCKS = 1024,	/* of a sector */
	SMALL_PLACE = 0x20000000,		/* the four small sectors as they will be */
	WORK_ADDRESS = 0x20022000,
	BIG_PLACE = 0x20040000,			/* a big one, up to the end of the RAM */
	BLOCKS_WITH_TABLE = LOADER_BLOCKS_MAX + LOADER_BLOCKS_MAX / LOADER_BLOCK_WORDS,
};
struct Work {
	LoaderFrame frame;
	uint32_t blocks, end;			/* of the image, and with the table */
	uint32_t round;				/* a bit for each sector to write */
	uint32_t missing;
	bool last;				/* round */
	LoaderState state;
	uint8_t wanted[BLOCKS_WITH_TABLE + 1];	/* and a 0 behind them */
	uint32_t table[LOADER_BLOCKS_MAX];
};
static Work &work = *reinterpret_cast<Work *>(WORK_ADDRESS);
static const LoaderHeader &header = *reinterpret_cast<const LoaderHeader *>(LOADER_ADDRESS);
static_assert(WORK_ADDRESS + sizeof(Work) < BIG_PLACE - 0x10000, "the stack is behind it");

__asm__(
	"	.section .text.dsp_loader,\"ax\",%progbits\n"
	"	.balign 4\n"
	"	.global dsp_loader_start\n"
	"dsp_loader_start:\n"
	"	.text\n");

LOADER static unsigned sector_of(uint32_t block)
{
	return block < SMALL_SECTORS * SMALL_BLOCKS ? block / SMALL_BLOCKS : SMALL_SECTORS + block / BIG_BLOCKS;
}

LOADER static uint32_t *flash_place(uint32_t block)
{
	return reinterpret_cast<uint32_t *>(FLASH_ADDRESS + block * LOADER_BLOCK_BYTES);
}

/* The sector of 128 KiB takes the second half of the big place. */
LOADER static uint32_t *ram_place(uint32_t block)
{
	return reinterpret_cast<uint32_t *>(block < SMALL_SECTORS * SMALL_BLOCKS ? SMALL_PLACE + block * LOADER_BLOCK_BYTES :
					    BIG_PLACE + block % BIG_BLOCKS * LOADER_BLOCK_BYTES);
}

LOADER static void block_copy(uint32_t *to, const uint32_t *from)
{
	for (unsigned i = 0; i < LOADER_BLOCK_WORDS; i++)
		to[i] = from[i];
}

LOADER static uint32_t crc_of(const uint32_t *words, unsigned count)
{
	crc.config = CRC_WORDS_TURNED | CRC_RESULT_TURNED | CRC_START;
	while (count-- != 0)
		crc.data = *words++;
	return ~crc.data;
}

LOADER static bool block_right(uint32_t block, const uint32_t *words)
{
	return crc_of(words, LOADER_BLOCK_WORDS) == work.table[block];
}

/* ---- the start ---- */

LOADER static void wait(const volatile uint32_t &status, uint32_t mask, uint32_t value)
{
	while ((status & mask) != value)
		;
}

LOADER static void clock_start()
{
	rcc.control |= HSI_ON;
	wait(rcc.control, HSI_READY, HSI_READY);
	rcc.config = 0;
	wait(rcc.config, CLOCK_USED, 0);
	rcc.control &= ~PLL_ON;
	wait(rcc.control, PLL_READY, 0);
	rcc.control |= HSE_ON;
	wait(rcc.control, HSE_READY, HSE_READY);
	rcc.pll = PLL_144_MHZ;
	rcc.control |= PLL_ON;
	wait(rcc.control, PLL_READY, PLL_READY);
	flash.access = WAIT_STATES;
	wait(flash.access, WAIT_STATES, WAIT_STATES);
	rcc.config = APB1_QUARTER | APB2_HALF | CLOCK_PLL;
	wait(rcc.config, CLOCK_USED, CLOCK_USES_PLL);
}

/* Between two frames, with nothing left of the last one. */
LOADER static void link_start()
{
	wait(gpio_a.input, SELECT, SELECT);
	rcc.apb2_reset = CLOCK_SPI6;
	rcc.apb2_reset = 0;
	link.config2 = SPI_8_BITS;
	link.config1 = SPI_RECEIVE_ONLY | SPI_ON;
}

LOADER static void lines_start()
{
	rcc.ahb1_enable |= CLOCK_GPIO_A | CLOCK_GPIO_B | CLOCK_CRC;
	rcc.apb2_enable |= CLOCK_USART1 | CLOCK_SPI6;
	/* ST's boot loader has used some of them. */
	rcc.ahb1_reset = CLOCK_GPIO_A | CLOCK_GPIO_B | CLOCK_CRC;
	rcc.ahb1_reset = 0;
	rcc.apb2_reset = CLOCK_USART1;
	rcc.apb2_reset = 0;
	rcc.clocks2 &= ~USART1_CLOCK_MASK;
	gpio_a.function[0] = A_FUNCTIONS_LOW;
	gpio_a.function[1] = A_FUNCTIONS_HIGH;
	gpio_a.mode = A_MODES;
	gpio_b.function[0] = B_FUNCTIONS_LOW;	/* PB3 has the mode for it after a reset */
	serial.rate = APB2_HZ / SERIAL_RATE;
	serial.config1 = SERIAL_9_BITS | SERIAL_PARITY | SERIAL_SENDS | SERIAL_ON;
	link_start();
}

/* ---- the link ---- */

/* What comes under one select. False when it is no whole frame. */
LOADER static bool frame_comes()
{
	uint16_t *const halves = reinterpret_cast<uint16_t *>(&work.frame);
	unsigned count = 0;

	for (;;) {
		const bool over = gpio_a.input & SELECT;	/* before the look at what has come */

		if (link.status & SPI_HAS_TWO) {
			const uint16_t half = link.data;

			if (count < sizeof(LoaderFrame) / sizeof half)
				halves[count] = half;
			count++;
		} else if (over && count != 0) {
			return count == sizeof(LoaderFrame) / sizeof(uint16_t) && !(link.status & (SPI_LOST | SPI_LEFT)) &&
				work.frame.sum == loader_sum(work.frame);
		}
	}
}

LOADER static void answer()
{
	LoaderAnswer a;
	uint8_t *const bytes = reinterpret_cast<uint8_t *>(&a);
	uint8_t check = LOADER_ANSWER_CHECK;

	a.state = work.state;
	a.count = 0;
	a.first = 0;
	a.missing = work.missing;
	a.reserved = 0;
	if (work.missing != 0) {
		while (!work.wanted[a.first])
			a.first++;
		while (a.count < LOADER_RUN_MAX && work.wanted[a.first + a.count])
			a.count++;
	}
	for (unsigned i = 0; i < sizeof a; i++) {
		if (i == offsetof(LoaderAnswer, check))
			bytes[i] = check;
		check ^= bytes[i];
		wait(serial.status, SERIAL_ROOM, SERIAL_ROOM);
		serial.send = bytes[i];
	}
}

/* ---- the flash ---- */

/* The sectors of the next round, and what they still need. What the RAM has of them from the round before is not wanted
   again. */
LOADER static void plan()
{
	uint32_t changed = 0;

	for (uint32_t block = 0; block < work.blocks; block++)
		if (!block_right(block, flash_place(block)))
			changed |= 1 << sector_of(block);
	work.state = LOADER_DONE;
	if (changed == 0)
		return;
	work.round = 1 | (changed & ((1 << SMALL_SECTORS) - 1)) | 1 << (HIGHEST_BIT - __builtin_clz(changed));
	work.last = (changed & ~work.round) == 0;
	for (uint32_t block = 0; block < work.blocks; block++) {
		uint32_t *const kept = ram_place(block);

		if (!(work.round >> sector_of(block) & 1) || block_right(block, kept))
			continue;
		block_copy(kept, flash_place(block));
		if (!block_right(block, kept)) {
			work.wanted[block] = 1;
			work.missing++;
		}
	}
	work.state = work.missing != 0 ? LOADER_WANTS : LOADER_FULL;
}

LOADER static void flash_wait()
{
	__asm__ volatile("dsb" ::: "memory");
	wait(flash.status, FLASH_BUSY, 0);
}

LOADER static void sector_erase(unsigned sector)
{
	flash.control = FLASH_WORDS | FLASH_ERASE | sector << FLASH_SECTOR_SHIFT;
	flash.control |= FLASH_START;
	flash_wait();
}

/* From its end to its start. */
LOADER static void sector_program(unsigned sector)
{
	flash.control = FLASH_WORDS | FLASH_PROGRAM;
	for (uint32_t block = work.blocks; block-- != 0;) {
		const uint32_t *from = ram_place(block);
		volatile uint32_t *to = flash_place(block);

		if (sector_of(block) != sector)
			continue;
		for (unsigned i = LOADER_BLOCK_WORDS; i-- != 0;)
			if (from[i] != ERASED) {
				to[i] = from[i];
				flash_wait();
			}
	}
}

LOADER static void round_write()
{
	if (flash.control & FLASH_LOCK) {
		flash.key = FLASH_KEY1;
		flash.key = FLASH_KEY2;
	}
	flash.status = FLASH_ERRORS;
	sector_erase(0);
	for (unsigned sector = 1; sector < SECTORS; sector++)
		if (work.round >> sector & 1) {
			sector_erase(sector);
			sector_program(sector);
		}
	if (work.last)
		sector_program(0);
	flash.control = FLASH_LOCK;
}

/* ---- the program ---- */

LOADER static void table_want()
{
	for (uint32_t block = work.blocks; block < work.end; block++)
		work.wanted[block] = 1;
	work.missing = work.end - work.blocks;
}

LOADER static void block_take(uint32_t block)
{
	const uint32_t *const data = work.frame.data;

	if (!work.wanted[block])
		return;
	if (block >= work.blocks)
		block_copy(&work.table[(block - work.blocks) * LOADER_BLOCK_WORDS], data);
	else if (block_right(block, data))
		block_copy(ram_place(block), data);
	else
		return;
	work.wanted[block] = 0;
	if (--work.missing != 0)
		return;
	if (block < work.blocks) {
		work.state = LOADER_FULL;
		return;
	}
	if (crc_of(work.table, work.blocks) == header.table_crc)
		plan();
	else
		table_want();
	link_start();
}

extern "C" [[noreturn]] LOADER void dsp_loader()
{
	__asm__ volatile("cpsid i" ::: "memory");
	code_cache_empty = 0;
	__asm__ volatile("dsb" ::: "memory");
	core_config |= CODE_CACHE_ON;
	__asm__ volatile("dsb\n isb" ::: "memory");
	clock_start();
	lines_start();

	work.blocks = header.blocks;
	work.end = work.blocks + (work.blocks + LOADER_BLOCK_WORDS - 1) / LOADER_BLOCK_WORDS;
	for (uint8_t &wanted : work.wanted)
		wanted = 0;
	table_want();
	work.state = LOADER_WANTS;
	if (!(flash.option & FLASH_ONE_BANK)) {
		work.state = LOADER_TWO_BANKS;
		work.missing = work.end = 0;
	}

	for (;;) {
		if (!frame_comes()) {
			link_start();
		} else if (work.frame.kind < work.end) {
			block_take(work.frame.kind);
		} else if (work.frame.kind == LOADER_ASK) {
			answer();
		} else if (work.frame.kind == LOADER_WRITE && work.state == LOADER_FULL) {
			round_write();
			plan();
			link_start();
		}
	}
}

__asm__(
	"	.section .text.dsp_loader,\"ax\",%progbits\n"
	"	.balign 4\n"
	"	.global dsp_loader_end\n"
	"dsp_loader_end:\n"
	"	.text\n");
