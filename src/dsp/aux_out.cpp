/* The aux outputs of the voices, two bits each in a shift register: data on PA0, clock on PA1. */
#include "dsp_feature.h"
#include "platform.h"

enum : uint32_t {
	DATA_PIN = 1 << 0,
	CLOCK_PIN = 1 << 1,
	PIN_LOW = 16,		/* the upper half of the register sets pins low */
	SETTLE_READS = 64,	/* two microseconds or so */
};
/* GPIOA of the STM32F767 (RM0410). */
static const volatile uint32_t &pins = *reinterpret_cast<const volatile uint32_t *>(0x40020010);
static volatile uint32_t &pins_set = *reinterpret_cast<volatile uint32_t *>(0x40020018);

/* The load needs a variable: a cast to void does not read through a reference. */
static void settle()
{
	for (unsigned i = 0; i < SETTLE_READS; i++) {
		[[maybe_unused]] const uint32_t level = pins;
	}
}

/* 1.11 takes 2 ms for a bit, and there is no sound for the 32 ms of a change. The register needs no such time: the other
   half of the clock lasts less than a tenth of a microsecond in 1.11. */
void shift_reg_write_byte(uint8_t byte)
{
	for (unsigned bit = 1 << 7; bit != 0; bit >>= 1) {
		pins_set = (byte & bit ? DATA_PIN : DATA_PIN << PIN_LOW) | CLOCK_PIN << PIN_LOW;
		settle();
		pins_set = CLOCK_PIN;
		settle();
	}
}
