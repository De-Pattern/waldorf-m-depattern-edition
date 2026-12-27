/* The installation of firmware in the DSPs, whoever sends it: USB (dsp_update.cpp) or the SD card (dsp_card.cpp). */
#pragma once
#include <stdint.h>
#include "dsp_loader.h"
#include "host_update.h"

extern const char dsp_install_title[];

struct DspImage {
	uint32_t blocks, table_crc;	/* as LoaderHeader has them */
};

/* Checks the length of an image and its first two words: the end of the DSP RAM and an address within itself. */
bool dsp_image_right(uint32_t bytes, const uint32_t *words);

/* Gets `count` blocks from `first` on, those of the table included, and hands each to dsp_block_send. It may leave some
   out: they are wanted again. count 0: the DSPs have all they need and write it. False ends the installation. */
typedef bool (*DspBlocks)(unsigned first, unsigned count);

/* Stops the DSPs and installs an image in all of them. dsp_install_end has to follow. */
UpdateStatus dsp_install(const DspImage &image, DspBlocks source);
/* `frame` has the number of the block and its data. */
void dsp_block_send(LoaderFrame &frame);
/* Tells how it went and restarts the M. */
[[noreturn]] void dsp_install_end(UpdateStatus status);
