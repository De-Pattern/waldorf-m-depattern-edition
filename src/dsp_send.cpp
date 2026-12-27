/* Frames and blocks to the DSPs. 1.11 sends each frame by itself, 10 us for four bytes: a sound has 240 of them. A batch goes
   out by DMA at 20 MHz, all of them in 0.4 ms. A DSP that got a block wrong takes it again at the 10 MHz of 1.11. */
#include "dsp_send.h"
#include <string.h>
#include "delay.h"
#include "dma.h"
#include "drivers.h"
#include "dsp_block.h"
#include "dsp_boot.h"
#include "sound_load.h"
#include "spi.h"
#include "storage_files.h"
#include "uart_ring.h"

enum {
	DSPS = 2,
	BOTH = 3,
	PIECES = 2,
	PIECE_FRAMES = TRANSFER_BLOCK_BYTES / sizeof(DspFrame),
	BATCH_LEAST = 24,	/* fewer are faster one at a time */
	ANSWER_MS = 5,		/* the DSP answers within an interrupt; a byte takes 0.1 ms */
	WAIT_MS = 1000,		/* the last batch can wait for the wavetables of another part */
	TRIES = 4,
	NO_BLOCK = 0xff,	/* in FRAME_BLOCK: a DSP answers BLOCK_LATER */
};
static_assert(PIECES * PIECE_FRAMES == +BATCH_FRAMES);

/* Request 1 of channel 3 is SPI1 (RM0394 table 41). */
enum : uint32_t {
	SPI_TX_REQUEST = 1,
	SPI_TX_REQUEST_SHIFT = 8,
	REQUEST_MASK = 15,
	DMA_FROM_MEMORY = 1 << 4,
	DMA_NEXT_ADDRESS = 1 << 7,
};

static DmaChannel &feed = dma1.channels[2].channel;
/* What goes out next, and the frames of a batch. The SD card functions of 1.11 read through them too. */
static int16_t *const pieces[PIECES] = {trans_read_buf, wt_read_buf};

FEATURE_RAM static struct {
	uint16_t count;		/* frames that wait */
	bool collects;
	bool known;		/* the DSPs have answered a frame that 1.11 does not know */
} batch;

unsigned dsps_all()
{
	return system_dsp_count == DSPS ? BOTH : 1;
}

static void frame_out(const DspFrame &frame, unsigned dsps)
{
	if (dsps == BOTH)
		dsp_link_pins.dsp1.low();
	dsp_link_send(&frame, !(dsps & 1));
	dsp_link_pins.dsp1.high();
}

int dsp_ask(const DspFrame &frame, unsigned dsp)
{
	dsp_route_pin_write(dsp);
	dsp_uart_rx_ring.clearBuffer();
	dsp_link_send(&frame, dsp);
	for (unsigned ms = 0; ms < ANSWER_MS;) {
		const int answer = dsp_uart_byte(1);

		switch (answer) {
		case BLOCK_READY:
		case BLOCK_WRONG:
		case BLOCK_LATER:
		case BLOCK_HAVE:
		case FILE_HAVE:
			return answer;
		}
		if (answer < 0)
			ms++;
		sound_load_poll();
	}
	return 0;
}

bool dsps_take_blocks()
{
	static const DspFrame question = {FRAME_BLOCK, NO_BLOCK, 0, 0};

	if (!batch.known) {
		batch.known = true;
		for (unsigned dsp = 0; dsp < system_dsp_count; dsp++)
			batch.known = batch.known && dsp_ask(question, dsp) == BLOCK_LATER;
	}
	return batch.known;
}

static void spi_clock_set(uint32_t clock)
{
	spi1.config1 = (spi1.config1 & ~SPI_CLOCK_MASK) | clock;
}

/* Nothing but the App task sends to the DSPs, so no frame comes in between. Without `read` the pieces are full already. */
static uint16_t block_out(unsigned dsps, bool slow, void (*read)(uint32_t &at, uint8_t *to, uint32_t size), uint32_t at, uint32_t left)
{
	uint32_t sum = 0;

	if (dsps & 1)
		dsp_link_pins.dsp0.low();
	if (dsps & 2)
		dsp_link_pins.dsp1.low();
	spi_clock_set(slow ? SPI_10_MHZ : SPI_20_MHZ);
	dma1.select = (dma1.select & ~(REQUEST_MASK << SPI_TX_REQUEST_SHIFT)) | SPI_TX_REQUEST << SPI_TX_REQUEST_SHIFT;
	feed.config = 0;
	feed.peripheral = reinterpret_cast<uint32_t>(&spi1.data);
	spi1.config2 |= SPI_TX_DMA;
	for (unsigned i = 0; left != 0; i ^= 1) {
		const uint32_t *words = reinterpret_cast<const uint32_t *>(pieces[i]);
		const uint32_t size = left < TRANSFER_BLOCK_BYTES ? left : TRANSFER_BLOCK_BYTES;

		feed.config = 0;
		feed.memory = reinterpret_cast<uint32_t>(words);
		feed.count = size;
		feed.config = DMA_FROM_MEMORY | DMA_NEXT_ADDRESS | DMA_ENABLE;
		for (unsigned k = 0; k < size / sizeof *words; k++)
			sum = block_sum(sum, words[k]);
		left -= size;
		if (read && left != 0)
			read(at, reinterpret_cast<uint8_t *>(pieces[i ^ 1]), TRANSFER_BLOCK_BYTES);
		while (feed.count != 0)
			;
	}
	while (spi1.status & (SPI_BUSY | SPI_TX_LEFT))
		;
	feed.config = 0;
	spi1.config2 &= ~SPI_TX_DMA;
	spi_clock_set(SPI_10_MHZ);
	dsp_link_pins.dsp0.high();
	dsp_link_pins.dsp1.high();
	return block_check(sum);
}

uint16_t dsps_block_send(unsigned dsps, bool slow, void (*read)(uint32_t &at, uint8_t *to, uint32_t size), uint32_t at)
{
	read(at, reinterpret_cast<uint8_t *>(pieces[0]), TRANSFER_BLOCK_BYTES);
	return block_out(dsps, slow, read, at, BLOCK_BYTES);
}

unsigned dsps_block_wrong(unsigned dsps, uint16_t sum, bool &later)
{
	const DspFrame check = {FRAME_BLOCK_CHECK, 0, static_cast<uint8_t>(sum), static_cast<uint8_t>(sum >> 8)};

	later = false;
	for (unsigned dsp = 0; dsp < DSPS; dsp++) {
		if (!(dsps >> dsp & 1))
			continue;
		const int answer = dsp_ask(check, dsp);

		if (answer == BLOCK_READY)
			dsps &= ~(1 << dsp);
		later |= answer == BLOCK_LATER;
	}
	return dsps;
}

/* A DSP that does not answer can have the batch all the same. It may take the same values twice. */
static void batch_out()
{
	const unsigned count = batch.count, frames = (count + BATCH_STEP - 1) / BATCH_STEP * BATCH_STEP;
	const DspFrame begin = {FRAME_BATCH, static_cast<uint8_t>(frames - 1), 0, 0};
	const uint32_t start = Milliseconds::now();
	unsigned left = dsps_all(), wrong = 0;

	batch.count = 0;
	if (count >= BATCH_LEAST && dsps_take_blocks()) {
		for (unsigned i = count; i < frames; i++)
			reinterpret_cast<DspFrame *>(pieces[i / PIECE_FRAMES])[i % PIECE_FRAMES] = {};
		while (left != 0 && wrong < TRIES && Milliseconds::now() - start < WAIT_MS) {
			bool later;

			frame_out(begin, left);
			delay_us64(BATCH_PAUSE_US);
			left = dsps_block_wrong(left, block_out(left, wrong != 0, nullptr, 0, frames * sizeof(DspFrame)), later);
			if (later)
				vTaskDelay(1);
			else
				wrong++;
		}
	}
	for (unsigned i = 0; left != 0 && i < count; i++)
		frame_out(reinterpret_cast<const DspFrame *>(pieces[i / PIECE_FRAMES])[i % PIECE_FRAMES], left);
}

void dsp_frame_before()
{
	if (batch.count != 0)
		batch_out();
	sound_load_poll();
}

void dsps_link_send(const DspFrame &frame)
{
	if (!batch.collects) {
		frame_out(frame, dsps_all());
		return;
	}
	sound_load_poll();
	if (batch.count == BATCH_FRAMES)
		batch_out();
	reinterpret_cast<DspFrame *>(pieces[batch.count / PIECE_FRAMES])[batch.count % PIECE_FRAMES] = frame;
	batch.count++;
}

void dsp_batch_begin()
{
	batch.collects = true;
}

void dsp_batch_end()
{
	batch.collects = false;
	dsp_frame_before();
}
