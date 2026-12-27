/* 1.11 showed its banner for a second, asked the main DSP every half second, gave the voice expansion another second and
   counted one more down: 6.3 s to the main screen. Here the host listens. Both DSPs start together and print what they do,
   "RDY!" when the link is on. A frame that comes just at that moment would leave the link of 1.11 out of step for good, so
   the host sends none before that text, or before a silence too long for that moment. */
#include "dsp_start.h"
#include <stdlib.h>
#include "dsp_boot.h"
#include "drivers.h"
#include "dsp_link.h"
#include "event_ring.h"
#include "host_constants.h"
#include "host_data.h"
#include "micros.h"
#include "system.h"

enum {
	SPEAK_MS = 300,		/* a DSP that starts prints three lines in this time */
	START_MS = 4500,	/* after power-on; 1.11 is ready after 3.3 s */
	PAUSE_MS = 300,
	ANSWER_MS = 20,		/* a block of sound can come first */
	QUIET_MS = 2,
	NUMBER_DIGITS = 4,
	LEDS_ON = 255,
	DSP_GLOBAL_TEMPERATURE = 15,	/* prints the reading of its sensor */
};

static uint32_t now_ms()
{
	return micros_since_boot() / 1000;
}

/* The next byte from the DSP, or -1 when none comes within `ms`. The Screen Task draws meanwhile. */
static int next_byte(uint32_t ms)
{
	uint32_t start = now_ms();

	for (;;) {
		int byte = dsp_uart_byte(0);

		if (byte >= 0 || now_ms() - start > ms)
			return byte;
		vTaskDelay(1);
	}
}

/* Reads until `text` has come. False: the DSP was silent for `quiet` ms, or it is too late. */
static bool text_comes(const char *text, uint32_t quiet, uint32_t until)
{
	unsigned matched = 0;

	while (text[matched] != 0) {
		int byte = now_ms() < until ? next_byte(quiet) : -1;

		if (byte < 0)
			return false;
		matched = byte == text[matched] ? matched + 1 : byte == text[0];
	}
	return true;
}

static void route(unsigned dsp)
{
	dsp_route_pin_write(dsp);
	dsp_uart_rx_ring.clearBuffer();
}

/* The rest of a line. */
static void rest_forget()
{
	while (next_byte(QUIET_MS) >= 0)
		;
}

/* A DSP that is up prints "DEADBEEF" for a version query. */
static bool dsp_answers(unsigned dsp, uint32_t until)
{
	static const DspFrame query = {DSP_MSG_VERSION_QUERY, 0, 0, 0};

	for (;;) {
		dsp_link_send(&query, dsp);
		if (text_comes(str_deadbeef, ANSWER_MS, START_MS)) {
			rest_forget();
			return true;
		}
		if (now_ms() >= until)
			return false;
		text_comes("RDY!", PAUSE_MS, START_MS);
	}
}

/* A global parameter that makes a DSP print a number. */
static unsigned dsp_number(unsigned parameter, unsigned dsp)
{
	char text[NUMBER_DIGITS + 1] = {};

	dsp_send_global_param(parameter, 0, dsp);
	for (unsigned i = 0; i < NUMBER_DIGITS; i++) {
		int byte = next_byte(ANSWER_MS);

		if (byte < 0)
			break;
		text[i] = byte;
	}
	rest_forget();
	return strtol(text, nullptr, 16);
}

bool dsps_start(void **system_place)
{
	*system_place = &system_event_ring;
	route(1);
	bool expansion = text_comes("INI:", SPEAK_MS, now_ms() + SPEAK_MS);

	route(0);
	text_comes("RDY!", PAUSE_MS, START_MS);
	if (!dsp_answers(0, START_MS))
		return false;
	panel_led_shift_out(LEDS_ON);
	dsp_fw_version[0] = dsp_number(k::DSP_GLOBAL_VERSION_PRINT, 0);
	ss_load_slots.temperature = dsp_number(DSP_GLOBAL_TEMPERATURE, 0);
	/* The expansion has printed its last line while the host listened to the main DSP. */
	route(1);
	if (dsp_answers(1, expansion ? START_MS : 0)) {
		dsp_fw_version[1] = dsp_number(k::DSP_GLOBAL_VERSION_PRINT, 1);
		system_dsp_count = DSP_COUNT_DUAL;
		parts_reset();
	}
	return true;
}
