/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "ring.h"
#include "regs.h"
#include "host_data.h"
constexpr uint32_t USB_PMA_BASE = 0x40006C00;	/* packet memory */
constexpr uint32_t USB_BTABLE_COUNT_RX = 6;
constexpr uint32_t USB_COUNT_MASK = 0x3FF;
constexpr uint32_t USB_MIDI_PACKET_SIZE = 4;	/* cable and code index, then three MIDI bytes */
constexpr uint32_t USB_CIN_SYSEX_CONTINUE = 4;
constexpr uint32_t USB_CIN_SYSEX_END_1 = 5;	/* also single-byte system common */
constexpr uint32_t USB_CIN_SYSEX_END_2 = 6;
constexpr uint32_t USB_CIN_SINGLE_BYTE = 15;
constexpr uint32_t SYSEX_IN_BUF_SIZE = 12288;

/* USB MIDI bulk IN endpoint: a ring of 4-byte event
   packets at +24, +48 set while an endpoint write is outstanding. */
class UsbMidiTx : public mcu::USB_Endpoint {
	public:
	RingQueue queue;
	uint8_t busy;
	void onReset() override LABEL(usb_midi_in_open);
	void onTransmissionComplete() override LABEL(usb_midi_in_tx_done);
};

/* USB MIDI bulk OUT endpoint (the receive object): a byte triplet queue of received messages at +24, then
   the SysEx message being collected. */
class UsbMidiRx : public mcu::USB_Endpoint {
	public:
	ByteTripletQueue queue;
	uint16_t other48;
	uint8_t sysex_buffer[SYSEX_IN_BUF_SIZE];	/* the SysEx queue (usb_midi_in.cpp) */
	uint8_t sysex_active;
	void onReset() override LABEL(usb_midi_out_open);
	void onReceptionComplete() override LABEL(usb_midi_rx_packets);
	uint8_t other12339;
	uint32_t other12340;
};

struct UsbMidiDevice {
	ByteTripletQueue *rx_queue;
	UsbMidiTx *tx;
	uint32_t other8[41];
	UsbMidiRx rx;
};

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
static_assert(__builtin_offsetof(UsbMidiDevice, rx) == 172, "UsbMidiDevice");
#pragma GCC diagnostic pop
extern UsbMidiDevice usb_midi_device;
void usb_midi_tx_queue_packet(UsbMidiTx *tx, const uint8_t *packet) LABEL(usb_midi_tx_queue_packet);
void usb_midi_send_short(UsbMidiTx *tx, uint32_t message) LABEL(usb_midi_send_short);

/* Sends one SysEx message {u16 length, bytes} as USB-MIDI event packets (usb_midi_out.cpp). */
void usb_midi_send_sysex(UsbMidiTx *tx, uint16_t *message) LABEL(usb_midi_send_sysex);
