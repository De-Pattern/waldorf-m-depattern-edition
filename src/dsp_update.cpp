/* Firmware update of the DSPs over SysEx. The M asks for the blocks that a DSP does not have yet, up to 32 at a time, and
   hands each one on as it comes: the host has no room for an image of 760 KB. Behind the image comes the table with the
   CRC-32 of each block (dsp_loader.h), which the DSPs want first. */
#include "drivers.h"
#include "dsp_boot.h"
#include "dsp_install.h"
#include "dsp_link.h"
#include "dsp_update.h"
#include "system.h"
#include "usb_midi_in.h"

enum : uint32_t {
	DSPS = 2,
	SILENCE_MS = 500,		/* a block that has not come by then is lost */
	SILENT_RUNS = 20,		/* the computer has gone */
	WORD_DIGITS = 5,
	WORDS_AT = U_ARGS + LENGTH_DIGITS,
	TABLE_CRC_AT = WORDS_AT + 2 * WORD_DIGITS,
	BEGIN_MESSAGE = TABLE_CRC_AT + CRC_DIGITS + 1,

	VERSION_TEXT = 1,		/* 1.11 prints its number for every value, a DSP with this project's code its build */
	VERSION_BYTES = 24,
	VERSION_MS = 20,
	ASCII_LAST = '~',
};

FEATURE_RAM static struct {
	DspImage image;
	uint32_t first, wanted;		/* the blocks asked for: a bit for each that has not come */
	uint32_t heard;			/* when the last one came, ms */
	uint8_t silent;			/* runs of which no block has come */
	bool begun;			/* DSP_BEGIN has come, and the installation of its image has not started */
	bool running;
} update;

/* ---- the blocks ---- */

static bool usb_blocks(unsigned first, unsigned count)
{
	const uint32_t run = count == 0 ? 0 : ~0u >> (LOADER_RUN_MAX - count);
	uint8_t args[BLOCK_DIGITS + 1];

	update.first = first;
	update.wanted = run;
	update.heard = Milliseconds::now();
	*update_put_digits(args, first + 1, BLOCK_DIGITS) = count;
	update_send(DSP_WANTED, args, sizeof args);
	while (update.wanted != 0 && !update.begun && Milliseconds::now() - update.heard < SILENCE_MS) {
		vTaskDelay(1);
		usb_sysex_only();
	}
	update.silent = run != 0 && update.wanted == run ? update.silent + 1 : 0;
	return !update.begun && update.silent < SILENT_RUNS;
}

static void block(const uint8_t *b)
{
	const uint32_t number = update_digits(b + U_ARGS, BLOCK_DIGITS) - 1, bit = number - update.first;
	LoaderFrame frame;

	if (bit >= LOADER_RUN_MAX || !(update.wanted >> bit & 1))
		return;
	frame.kind = number;
	update_unpack(b + U_ARGS + BLOCK_DIGITS, frame.data);
	dsp_block_send(frame);
	update.wanted &= ~(1u << bit);
	update.heard = Milliseconds::now();
}

/* A new DSP_BEGIN starts it again. */
void dsp_update_check()
{
	UpdateStatus status;

	if (!update.begun)
		return;
	update.running = true;
	do {
		update.begun = false;
		update.silent = 0;
		status = dsp_install(update.image, usb_blocks);
	} while (update.begun);
	update_reply(0, status);
	dsp_install_end(status);
}

bool dsp_updating()
{
	return update.running;
}

/* ---- messages ---- */

static void begin(const uint8_t *b, unsigned length)
{
	const uint32_t bytes = update_digits(b + U_ARGS, LENGTH_DIGITS);
	const uint32_t words[] = {update_digits(b + WORDS_AT, WORD_DIGITS), update_digits(b + WORDS_AT + WORD_DIGITS, WORD_DIGITS)};

	if (length != BEGIN_MESSAGE || bytes % UPDATE_BLOCK_BYTES != 0) {
		update_reply(0, UPDATE_BAD_LENGTH);
	} else if (!dsp_image_right(bytes, words)) {
		update_reply(0, UPDATE_WRONG_IMAGE);
	} else {
		update.image = {bytes / UPDATE_BLOCK_BYTES, update_digits(b + TABLE_CRC_AT, CRC_DIGITS)};
		update.begun = true;
	}
}

/* The line each DSP prints about itself; the sound goes on. text: its build, or with 2 its load. */
static void versions(uint8_t text)
{
	uint8_t args[1 + DSPS * (VERSION_BYTES + 1)], *p = args;

	*p++ = system_dsp_count;
	for (unsigned dsp = 0; dsp < DSPS; dsp++) {
		int c;

		if (dsp >= system_dsp_count) {	/* nobody to wait for */
			*p++ = 0;
			continue;
		}
		dsp_route_pin_write(dsp);
		dsp_uart_rx_ring.clearBuffer();
		dsp_send_global_param(k::DSP_GLOBAL_VERSION_PRINT, text, dsp);
		for (unsigned i = 0; i < VERSION_BYTES && (c = dsp_uart_byte(VERSION_MS)) >= ' ' && c <= ASCII_LAST; i++)
			*p++ = c;
		*p++ = 0;
	}
	update_send(DSP_VERSIONS_REPLY, args, p - args);
}

bool dsp_update_message(const uint8_t *b, unsigned length)
{
	switch (b[U_COMMAND]) {
	case UPDATE_BLOCK:
		if (length == U_ARGS + BLOCK_DIGITS + UPDATE_PACKED_BYTES + 1)
			block(b);
		break;
	case DSP_BEGIN:
		begin(b, length);
		break;
	case DSP_VERSIONS:
		if (!update.running)
			versions(length > U_ARGS + 1 ? b[U_ARGS] : static_cast<uint8_t>(VERSION_TEXT));
		break;
	default:
		return false;
	}
	return true;
}
