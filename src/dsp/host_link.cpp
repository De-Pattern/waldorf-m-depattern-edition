/* The link from the host. A block arrives in pieces: the DMA fills one half of a small buffer in the DTCM RAM while the
   interrupt copies the other. So the data cache needs no care, and a block can go to any address: the Transitions lie on
   the stack of app_main, where a cache line is shared with other variables. */
#include "host_link.h"
#include "../dsp_block.h"
#include "debug_printf.h"
#include "ram.h"
#include "sample_files.h"
#include "wavetable.h"

enum {
	PIECE_WORDS = 32,
	PIECE_BYTES = PIECE_WORDS * 4,
	SETTLE_READS = 32,		/* of a register, a microsecond or so */
};
static_assert(+BATCH_STEP == +PIECE_WORDS);
/* The registers of the STM32F767 that this file uses (RM0410): GPIOA, USART1, SPI6 and DMA2 with its stream 6. */
struct Gpio {
	volatile uint32_t mode, output_type, speed, pull, input;
};
struct Usart {
	volatile uint32_t config1, config2, config3, baud, guard, timeout, request, status, clear, receive, transmit;
};
struct Spi {
	volatile uint32_t config1, config2, status, data;
};
struct DmaFlags {
	volatile uint32_t low, high, clear_low, clear_high;
};
struct DmaStream {
	volatile uint32_t config, count, peripheral, memory;
};
static const Gpio &gpio_a = *reinterpret_cast<const Gpio *>(0x40020000);
static Usart &usart1 = *reinterpret_cast<Usart *>(0x40011000);
static Spi &spi6 = *reinterpret_cast<Spi *>(0x40015400);
static DmaFlags &dma2 = *reinterpret_cast<DmaFlags *>(0x40026400);
static DmaStream &stream = *reinterpret_cast<DmaStream *>(0x400264A0);

enum : uint32_t {
	SELECT_PIN = 1 << 4,		/* PA4 */
	USART_TRANSMIT_EMPTY = 1 << 7,
	SPI_ENABLE = 1 << 6,
	SPI_RECEIVE_ONLY = 1 << 10,
	SPI_RECEIVED = 3 << 9,		/* SR: what the receive FIFO holds */
	SPI_RECEIVE_DMA = 1 << 0,
	STREAM_ENABLE = 1 << 0,
	STREAM_HALF_INTERRUPT = 1 << 3,
	STREAM_END_INTERRUPT = 1 << 4,
	STREAM_CIRCULAR = 1 << 8,
	STREAM_MODE = STREAM_CIRCULAR | STREAM_HALF_INTERRUPT | STREAM_END_INTERRUPT,
	/* of stream 6 in the high flags */
	FLAG_HALF = 1 << 20,
	FLAG_END = 1 << 21,
	FLAGS = 0x3D << 16,
};

/* ST's HAL, which receives the frames */
struct __DMA_HandleTypeDef;
extern "C" void HAL_DMA_IRQHandler(__DMA_HandleTypeDef *);
extern __DMA_HandleTypeDef dma2_stream6_handle;

/* In the DTCM RAM where 1.11 built wavetables. */
struct LinkRam {
	uint32_t pieces[2][PIECE_WORDS];
	uint32_t batch[BATCH_FRAMES];
};
static LinkRam &link_ram = *reinterpret_cast<LinkRam *>(wt_scratch_in);

FEATURE_RAM static struct {
	uint32_t *to;			/* 0: nowhere */
	uint32_t sum;
	volatile uint16_t pieces;	/* still to come; 0: the link takes frames */
	uint16_t length, number;
	uint8_t half;			/* of the buffer, the next to fill up */
	uint8_t what;
	bool batch;
} block;
FEATURE_RAM static struct {
	volatile uint16_t count;	/* frames; 0: none waits */
	uint16_t next;
} batch;

void host_link_init()
{
	spi6.config1 = spi6.config1 | SPI_RECEIVE_ONLY;
}

static void answer(uint8_t byte)
{
	while (!(usart1.status & USART_TRANSMIT_EMPTY))
		;
	usart1.transmit = byte;
}

/* The next things on the link are the pieces of a block. The stream is free: a frame has just ended. */
static void block_expect(uint32_t *to, unsigned pieces, bool is_batch)
{
	block.to = to;
	block.batch = is_batch;
	block.half = 0;
	block.sum = 0;
	block.length = pieces;
	block.pieces = pieces;
	dma2.clear_high = FLAGS;
	stream.peripheral = reinterpret_cast<uint32_t>(&spi6.data);
	stream.memory = reinterpret_cast<uint32_t>(link_ram.pieces);
	stream.count = sizeof link_ram.pieces;
	stream.config = stream.config | STREAM_MODE;
	stream.config = stream.config | STREAM_ENABLE;
	spi6.config2 = spi6.config2 | SPI_RECEIVE_DMA;
}

void host_block_drop()
{
	block.to = nullptr;
}

const uint8_t *host_batch_frame()
{
	return batch.next < batch.count ? reinterpret_cast<const uint8_t *>(&link_ram.batch[batch.next]) : nullptr;
}

void host_batch_next()
{
	if (++batch.next == batch.count)
		batch.count = 0;
}

/* The link takes frames again. */
static void block_end()
{
	block.pieces = 0;
	spi6.config2 = spi6.config2 & ~SPI_RECEIVE_DMA;
	stream.config = stream.config & ~STREAM_ENABLE;
	while (stream.config & STREAM_ENABLE)
		;
	stream.config = stream.config & ~STREAM_MODE;
	dma2.clear_high = FLAGS;
	host_link_receive_start();
}

void DMA2_Stream6_IRQHandler()
{
	if (block.pieces == 0) {
		host_msg_word = *reinterpret_cast<uint32_t *>(host_msg_dma_buf);
		HAL_DMA_IRQHandler(&dma2_stream6_handle);
		return;
	}
	while (block.pieces != 0) {
		const uint32_t flag = block.half == 0 ? FLAG_HALF : FLAG_END;
		const uint32_t *from = link_ram.pieces[block.half];

		if (!(dma2.high & flag))
			return;
		dma2.clear_high = flag;
		block.half ^= 1;
		/* The next frame can follow at once: the link goes first, the copy of the last piece after it. */
		if (block.pieces == 1)
			block_end();
		else
			block.pieces = block.pieces - 1;
		uint32_t sum = block.sum;
		for (int i = 0; i < PIECE_WORDS; i++)
			sum = block_sum(sum, from[i]);
		block.sum = sum;
		if (block.to) {
			words_copy(block.to, from, PIECE_BYTES);
			block.to += PIECE_WORDS;
		}
	}
}

/* The name of the HAL. */
extern "C" void HAL_SPI_RxCpltCallback(__SPI_HandleTypeDef *) __attribute__((alias("host_link_rx_complete")));

static bool queue_push(uint32_t frame)
{
	const uint8_t head = host_msg_ring[HOST_MSG_RING_HEAD], next = head + 1;

	if (next == host_msg_ring[HOST_MSG_RING_TAIL])
		return false;
	reinterpret_cast<uint32_t *>(host_msg_ring)[head] = frame;
	host_msg_ring[HOST_MSG_RING_HEAD] = next;
	return true;
}

/* The answer to the sum of the last block. A batch runs when this frame has its turn. */
static uint8_t block_checked(uint16_t check)
{
	if (block_check(block.sum) != check)
		return BLOCK_WRONG;
	if (!block.batch)
		return sample_block_done(block.what, block.number) ? BLOCK_READY : BLOCK_LATER;
	/* Without a place to go it came while the one before it ran, and that one can be done by now. */
	if (!block.to || batch.count != 0 || !queue_push(host_msg_word))
		return BLOCK_LATER;
	batch.next = 0;
	batch.count = block.length * BATCH_STEP;
	return BLOCK_READY;
}

/* 1.11's, with the frames of a block. They do not wait for the queue. */
void host_link_rx_complete(__SPI_HandleTypeDef *)
{
	const uint8_t *frame = reinterpret_cast<const uint8_t *>(&host_msg_word);
	const uint16_t number = frame[2] | frame[3] << 8;

	if (frame[0] == FRAME_BATCH) {
		block_expect(batch.count == 0 ? link_ram.batch : nullptr, (frame[1] + 1) / BATCH_STEP, true);
		return;
	}
	if (frame[0] == FRAME_BLOCK) {
		uint32_t *to;
		const uint8_t state = sample_block(frame[1], number, &to);

		if (state == BLOCK_READY) {
			block.what = frame[1];
			block.number = number;
			block_expect(to, BLOCK_BYTES / PIECE_BYTES, false);
		} else {
			host_link_receive_start();
		}
		answer(state);
		return;
	}
	if (frame[0] == FRAME_BLOCK_CHECK) {
		const uint8_t state = block_checked(number);

		host_link_receive_start();
		answer(state);
		return;
	}
	if (!queue_push(host_msg_word))
		debug_printf(dbg_msg_overrun);
	else if (frame[0] == FRAME_FILE)
		sample_file_arrives(frame[1]);
	host_link_receive_start();
}

/* The chip select is up, but the link is in the middle of a frame or of a block. */
static bool link_inside()
{
	const uint32_t left = stream.count;

	if (!(gpio_a.input & SELECT_PIN) || (dma2.high & (FLAG_HALF | FLAG_END)))
		return false;
	if (block.pieces != 0)
		return block.pieces != block.length || left != sizeof link_ram.pieces;
	return left != 0 && left != HOST_FRAME_SIZE;
}

/* The host broke a block off, or the link lost a clock edge. In 1.11 all later frames were out of step then. The SPI
   starts again, for it can be in the middle of a byte. */
static void link_watch()
{
	if (!link_inside())
		return;
	__asm__ volatile("cpsid i");
	/* The last byte can still be on its way to the RAM. */
	for (int i = 0; i < SETTLE_READS; i++)
		(void)gpio_a.input;
	if (link_inside()) {
		spi6.config1 = spi6.config1 & ~SPI_ENABLE;
		while (spi6.status & SPI_RECEIVED)
			(void)spi6.data;
		if (block.pieces != 0) {
			block.sum = ~block.sum;
			block_end();
		} else {
			stream.config = stream.config & ~STREAM_ENABLE;
			while (stream.config & STREAM_ENABLE)
				;
			dma2.clear_high = FLAGS;
			stream.count = HOST_FRAME_SIZE;
			stream.config = stream.config | STREAM_ENABLE;
			spi6.config1 = spi6.config1 | SPI_ENABLE;
		}
	}
	__asm__ volatile("cpsie i");
}

/* 1.11's, and the link: the main loop would be too late for it. */
void SysTick_Handler()
{
	uwTick = uwTick + 1;
	link_watch();
}
