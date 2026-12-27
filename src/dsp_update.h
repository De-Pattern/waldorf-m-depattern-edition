/* Firmware update of the DSPs: commands of the update protocol (host_update.h, PROTOCOL.md). */
#pragma once
#include <stdint.h>

enum {
	DSP_WANTED = 0x1C,	/* first block, count: the M wants these UPDATE_BLOCKs, or 0: it has all and the DSPs write */
	DSP_BEGIN = 0x1D,	/* length and first two words of the image, CRC of its table; answered with DSP_WANTED, or REPLY for
				   block 0 */
	DSP_VERSIONS = 0x1E,	/* answered with DSP_VERSIONS_REPLY */
	DSP_VERSIONS_REPLY = 0x1F,	/* number of DSPs in use, then a text and a 0 for each of the two */
};

/* Sees a message that starts F0 7D 4D; false when the command is not about the DSPs. */
bool dsp_update_message(const uint8_t *message, unsigned length);
/* The DSPs are stopped, and only messages of the update count until the M restarts. */
bool dsp_updating();
/* In each round of the main loop: the installation that DSP_BEGIN asked for. */
void dsp_update_check();
