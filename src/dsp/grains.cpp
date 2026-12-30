#include "grains.h"
#include <math.h>
#include <string.h>
#include "dsp_feature.h"
#include "echo_ring.h"

namespace grains {

namespace {

using shared::BLOCK;

constexpr float STEPS = 127, FEEDBACK_MOST = 0.95f;
constexpr float DAMPING = 0.25f;		/* a little in each round: long feedback gets softer, not harsher */
constexpr float ROOM = echo::RING - 3 * BLOCK;
constexpr float OUTPUT = 2;
constexpr float LOOP = 2.0f / 3;		/* three windows together are 1.5 */
constexpr float SIZE_LEAST = 128;
constexpr float REVERSED = 0.35f, OCTAVES_FROM = 0.6f, OCTAVES = 0.6f;	/* how many grains go so, with Scatter */

/* Close to Hann: grains that follow each other evenly are together as loud at every time. */
inline float window(float phase)
{
	const float q = phase < 0.5f ? 2 * phase : phase < 1 ? 2 - 2 * phase : 0;

	return q * q * (3 - 2 * q);
}

constexpr int GROUP = 4;			/* samples with one gain */
constexpr int PLACE_BITS = 14;		/* of the part of a place between two words */
constexpr int PLACE_ONE = 1 << PLACE_BITS;

/* A block of a grain. at: where it reads, as a place in the ring; it moves by speed, forwards or back. The window goes
   straight from its value at the start of the block to that at the end. */
inline void grain_add(State::Grain &g, float at, float speed, float *left, float *right)
{
	const float ends = at + speed * BLOCK, scale = 1 / (echo::RING_ONE * PLACE_ONE);
	const int first = (int)fminf(at, ends) - 1, last = (int)fmaxf(at, ends) + 1;
	const float from = window(g.phase) * scale, to = window(g.phase + g.speed * BLOCK) * scale;
	const float grow = (to - from) * ((float)GROUP / BLOCK);
	float one = from * g.side[0], two = from * g.side[1];
	const float one_step = grow * g.side[0], two_step = grow * g.side[1];
	const int step = (int)(speed * PLACE_ONE);

	const int turn = first < 0 ? (int)echo::RING : 0;
	const echo::Stretch line = echo::stretch_at(first + turn);

	if (last + turn < line.end) {
		const int whole = first + turn;
		const int16_t *words = line.words + whole;
		int place = (int)((at - (float)first) * PLACE_ONE);

		for (int i = 0; i < BLOCK / GROUP; i++, left += GROUP, right += GROUP) {
			_Pragma("GCC unroll 4")
			for (int n = 0; n < GROUP; n++) {
				/* Two words and their shares, each pair in one register. */
				const uint32_t part = place & (PLACE_ONE - 1);
				const uint32_t shares = PLACE_ONE + (part << 16) - part;
				const float v = (float)(int32_t)add_products(echo::two_words(words + (place >> PLACE_BITS)), shares, 0);

				left[n] += v * one;
				right[n] += v * two;
				place += step;
			}
			one += one_step;
			two += two_step;
		}
	} else {
		/* Over the edge of a piece, now and then: without the part between two words. */
		int place = (int)((at - (float)first) * PLACE_ONE);

		for (int i = 0; i < BLOCK / GROUP; i++, left += GROUP, right += GROUP) {
			for (int n = 0; n < GROUP; n++) {
				const int whole = first + turn + (place >> PLACE_BITS);
				const float v = (float)((whole < line.end ? line.words : line.more)[whole] * PLACE_ONE);

				left[n] += v * one;
				right[n] += v * two;
				place += step;
			}
			one += one_step;
			two += two_step;
		}
	}
	g.phase += g.speed * BLOCK;
	g.distance += g.step * BLOCK;
}

void start(State &s, const Settings &to, float scatter, float size)
{
	State::Grain &g = s.grain[s.next];
	float ratio = to.ratio;

	s.next = (s.next + 1) % GRAINS;
	if (scatter > OCTAVES_FROM && s.random.unit() < (scatter - OCTAVES_FROM) * OCTAVES / (1 - OCTAVES_FROM))
		ratio *= s.random.unit() < 0.5f ? 2 : 0.5f;
	if (s.random.unit() < scatter * REVERSED)
		ratio = -ratio;
	g.step = 1 - ratio;

	/* The way of a grain has to stay behind the newest word and in the ring. */
	const float way = g.step * size, before = way < 0 ? -way : 0, behind = way > 0 ? way : 0;
	const float most = ROOM - behind, least = BLOCK + 2 + before;
	const float jitter = scatter * scatter * s.random.unit() * (to.time + 2 * size);

	g.distance = fmaxf(fminf(to.time + before + jitter, most), least);
	g.phase = 0;
	g.speed = 1 / size;
	const float pan = scatter * s.random.sides();
	g.side[0] = 0.5f * (1 - pan);
	g.side[1] = 0.5f * (1 + pan);
}

}

void clear(State &s)
{
	echo::ring_clear();
	memset(&s, 0, sizeof s);
	s.random.state = RANDOM_SEED;
	for (State::Grain &g : s.grain)
		g.phase = 1;
}

void run(State &s, const float *in, shared::Sides out, const Settings &to)
{
	const float f = to.feedback, square = f * f, scatter = to.scatter * (1 / STEPS);
	/* Close to .25 sqrt(1 - g^2): the echoes together are as loud with every Feedback. */
	const float input_step = s.input.step((4194304 - 84 * square - 3.0f / 512 * square * square) * (0.5f / 8388608));
	const float loop_step = s.loop.step(f * (FEEDBACK_MOST / STEPS));

	float left[BLOCK], right[BLOCK];

	for (int i = 0; i < BLOCK; i++)
		left[i] = right[i] = 0;

	/* The grains read what was there before this block: they stay a block behind. */
	for (State::Grain &g : s.grain)
		if (g.phase < 1) {
			const float at = (float)s.write - g.distance;

			grain_add(g, at < 0 ? at + (float)echo::RING : at, 1 - g.step, left, right);
		}
	int16_t *line = echo::ring_word(s.write);

	/* In registers: the compiler cannot tell the state from the input. */
	float input = s.input.now, loop = s.loop.now, echo = s.echo, lost = s.lost;

	_Pragma("GCC unroll 4")
	for (int i = 0; i < BLOCK; i++) {
		const float one = left[i], two = right[i], sum = LOOP * (one + two);

		input += input_step;
		loop += loop_step;
		echo = sum + DAMPING * (echo - sum);
		line[i] = echo::ring_value(in[i] * input + loop * echo, lost);
		out[0][i] = OUTPUT * one;
		out[1][i] = OUTPUT * two;
	}
	s.input.now = input;
	s.loop.now = loop;
	s.echo = echo;
	s.lost = lost;
	s.write += BLOCK;
	if (s.write == echo::RING)
		s.write = 0;
	/* It plays from the next block on: this one has its work done. */
	s.wait -= BLOCK;
	if (s.wait <= 0) {
		/* The quickest grain, two octaves and more up, must find its way in the ring too. */
		const float size = fminf(fmaxf(2 * to.half_size, SIZE_LEAST), (ROOM * 0.9f) / (1 + 2 * to.ratio));

		start(s, to, scatter, size);
		s.wait += size * (1.0f / GRAINS) * (1 + 0.8f * scatter * s.random.sides());
	}
}

}
