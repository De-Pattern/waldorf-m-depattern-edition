/* Installs the firmware of the DSPs from the SD card. 1.11 took minutes for each DSP and had a menu row for each. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "app_task.h"
#include "dsp_boot.h"
#include "dsp_card.h"
#include "dsp_install.h"
#include "host_data.h"
#include "midi.h"
#include "notice.h"
#include "storage_files.h"
#include "ui_views.h"

enum : uint32_t {
	DFU_VENDOR = 0x12E6,
	DFU_DSP = 0x25,			/* the product */
	NO_FILE_SHOW_MS = 2000,
	TEXT_BYTES = 24,
};

/* What a DfuSe file with one image has in front of it (UM0391) and behind it. */
struct __attribute__((packed)) DfuHead {
	uint8_t prefix[10], targets, target_prefix[270];
	uint32_t elements, address, bytes;
};
struct DfuTail {
	uint16_t version, product, vendor, format;
	uint8_t mark[4];
	uint32_t crc;			/* of all in front of it, inverted */
};
static_assert(sizeof(DfuHead) == 293 && sizeof(DfuTail) == 16, "UM0391 2");

FEATURE_RAM static struct {
	FIL *file;
	uint32_t bytes;			/* of the image */
	uint32_t blocks;
} card;

static uint32_t crc_of(uint32_t crc, const void *data, uint32_t count)
{
	return crc32_update(crc, static_cast<const uint8_t *>(data), count);
}

static bool file_read(uint32_t at, void *data, uint32_t count)
{
	UINT got;

	return f_lseek(card.file, at) == FR_OK && f_read(card.file, data, count, &got) == FR_OK && got == count;
}

static uint32_t bytes_in(uint32_t block)
{
	const uint32_t left = card.bytes - block * LOADER_BLOCK_BYTES;

	return left < LOADER_BLOCK_BYTES ? left : LOADER_BLOCK_BYTES;
}

/* Behind the end of the image is FF. */
static bool block_read(uint32_t block, uint32_t *words)
{
	memset(words, 0xFF, LOADER_BLOCK_BYTES);
	return file_read(sizeof(DfuHead) + block * LOADER_BLOCK_BYTES, words, bytes_in(block));
}

/* Reads all of it. Nothing has stopped yet. */
static bool file_right(DspImage &image, DfuTail &tail)
{
	DfuHead head;
	uint32_t words[LOADER_BLOCK_WORDS];
	uint32_t crc;

	if (!file_read(0, &head, sizeof head) || head.targets != 1 || head.elements != 1 || head.address != DSP_FLASH_BASE ||
	    sizeof head + head.bytes + sizeof tail != f_size(card.file))
		return false;
	crc = crc_of(0, &head, sizeof head);
	card.bytes = head.bytes;
	card.blocks = (head.bytes + LOADER_BLOCK_BYTES - 1) / LOADER_BLOCK_BYTES;
	image = {card.blocks, 0};
	for (uint32_t block = 0; block < card.blocks; block++) {
		uint32_t block_crc;

		if (!block_read(block, words) || (block == 0 && !dsp_image_right(card.bytes, words)))
			return false;
		crc = crc_of(crc, words, bytes_in(block));
		block_crc = crc_of(0, words, sizeof words);
		image.table_crc = crc_of(image.table_crc, &block_crc, sizeof block_crc);
	}
	return file_read(sizeof head + head.bytes, &tail, sizeof tail) &&
		crc_of(crc, &tail, offsetof(DfuTail, crc)) == ~tail.crc && tail.vendor == DFU_VENDOR && tail.product == DFU_DSP;
}

/* A block of the image, or one of the table behind it with the CRCs of 64 blocks. */
static bool card_blocks(unsigned first, unsigned count)
{
	LoaderFrame frame;
	uint32_t words[LOADER_BLOCK_WORDS];

	for (frame.kind = first; frame.kind < first + count; frame.kind++) {
		uint32_t block = (frame.kind - card.blocks) * LOADER_BLOCK_WORDS;

		if (frame.kind < card.blocks) {
			if (!block_read(frame.kind, frame.data))
				return false;
		} else {
			for (uint32_t &crc : frame.data) {
				if (block < card.blocks && !block_read(block, words))
					return false;
				crc = block < card.blocks ? crc_of(0, words, sizeof words) : 0;
				block++;
			}
		}
		dsp_block_send(frame);
	}
	return true;
}

static bool ok_pressed()
{
	for (;;) {
		SystemEvent event;

		midi_in_and_panel_poll();
		if (!system_event_pop(&event) || event.type != UI_EVT_BUTTON || event.value != 1)
			continue;
		if (event.code == BTN_OK || event.code == BTN_CANCEL)
			return event.code == BTN_OK;
	}
}

void dsp_card_update()
{
	FIL file;
	DspImage image;
	DfuTail tail;
	char text[TEXT_BYTES];
	bool found;

	card.file = &file;
	popup_say(dsp_install_title, "Checking", "");
	found = f_open(&file, str_m_dsp_firmware_dfu, FA_READ) == FR_OK;
	if (!found || !file_right(image, tail)) {
		popup_say(dsp_install_title, "", found ? "Wrong or damaged file" : str_no_fw_file_found_abort);
		vTaskDelay(NO_FILE_SHOW_MS);
	} else {
		snprintf(text, sizeof text, str_dsp_fw_on_card_n_n_n, tail.version >> 8, tail.version >> 4 & 15, tail.version & 15);
		popup_say(dsp_install_title, text, str_ok_flash_cancel_abort);
		if (ok_pressed())
			dsp_install_end(dsp_install(image, card_blocks));
	}
	widget_clear(&popup_window);
	screen_queue_post_redraw();
}
