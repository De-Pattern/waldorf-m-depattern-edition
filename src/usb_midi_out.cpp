/* The USB MIDI output. 1.11 sent each packet of four bytes in a transfer of its own, 171 of them for a sound, and with a
   host that is there but reads nothing a SysEx message stopped the M. */
#include <string.h>
#include "feature.h"
#include "midi.h"
#include "usb.h"

enum {
	/* A transfer has room for 16. It is always a short one, so a host that asks for more bytes at a time has it at once. */
	PACKETS_MAX = 15,
	SYSEX_BYTES = 3,		/* in a packet */
	AWAY_MS = 50,			/* a transfer that takes longer: nobody reads */
};

FEATURE_RAM static volatile bool away;

/* The USB interrupt has a priority the kernel's critical sections let through. */
static inline void interrupts_off() { __asm__ volatile("cpsid i" ::: "memory"); }
static inline void interrupts_on() { __asm__ volatile("cpsie i" ::: "memory"); }

static void forget(UsbMidiTx &tx)
{
	interrupts_off();
	tx.queue.read = 0;
	tx.queue.write = 0;
	tx.queue.count = 0;
	interrupts_on();
}

/* While no transfer is under way: the next one, if anything waits. */
static void transfer_next(UsbMidiTx &tx)
{
	RingQueue &queue = tx.queue;
	uint32_t packets[PACKETS_MAX];
	int count = 0;

	interrupts_off();
	for (; count < PACKETS_MAX && queue.count != 0; count++) {
		const int next = queue.read + 1;

		packets[count] = queue.buffer[queue.read];
		queue.read = next < queue.capacity ? next : 0;
		queue.count = queue.count - 1;
	}
	tx.busy = count != 0;
	interrupts_on();
	if (count != 0)
		tx.transmit(reinterpret_cast<uint8_t *>(packets), count * USB_MIDI_PACKET_SIZE);
}

void UsbMidiTx::onTransmissionComplete()
{
	away = false;
	transfer_next(*this);
}

void usb_midi_tx_queue_packet(UsbMidiTx *tx, const uint8_t *packet)
{
	RingQueue &queue = tx->queue;

	if (queue.count >= queue.capacity) {
		forget(*tx);
		tx->busy = 0;	/* also when the end of a transfer was missed */
	}
	interrupts_off();
	memcpy(&queue.buffer[queue.write], packet, USB_MIDI_PACKET_SIZE);
	const int next = queue.write + 1;

	queue.write = next < queue.capacity ? next : 0;
	queue.count = queue.count + 1;
	interrupts_on();
	if (!tx->busy)
		transfer_next(*tx);
}

/* False when nobody reads: then nothing waits in the queue any more. */
static bool room_wait(UsbMidiTx &tx)
{
	const uint32_t since = Milliseconds::now();

	while (tx.queue.count >= tx.queue.capacity) {
		away = away || Milliseconds::now() - since > AWAY_MS;
		if (away) {
			forget(tx);
			return false;
		}
	}
	return true;
}

/* {u16 length, the bytes from F0 to F7}. */
void usb_midi_send_sysex(UsbMidiTx *tx, uint16_t *message)
{
	const uint8_t *bytes = reinterpret_cast<const uint8_t *>(message + 1);
	const int length = *message;

	if (mcu::USB::get().getStatus() != mcu::USB::Status::CONFIGURED) {
		forget(*tx);
		tx->busy = 0;
		return;
	}
	for (int at = 0; at < length; at += SYSEX_BYTES) {
		const int left = length - at, count = left < SYSEX_BYTES ? left : SYSEX_BYTES;
		uint8_t packet[USB_MIDI_PACKET_SIZE] = {
			static_cast<uint8_t>(left > SYSEX_BYTES ? USB_CIN_SYSEX_CONTINUE : USB_CIN_SYSEX_CONTINUE + left)};

		for (int i = 0; i < count; i++) {
			const bool status = at + i == 0 || at + i == length - 1;

			packet[1 + i] = status ? bytes[at + i] : bytes[at + i] & MIDI_DATA_MAX;
		}
		if (!room_wait(*tx))
			return;
		usb_midi_tx_queue_packet(tx, packet);
	}
}
