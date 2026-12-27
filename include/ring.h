/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "FreeRTOS.h"
#include "portable.h"
#include "queue.h"
#include <new>

/* 64 in 1.11: a store or a load holds the App Task for up to two seconds, and a sequencer with MIDI Clock sends more. */
constexpr uint32_t BTQ_ENTRIES = 512;

template <typename T, int32_t N>
class OwnedRing {
public:
	OwnedRing();
	virtual ~OwnedRing();
	T *buffer;
	int32_t capacity;	/* cells */
	volatile int32_t read;	/* index of the oldest cell */
	volatile int32_t write;	/* index of the next free cell */
	volatile int32_t count;
};

template <typename T, int32_t N>
inline OwnedRing<T, N>::OwnedRing() : capacity(N), read(0), write(0), count(0)
{
	T *cells = static_cast<T *>(pvPortMalloc(N * sizeof(T)));

	for (int32_t i = 0; i < N; i++)
		new (&cells[i]) T;
	buffer = cells;
}

/* A MIDI message of three bytes: {status, data1, data2}. */
struct MidiTriplet {
	uint8_t other0[3];
};

/* A cell of the byte triplet queue, zero when the queue is made. */
struct QueuedTriplet : MidiTriplet {
};

/* The USB MIDI packet queue: 64 event packets of 4 bytes. */
typedef OwnedRing<uint32_t, 64> RingQueue;

typedef OwnedRing<QueuedTriplet, BTQ_ENTRIES> ByteTripletQueue;

template <> ByteTripletQueue::OwnedRing();
