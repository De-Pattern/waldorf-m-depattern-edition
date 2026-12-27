/* The system bootloader of a DSP (dsp_boot.h), for the firmware update of the DSPs. */
#include "dsp_boot.h"
#include "drivers.h"
#include "feature.h"
#include "micros.h"

enum : uint32_t {
	US_PER_MS = 1000,

	BL_SYNC = 0x7F,
	BL_ACK = 0x79,
	BL_READ_MEMORY = 0x11,
	BL_GO = 0x21,
	BL_WRITE_MEMORY = 0x31,
	COMMAND_BYTES = 2,
	ADDRESS_BYTES = 5,

	ENTER_ATTEMPTS = 5,
	RESET_HOLD_MS = 20,
	BOOT_SETTLE_MS = 100,
	ROUTE_SETTLE_MS = 50,
	ACK_MS = 30,
	BYTE_MS = 5,
	WRITE_MS = 50,			/* 256 bytes take 25 ms on the line */

	GPIOD_BRR_ADDRESS = 0x48000C28,
	BOOT0_PINS = 1u << 6 | 1u << 8,	/* PD6 and PD8 */
	SCB_AIRCR_ADDRESS = 0xE000ED0C,
	AIRCR_SYSTEM_RESET = 0x05FA0004,	/* VECTKEY, SYSRESETREQ */
};

/* 1.11 has no function that tells how many bytes wait: it reads the count in place. */
struct RxRing : mcu::UART_Receiver_INT {
	static int waiting(mcu::UART_Receiver_INT &ring) { return (ring.*(&RxRing::rxBuffer)).count; }
};

int dsp_uart_byte(uint32_t ms)
{
	uint32_t start = micros_since_boot();

	while (RxRing::waiting(dsp_uart_rx_ring) <= 0)
		if (static_cast<uint32_t>(micros_since_boot()) - start > ms * US_PER_MS)
			return -1;
	return dsp_uart_rx_ring.receive();
}

static bool send(const uint8_t *bytes, unsigned count, uint32_t ms)
{
	dsp_uart_tx_ring.transmit(const_cast<uint8_t *>(bytes), count);
	return dsp_uart_byte(ms) == static_cast<int>(BL_ACK);
}

static bool command(uint8_t c)
{
	uint8_t bytes[COMMAND_BYTES] = {c, static_cast<uint8_t>(~c)};

	return send(bytes, COMMAND_BYTES, ACK_MS);
}

/* A command that takes an address: the high byte first, then the XOR of the four. */
static bool command_at(uint8_t c, uint32_t address)
{
	uint8_t bytes[ADDRESS_BYTES] = {};

	for (unsigned i = 0; i < ADDRESS_BYTES - 1; i++, address <<= 8) {
		bytes[i] = address >> 24;
		bytes[ADDRESS_BYTES - 1] ^= bytes[i];
	}
	return command(c) && send(bytes, ADDRESS_BYTES, ACK_MS);
}

/* The line of a DSP that starts can carry a byte before the ACK: on a real M the voice expansion sends one nearly each time. */
static bool sync_ack()
{
	for (int byte; (byte = dsp_uart_byte(ACK_MS)) >= 0;)
		if (byte == BL_ACK)
			return true;
	return false;
}

/* Reset low, BOOT0 high, reset released: the bootloader takes its rate from the first byte. */
bool dsp_boot_enter(unsigned unit)
{
	static const uint8_t sync = BL_SYNC;

	dsp_route_pin_write(unit);
	vTaskDelay(ROUTE_SETTLE_MS);
	for (unsigned attempt = 0; attempt < ENTER_ATTEMPTS; attempt++) {
		dsp_pin_a_write(unit, 0);
		vTaskDelay(RESET_HOLD_MS);
		dsp_pin_b_set(unit);
		vTaskDelay(RESET_HOLD_MS);
		dsp_pin_a_write(unit, 1);
		vTaskDelay(BOOT_SETTLE_MS);
		dsp_uart_rx_ring.clearBuffer();
		dsp_uart_tx_ring.transmit(const_cast<uint8_t *>(&sync), 1);
		if (sync_ack())
			return true;
	}
	return false;
}

bool dsp_boot_read(uint32_t address, uint8_t *data, unsigned count)
{
	uint8_t length[COMMAND_BYTES] = {static_cast<uint8_t>(count - 1), static_cast<uint8_t>(~(count - 1))};

	if (!command_at(BL_READ_MEMORY, address) || !send(length, COMMAND_BYTES, ACK_MS))
		return false;
	for (unsigned i = 0; i < count; i++) {
		int byte = dsp_uart_byte(BYTE_MS);

		if (byte < 0)
			return false;
		data[i] = byte;
	}
	return true;
}

bool dsp_boot_write(uint32_t address, const void *data, unsigned count)
{
	uint8_t *const bytes = static_cast<uint8_t *>(const_cast<void *>(data));
	uint8_t length = count - 1, check = length;

	if (!command_at(BL_WRITE_MEMORY, address))
		return false;
	for (unsigned i = 0; i < count; i++)
		check ^= bytes[i];
	dsp_uart_tx_ring.transmit(&length, 1);
	dsp_uart_tx_ring.transmit(bytes, count);
	return send(&check, 1, WRITE_MS);
}

bool dsp_boot_go(uint32_t address)
{
	return command_at(BL_GO, address);
}

void dsp_boot_leave()
{
	*reinterpret_cast<volatile uint32_t *>(GPIOD_BRR_ADDRESS) = BOOT0_PINS;
	dsp_pin_a_write(0, 0);
	dsp_pin_a_write(1, 0);
	vTaskDelay(RESET_HOLD_MS);	/* the last reply leaves meanwhile */
	dsp_pin_a_write(0, 1);
	dsp_pin_a_write(1, 1);
	__asm__ volatile("dsb" ::: "memory");
	*reinterpret_cast<volatile uint32_t *>(SCB_AIRCR_ADDRESS) = AIRCR_SYSTEM_RESET;
	for (;;)
		;
}
