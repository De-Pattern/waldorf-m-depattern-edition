/* Standby: the display backlight, the panel LEDs and the LFO LEDs go to 0 after the set time without panel
   input, and back to the Global brightness on the next panel event. */
#include "panel_settings.h"
#include "board.h"
#include "display.h"
#include "event_ring.h"
#include "micros.h"
#include "moving.h"
#include "panel.h"
#include "system.h"

/* Time runs in units of 2^20 us. */
enum { UNIT_SHIFT = 20, UNITS_PER_MINUTE = 57, QUIET_UNITS = 2 };

FEATURE_RAM uint8_t standby_minutes;
FEATURE_RAM static bool asleep;
FEATURE_RAM static uint32_t last_input;

static uint32_t now()
{
	return micros_since_boot() >> UNIT_SHIFT;
}

static void lights(bool on)
{
	lcd.backlight_channel->setCompare(on ? ss_brightness.display : 0);
	led_pwm_channel->setCompare(on ? ss_brightness.leds : 0);
	ss_brightness.lfo_leds = on ? global_brightness.lfo_leds : 0;	/* the main loop shows these */
	asleep = !on;
}

void standby_wake()
{
	if (asleep)
		lights(true);
}

bool standby_input(uint32_t type, uint32_t value)
{
	bool only_wakes = asleep && (type == UI_EVT_ENCODER || (type == UI_EVT_BUTTON && value == 1));

	last_input = now();
	picture_hands_on();
	standby_wake();
	return only_wakes;
}

bool standby_quiet()
{
	return now() - last_input > QUIET_UNITS;
}

void standby_check()
{
	if (!asleep && standby_minutes != 0 && now() - last_input >= standby_minutes * UNITS_PER_MINUTE)
		lights(false);
}
