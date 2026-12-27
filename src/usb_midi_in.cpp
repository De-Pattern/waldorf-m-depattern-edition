/* The USB MIDI input: the endpoint's receive routine and the SysEx queue between it and the App task. */
#include <string.h>
#include "usb_midi_in.h"
#include "event_ring.h"
#include "file_change.h"
#include "micros.h"
#include "midi.h"
#include "sysex.h"
#include "sysex_in.h"
#include "usb.h"

extern uint64_t midi_usb_clock_last_us;	/* time of the last MIDI Clock byte on USB */

enum {
	TRANSFER_MAX = 64,		/* a full-speed bulk transfer */
	CODE_INDEX_MASK = 15,
	STAMP_BYTES = 2,
	LENGTH_BYTES = 2,
	HEADER_BYTES = STAMP_BYTES + LENGTH_BYTES,
	TRANSFER_PACKETS = TRANSFER_MAX / USB_MIDI_PACKET_SIZE,
	/* What a transfer adds to the queue at most: in each packet a message of three bytes, on an even place. */
	TRANSFER_ROOM = TRANSFER_PACKETS * (HEADER_BYTES + 4),
	ROUND_MS = 100,			/* a round of the main loop that takes longer: a function of the menus */
};

/* ---- the queue: 1.11's SysEx buffer of 12 KiB, with the messages back to back as {u16 stamp, u16 length, bytes}.
   sysex_dispatch takes the length and the bytes; the stamp is the number of channel messages that came before. A message
   goes where the last one ended; with the queue empty, to the start, so one as long as the buffer still fits. One that
   reaches the end of the buffer moves to the start when the messages waiting leave room there. While the messages waiting
   leave too little of it, the next transfer stays in the endpoint and the host sends no more. A message longer than the
   buffer is dropped, and in a long round of the main loop also one without room: whoever sends to the M is not held up for
   seconds. ---- */

/* head: where the next message starts; tail: the oldest waiting; wrap: where the messages before a jump back to
   the start end, or 0; start and size: the message being received. Between messages start is head. */
FEATURE_RAM static struct {
	volatile uint32_t head, tail, wrap, count;
	uint32_t start, size;
	volatile uint16_t messages;	/* channel messages queued since the start, modulo 65536 */
	volatile bool held;		/* a transfer is in the endpoint still */
	uint32_t round;			/* when the last round of the main loop came here, ms */
} q;

/* The USB interrupt has a priority the kernel's critical sections let through. */
static inline void interrupts_off() { __asm__ volatile("cpsid i" ::: "memory"); }
static inline void interrupts_on() { __asm__ volatile("cpsie i" ::: "memory"); }

static uint8_t *buffer() { return usb_midi_device.rx.sysex_buffer; }
static uint32_t even(uint32_t at) { return (at + 1) & ~1u; }

/* The oldest message is the one at the start, once those before the jump are done. */
static void queue_unwrap()
{
	if (q.wrap != 0 && q.tail >= q.wrap) {
		q.tail = 0;
		q.wrap = 0;
	}
}

static void queue_start()
{
	if (q.start != q.head)		/* the last message moved to the start and never ended there */
		q.wrap = 0;
	queue_unwrap();
	if (q.count == 0) {
		q.head = 0;
		q.tail = 0;
		q.wrap = 0;
	}
	q.start = q.head;
	q.size = HEADER_BYTES;
}

/* Adds a byte to the message; false when there is no room. */
static bool queue_put(uint8_t value)
{
	bool behind = q.count == 0 || q.wrap == 0;	/* the waiting messages lie before this one */

	if (q.start + q.size >= (behind ? SYSEX_IN_BUF_SIZE : q.tail)) {
		if (!behind || q.start == 0 || (q.count != 0 && q.size + 1 >= q.tail))
			return false;
		memmove(buffer(), buffer() + q.start, q.size);
		q.wrap = q.start;
		q.start = 0;
	}
	buffer()[q.start + q.size++] = value;
	return true;
}

static void queue_end()
{
	uint16_t *header = reinterpret_cast<uint16_t *>(buffer() + q.start);

	header[0] = q.messages;
	header[1] = q.size - HEADER_BYTES;
	q.head = even(q.start + q.size);
	q.start = q.head;
	q.count = q.count + 1;
}

/* Waiting makes room only as long as there are messages to handle. */
static bool transfer_fits(const ByteTripletQueue &channel)
{
	const uint32_t end = q.start + q.size + TRANSFER_ROOM;

	if (channel.count + TRANSFER_PACKETS > channel.capacity)
		return false;
	if (q.count == 0)
		return true;
	if (q.wrap != 0)
		return end < q.tail;
	return end < SYSEX_IN_BUF_SIZE || q.size + TRANSFER_ROOM < q.tail;
}

/* Handles the SysEx messages with at most this many channel messages before them, up to the first of those that only
   store and that many after it. */
static void dispatch_until(uint8_t *ui_context, uint16_t messages, uint32_t stores)
{
	while (q.count != 0) {
		interrupts_off();
		queue_unwrap();
		interrupts_on();
		uint16_t *header = reinterpret_cast<uint16_t *>(buffer() + q.tail);
		uint32_t length = header[1];
		uint8_t *message = reinterpret_cast<uint8_t *>(&header[1]);

		if (static_cast<int16_t>(header[0] - messages) > 0 || (sysex_only_stores(message) && stores-- == 0))
			return;
		sysex_dispatch(ui_context, message);
		interrupts_off();
		q.tail = even(q.tail + HEADER_BYTES + length);
		q.count = q.count - 1;
		interrupts_on();
	}
}

void usb_sysex_dispatch(uint8_t *ui_context)
{
	q.round = Milliseconds::now();
	/* Channel messages that came since the last look are still waiting, and SysEx behind them waits too. */
	interrupts_off();
	uint16_t before = q.messages - usb_midi_device.rx_queue->count;
	interrupts_on();
	/* One store in a round of the main loop, and none while the flash is not done with the last ones. */
	dispatch_until(ui_context, before, file_change_waits() ? 0 : 1);
	interrupts_off();
	if (q.held)
		usb_midi_device.rx.onReceptionComplete();
	interrupts_on();
}

void usb_sysex_only()
{
	ByteTripletQueue &channel = *usb_midi_device.rx_queue;

	interrupts_off();
	channel.read = channel.write;
	channel.count = 0;
	interrupts_on();
	usb_sysex_dispatch(nullptr);
}

void usb_sysex_before(uint8_t *ui_context, bool stored)
{
	interrupts_off();
	uint16_t before = q.messages - usb_midi_device.rx_queue->count - 1;
	interrupts_on();
	dispatch_until(ui_context, before, stored ? UINT32_MAX : 0);
}

/* ---- the endpoint ---- */

/* The time since the last MIDI Clock, for midi_realtime_handler. */
static void clock_byte()
{
	SystemClockRing &ring = system_clock_ring;
	uint64_t now = micros_since_boot();

	if (ring.count != ring.capacity) {
		uint8_t head = ring.head, next = head + 1;

		ring.cells[head] = static_cast<uint32_t>(now) - static_cast<uint32_t>(midi_usb_clock_last_us);
		ring.head = next == ring.capacity ? 0 : next;
		ring.count = ring.count + 1;
	}
	midi_usb_clock_last_us = now;
}

static void message(ByteTripletQueue &queue, const uint8_t *bytes)
{
	if (queue.count == queue.capacity)
		return;
	memcpy(&queue.buffer[queue.write], bytes, 3);
	int32_t write = queue.write + 1;

	queue.write = write >= queue.capacity ? 0 : write;
	queue.count = queue.count + 1;
	q.messages = q.messages + 1;
}

/* Packets of four bytes: the code index, then a message or up to three bytes of a SysEx message. What follows of a
   SysEx message without room is no channel message: it would fill their queue, and notes be lost. */
void UsbMidiRx::onReceptionComplete()
{
	uint8_t transfer[TRANSFER_MAX];

	q.held = !transfer_fits(queue) && Milliseconds::now() - q.round < ROUND_MS;
	if (q.held)
		return;
	uint32_t size = *reinterpret_cast<volatile uint16_t *>(USB_PMA_BASE + bufferDescriptorAddress + USB_BTABLE_COUNT_RX) &
		USB_COUNT_MASK;

	receive(transfer, size);	/* and the host may send the next */
	for (uint32_t i = 0; i < size; i++)
		if (transfer[i] == MIDI_CLOCK)
			clock_byte();
	for (const uint8_t *packet = transfer; packet + USB_MIDI_PACKET_SIZE <= transfer + size; packet += USB_MIDI_PACKET_SIZE) {
		uint8_t status = packet[1];

		if (status == MIDI_STATUS_SYSEX) {
			queue_start();
			sysex_active = 1;
		} else if (status > MIDI_DATA_MAX && status != MIDI_STATUS_EOX) {
			message(queue, &packet[1]);
			continue;
		}
		uint32_t code = packet[0] & CODE_INDEX_MASK;
		uint32_t bytes = code == USB_CIN_SYSEX_END_2 ? 2 : code == USB_CIN_SINGLE_BYTE || code == USB_CIN_SYSEX_END_1 ? 1 : 3;

		for (uint32_t i = 1; i <= bytes && sysex_active; i++) {
			sysex_active = queue_put(packet[i]);
			if (sysex_active && packet[i] == MIDI_STATUS_EOX) {
				queue_end();
				sysex_active = 0;
			}
		}
	}
}
