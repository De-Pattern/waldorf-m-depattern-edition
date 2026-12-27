/* The pots, encoders, buttons and LEDs of the panel. 1.11 looked at 3 of the 20 pots and 4 of the 40 buttons in a round of
   the main loop, and a pot was measured every 8 ms and averaged over 67. Here each is measured every 2 ms and averaged over
   16, and a button is seen in the next round. The LEDs took a tenth of the time of the processor, changed or not. */
#include "dma.h"
#include "event_ring.h"
#include "host_data.h"
#include "panel_scan.h"
#include "storage_files.h"
#include "system.h"


/* ---- the pots ---- */

enum {
	ROUNDS = 8,			/* measurements in an average */
	SAMPLES = POT_ADDRESSES * POT_INPUTS,
	SAMPLE_MAX = 4095,
	SCALED_MAX = 1023,
	/* The average has to go this far on, or back, to count. The values have half of the way back outside of each end, so
	   that both ends are reached. */
	WAY_ON = 4,
	WAY_BACK = 32,
	MARGIN = WAY_BACK / 2,
	/* From rest it is a move after more than this, or after this many steps on, each within a second. */
	REST = 63,
	REST_STEPS = 9,
	STEP_MS = 1000,
	SETTLE_MS = 700,		/* after the start the pots do not report yet */
};

struct Pot {
	int16_t center;		/* the average that counted last */
	int16_t moved;		/* the one at the last move */
	int16_t value;		/* the last value */
	uint8_t steps;
	bool down;		/* went down last */
	uint32_t step_ms;
};

/* In the memory of the records that 1.11 filtered in; its start writes there before the first round is measured. */
static struct Pots {
	uint16_t samples[ROUNDS][SAMPLES];
	Pot pots[POT_SLOTS];
} &analog = *reinterpret_cast<Pots *>(panel_pot_slots);
static_assert(sizeof(Pots) <= sizeof(PotSlot) * POT_SLOTS, "Pots");

/* Address and input of each pot: osc1 detune, wave1 env amount, osc2 detune, wave2 env amount, lfo1 rate, lfo2 rate, mix
   osc1, ringmod, osc2, noise, vcf cutoff, resonance, keytrack, env velocity, env amount, vca env velocity, env amount, glide
   rate, master volume, arp tempo. */
#define AT(address, input) (address) * POT_INPUTS + (input)
static const uint8_t pot_sample[POT_SLOTS] = {
	AT(0, 0), AT(1, 0), AT(2, 0), AT(3, 0), AT(4, 1), AT(5, 1), AT(4, 0), AT(7, 0), AT(6, 0), AT(5, 0),
	AT(0, 1), AT(1, 1), AT(4, 2), AT(5, 2), AT(6, 2), AT(1, 2), AT(2, 2), AT(3, 2), AT(0, 2), AT(2, 1),
};

FEATURE_RAM static struct {
	uint8_t round;		/* that is being measured */
	bool half;		/* which pots come next */
	bool settled;
	bool unsettled;		/* a button is not as last reported */
	uint32_t start_ms;
	uint8_t led[PANEL_LED_COUNT];	/* lit rows as set, plus 1 */
} panel;

void panel_mux_next_channel(mcu::ADC *, void *)
{
	const int address = (panel_mux.address + 1) % POT_ADDRESSES;

	panel_mux.address = address;
	panel_mux_select(panel_mux.address_pins, address);
	if (address == 0)
		panel.round = (panel.round + 1) % ROUNDS;
	DmaChannel &input = dma1.channels[0].channel;
	const uint32_t config = input.config;

	input.config = config & ~DMA_ENABLE;
	input.memory = reinterpret_cast<uint32_t>(&analog.samples[panel.round][address * POT_INPUTS]);
	input.count = POT_INPUTS;
	input.config = config;
}

static int pot_average(unsigned pot)
{
	const uint16_t *sample = &analog.samples[0][pot_sample[pot]];
	int sum = 0;

	for (int i = 0; i < ROUNDS; i++, sample += SAMPLES)
		sum += *reinterpret_cast<const volatile uint16_t *>(sample);
	return sum / ROUNDS;
}

/* The average, moved into the way back, over the range that leaves the margins. */
static int pot_scaled(int average, bool down)
{
	const int value = (average + (down ? MARGIN : -MARGIN)) * (SCALED_MAX + 2 * MARGIN) / SAMPLE_MAX - MARGIN;

	return value < 0 ? 0 : value > SCALED_MAX ? SCALED_MAX : value;
}

static void pot_check(unsigned number, uint32_t now)
{
	Pot &pot = analog.pots[number];
	const int average = pot_average(number), way = average - pot.center;

	if (!panel.settled) {
		pot = {static_cast<int16_t>(average), static_cast<int16_t>(average), static_cast<int16_t>(pot_scaled(average, false)),
		       0, false, now};
		return;
	}
	if (way <= (pot.down ? WAY_BACK : WAY_ON) && way >= (pot.down ? -WAY_ON : -WAY_BACK))
		return;
	pot.down = way < 0;
	pot.center = average;
	if (now - pot.step_ms >= STEP_MS)
		pot.steps = 0;
	else if (pot.steps <= REST_STEPS)
		pot.steps++;
	pot.step_ms = now;
	const int since_move = average - pot.moved;

	if (pot.steps <= REST_STEPS && since_move <= REST && since_move >= -REST)
		return;
	pot.moved = average;
	const int value = pot_scaled(average, pot.down);

	if (value == pot.value)
		return;
	pot.value = value;
	post_system_event(number, value, UI_EVT_POT);
}

/* ---- the encoders ---- */

/* Byte and bit of an input that the shift chain has read. */
#define IN(byte, bit) (byte) << 3 | (bit)
enum { INPUT_BIT = 7, INPUT_BYTE_SHIFT = 3, PHASE = 3, SWAPPED = 0x80 };

/* The lower of the two bits of an encoder, and whether they are the wrong way round: osc1 octave, semitone, wave1 wavetable,
   startwave, osc2 octave, semitone, wave2 wavetable, startwave, lfo1 and lfo2 shape, sound/system, single/multi, value 1 to
   4, env 1 to 8, arp pattern. */
static const uint8_t encoder_input[ENCODER_COUNT] = {
	IN(11, 0) | SWAPPED, IN(11, 2) | SWAPPED, IN(11, 4), IN(11, 6), IN(10, 0) | SWAPPED, IN(10, 6), IN(9, 0) | SWAPPED,
	IN(9, 2) | SWAPPED, IN(9, 4), IN(9, 6), IN(2, 6), IN(4, 4), IN(1, 0), IN(1, 4), IN(0, 0), IN(0, 4), IN(7, 0), IN(7, 2),
	IN(7, 6), IN(6, 2), IN(6, 4), IN(5, 0), IN(5, 2), IN(5, 6), IN(8, 6),
};

/* A quarter step, as 1.11 counts them: each within half a second of the one before adds up, and enough of them are a step,
   which counts several times when it comes soon after the last one. */
static void encoder_turned(unsigned number, EncoderState &encoder, int quarter, uint32_t now)
{
	const EncoderConfig &config = *encoder.config;

	if (now - encoder.last_step <= config.min_gap_ms && encoder.pending != 0)
		quarter += encoder.pending;
	else
		encoder.last_step = now;
	encoder.pending = quarter;
	if ((quarter < 0 ? -quarter : quarter) != config.steps_per_detent)
		return;
	const uint32_t since = now - encoder.last_detent;
	int step = quarter < 0 ? -1 : 1;

	encoder.pending = 0;
	encoder.last_detent = now;
	if (since < config.fast_ms)
		step *= since < config.faster_ms ? config.fast_factor : config.slow_factor;
	post_system_event(number, step, UI_EVT_ENCODER);
}

static void encoders_check(uint32_t now)
{
	const int8_t *quarters = reinterpret_cast<const int8_t *>(encoder_transition_table);

	for (unsigned i = 0; i < ENCODER_COUNT; i++) {
		const unsigned input = encoder_input[i] & ~SWAPPED;
		unsigned phase = panel_in.bytes[input >> INPUT_BYTE_SHIFT] >> (input & INPUT_BIT) & PHASE;
		EncoderState &encoder = panel_encoders[i];

		if (encoder_input[i] & SWAPPED)
			phase = phase >> 1 | (phase & 1) << 1;
		const int quarter = quarters[encoder.phase * (PHASE + 1) + phase];

		encoder.phase = phase;
		if (quarter != 0)
			encoder_turned(i, encoder, quarter, now);
	}
}

/* ---- the buttons ---- */

enum { BUTTON_SYNC = 18 /* reads 1 when pressed, the others 0 */, BOUNCE_MS = 19 };

static const uint8_t button_input[SWITCH_COUNT] = {
	IN(2, 3), IN(2, 2), IN(2, 1), IN(2, 0), IN(3, 7), IN(3, 6), IN(3, 5), IN(3, 4),		/* arp lfo env osc wav mix vcf vca */
	IN(3, 3), IN(3, 2), IN(3, 1), IN(3, 0), IN(4, 7), IN(4, 6), IN(4, 1), IN(4, 2),		/* cancel ok shift recall mode store prev next */
	IN(4, 0), IN(8, 3), IN(8, 0), IN(10, 3), IN(10, 2), IN(10, 4), IN(10, 5),		/* glide env sync, osc octave, semitone 1, 2 */
	IN(8, 1), IN(8, 2), IN(2, 4), IN(4, 3), IN(1, 2), IN(1, 3), IN(0, 2), IN(0, 3),		/* lfo 1, 2, sound, multi, value 1 to 4 */
	IN(7, 4), IN(7, 5), IN(6, 0), IN(6, 1), IN(6, 6), IN(6, 7), IN(5, 4), IN(5, 5), IN(2, 5),	/* env 1 to 8, arp pattern */
};

/* A button counts when two rounds have read the same, and then not again for 20 ms. */
static void buttons_check(const uint8_t *before, uint32_t now)
{
	panel.unsettled = false;
	for (unsigned i = 0; i < SWITCH_COUNT; i++) {
		const unsigned byte = button_input[i] >> INPUT_BYTE_SHIFT, bit = button_input[i] & INPUT_BIT;
		const unsigned read = panel_in.bytes[byte] >> bit & 1, pressed = read ^ (i != BUTTON_SYNC);
		ButtonDebounce &button = panel_button_debounce[i];

		if (button.level == pressed)
			continue;
		if ((before[byte] >> bit & 1) != read || now - button.tick <= BOUNCE_MS) {
			panel.unsettled = true;
			continue;
		}
		button.level = pressed;
		button.tick = now;
		post_system_event(i, pressed, UI_EVT_BUTTON);
	}
}

/* ---- the LEDs ---- */

enum { FULL = 255, LEVEL_SHIFT = 4, LED_UNUSED = 19 };

/* The bit of each LED in a row of the shift chain; the LFO LEDs have timers. */
static const uint8_t led_output[PANEL_LED_COUNT] = {
	IN(11, 6), IN(11, 5), IN(11, 4), IN(11, 3), IN(11, 2), IN(11, 1), IN(11, 0), IN(10, 7), IN(10, 5), IN(10, 4), IN(10, 3),
	IN(10, 2), IN(10, 1), IN(10, 0), IN(9, 6), IN(9, 5), IN(9, 4), IN(8, 3), IN(8, 7), IN(11, 7), IN(9, 7), IN(8, 6), IN(8, 5),
	IN(8, 4), IN(8, 2), 0, 0, IN(10, 6),
};

/* A level is a number of the 16 rows, spread evenly. */
void panel_led_set_level(uint32_t led, uint32_t on, uint32_t level)
{
	if (led == LED_LFO1 || led == LED_LFO2) {
		panel_lfo_leds[led - LED_LFO1]->setCompare(level);
		return;
	}
	if (led >= PANEL_LED_COUNT)
		return;
	const int lit = !on ? 0 : level == FULL ? PANEL_LED_ROWS : level >> LEVEL_SHIFT;

	if (panel.led[led] == lit + 1)
		return;
	panel.led[led] = lit + 1;
	const unsigned byte = led_output[led] >> INPUT_BYTE_SHIFT, mask = 1u << (led_output[led] & INPUT_BIT);

	for (int row = 0, sum = 0; row < static_cast<int>(PANEL_LED_ROWS); row++) {
		uint8_t &cell = panel_led_rows[row][byte];

		sum += lit;
		cell = sum & PANEL_LED_ROWS ? cell | mask : cell & ~mask;
		sum &= PANEL_LED_ROWS - 1;
	}
}

/* Off, on, or blinking, which is on in the second half of each period; for a time after an event the opposite. */
static void leds_show(uint32_t now)
{
	for (unsigned i = 0; i < PANEL_LED_COUNT; i++) {
		PanelLedRecord &led = button_led[i];
		bool on = led.mode == LED_ON;

		if (i == LED_LFO1 || i == LED_LFO2)
			continue;	/* lfo_leds.cpp */

		if (led.mode == LED_BLINKING)
			on = (led.period_ms ? now % led.period_ms : now) > led.period_ms / 2u;
		if (led.timed) {
			on = !on;
			if (led.expiry < now)
				led.timed = 0;
		}
		panel_led_set_level(i, on, led.level);
	}
}

/* ---- */

void panel_scan()
{
	const uint32_t now = Milliseconds::now();
	const bool first = panel.start_ms == 0;
	uint32_t before[PANEL_IN_BYTES / 4];

	for (unsigned i = 0; i < PANEL_IN_BYTES / 4; i++)
		before[i] = panel_in.words[i];
	panel_scan_step();
	sd_card_detect_and_init();
	if (first)
		panel.start_ms = now;
	for (unsigned i = panel.half; i < POT_SLOTS; i += 2)
		pot_check(i, now);
	panel.half = !panel.half;
	panel.settled = panel.settled || now - panel.start_ms > SETTLE_MS;
	/* The start has read the inputs before: the first round takes the encoders as they stand. */
	if (first || before[0] != panel_in.words[0] || before[1] != panel_in.words[1] || before[2] != panel_in.words[2]) {
		encoders_check(now);
		panel.unsettled = true;
	}
	if (panel.unsettled)
		buttons_check(reinterpret_cast<const uint8_t *>(before), now);
	leds_show(now);
}
