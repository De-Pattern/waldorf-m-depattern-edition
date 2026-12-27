/* Installs firmware in all DSPs at once. ST's boot loader takes 45 s for the blocks that change between two versions, for
   each DSP, since it has 115,200 baud and writes single bytes. Here it loads only a program of 1.4 KB into their RAM
   (dsp_loader.cpp). That one takes the blocks over the link and writes them in 3 s.

   The host never depends on a DSP. So an installation that broke off can be repeated, whatever it has left in the flash. */
#include <stdio.h>
#include "delay.h"
#include "dsp_boot.h"
#include "dsp_install.h"
#include "dsp_link.h"
#include "drivers.h"
#include "notice.h"
#include "spi.h"
#include "ui_views.h"

enum : uint32_t {
	DSPS = 2,
	EXPANSION = 1,
	DSP_STACK_TOP = 0x20080000,	/* first word of an image for the DSP; the RAM of the host ends at 20028000 */

	LOADER_STACK = 0x20040000,
	START_TRIES = 3,
	BLOCK_US = 50,			/* a DSP checks and keeps a block in 30 us */
	ANSWER_MS = 3,			/* the 8 bytes take 0.8 ms */
	WORK_MS = 30000,		/* writing takes 3 s, and 13 s with the longest times of the data sheet */
	STALLS = 200,			/* so many times without a new block, on a link with many errors, and it ends */
	WRITES = 8,			/* three for the most that an image can change */
	NOTHING_ASKED = ~0u,
	PERCENT = 100,
	FAILURE_SHOW_MS = 2000,
};

extern "C" const uint8_t dsp_loader_start[], dsp_loader_end[];
extern "C" void dsp_loader();

const char dsp_install_title[] = "DSP Update";

FEATURE_RAM static uint8_t dsps;	/* those that take part, a bit for each */

bool dsp_image_right(uint32_t bytes, const uint32_t *words)
{
	return bytes <= LOADER_BLOCKS_MAX * LOADER_BLOCK_BYTES && words[0] == DSP_STACK_TOP && words[1] - DSP_FLASH_BASE < bytes;
}

/* ---- the program in the DSPs ---- */

static bool loader_send(const DspImage &image)
{
	const uint32_t size = dsp_loader_end - dsp_loader_start, code = LOADER_ADDRESS + sizeof(LoaderHeader);
	const LoaderHeader header = {
		LOADER_STACK, code + reinterpret_cast<uintptr_t>(dsp_loader) - reinterpret_cast<uintptr_t>(dsp_loader_start),
		image.blocks, image.table_crc};

	if (!dsp_boot_write(LOADER_ADDRESS, &header, sizeof header))
		return false;
	for (uint32_t at = 0; at < size; at += DSP_BOOT_BYTES)
		if (!dsp_boot_write(code + at, dsp_loader_start + at, size - at < DSP_BOOT_BYTES ? size - at : DSP_BOOT_BYTES))
			return false;
	return dsp_boot_go(LOADER_ADDRESS);
}

/* The main DSP has to answer, and the voice expansion if the M has found one at its start. */
static bool loaders_start(const DspImage &image)
{
	dsps = 0;
	for (unsigned dsp = 0; dsp < DSPS; dsp++)
		dsp_pin_a_write(dsp, 0);
	for (unsigned dsp = 0; dsp < DSPS; dsp++) {
		for (unsigned i = 0; i < START_TRIES && !(dsps >> dsp & 1) && dsp_boot_enter(dsp); i++)
			dsps |= loader_send(image) << dsp;
		if (!(dsps >> dsp & 1) && dsp < system_dsp_count)
			return false;
	}
	return true;
}

/* All DSPs of the mask take the frame at once. */
static void frame_send(LoaderFrame &frame, unsigned mask)
{
	Pin *const selects[DSPS] = {&dsp_link_pins.dsp0, &dsp_link_pins.dsp1};
	const uint8_t *const bytes = reinterpret_cast<const uint8_t *>(&frame);

	frame.sum = loader_sum(frame);
	for (unsigned dsp = 0; dsp < DSPS; dsp++)
		if (mask >> dsp & 1)
			selects[dsp]->low();
	for (unsigned i = 0; i < sizeof frame; i++) {
		while (!(spi1.status & SPI_TX_ROOM))
			;
		*reinterpret_cast<volatile uint8_t *>(&spi1.data) = bytes[i];
	}
	while (spi1.status & (SPI_BUSY | SPI_TX_LEFT))
		;
	for (Pin *select : selects)
		select->high();
	delay_us64(BLOCK_US);
}

void dsp_block_send(LoaderFrame &frame)
{
	frame_send(frame, dsps);
}

static bool answer_read(LoaderAnswer &answer)
{
	uint8_t check = LOADER_ANSWER_CHECK;

	for (unsigned i = 0; i < sizeof answer; i++) {
		const int byte = dsp_uart_byte(ANSWER_MS);

		if (byte < 0)
			return false;
		reinterpret_cast<uint8_t *>(&answer)[i] = byte;
		check ^= byte;
	}
	return check == 0;
}

/* Waits while the DSP is at work. */
static bool ask(unsigned dsp, LoaderAnswer &answer)
{
	const uint32_t start = Milliseconds::now();
	LoaderFrame frame = {};

	frame.kind = LOADER_ASK;
	dsp_route_pin_write(dsp);
	do {
		dsp_uart_rx_ring.clearBuffer();
		frame_send(frame, 1 << dsp);
		if (answer_read(answer))
			return true;
		vTaskDelay(1);
	} while (Milliseconds::now() - start < WORK_MS);
	return false;
}

/* ---- the installation ---- */

UpdateStatus dsp_install(const DspImage &image, DspBlocks source)
{
	unsigned last = NOTHING_ASKED, all = 0, stalls = 0, writes = 0;
	LoaderFrame write = {};
	char text[8];

	popup_say(dsp_install_title, "Checking", "");
	if (!loaders_start(image))
		return UPDATE_NO_DSP;
	for (;;) {
		LoaderAnswer wants = {};
		unsigned missing = 0;
		bool full = false;

		for (unsigned dsp = 0; dsp < DSPS; dsp++) {
			LoaderAnswer answer;

			if (!(dsps >> dsp & 1))
				continue;
			if (!ask(dsp, answer))
				return UPDATE_NO_DSP;
			if (answer.state == LOADER_TWO_BANKS)
				return UPDATE_NO_ROOM;
			if (answer.state == LOADER_WANTS && wants.count == 0)
				wants = answer;
			full = full || answer.state == LOADER_FULL;
			missing += answer.missing;
		}
		if (wants.count != 0) {
			if (missing >= last && ++stalls == STALLS)
				return UPDATE_VERIFY_FAILED;
			if (wants.first < image.blocks) {
				if (missing > all)
					all = missing;
				snprintf(text, sizeof text, "%i %%", static_cast<int>(PERCENT * (all - missing) / all));
				popup_say(dsp_install_title, "Loading", text);
			}
			last = missing;
			if (!source(wants.first, wants.count))
				return UPDATE_VERIFY_FAILED;
		} else if (full) {
			if (writes++ == WRITES)
				return UPDATE_FLASH_ERROR;
			popup_say(dsp_install_title, "Writing", "Keep the power on");
			source(0, 0);
			write.kind = LOADER_WRITE;
			frame_send(write, dsps);
			last = NOTHING_ASKED;
			all = 0;
		} else {
			return UPDATE_VERIFIED;
		}
	}
}

void dsp_install_end(UpdateStatus status)
{
	if (status == UPDATE_VERIFIED) {
		popup_say(dsp_install_title, "Restarting", "");
	} else {
		popup_say(dsp_install_title, status == UPDATE_NO_DSP ? "No answer" : "Update failed", "Try again");
		vTaskDelay(FAILURE_SHOW_MS);
	}
	dsp_boot_leave();
}
