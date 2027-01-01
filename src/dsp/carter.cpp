#include "carter.h"
#include <math.h>
#include <string.h>
#include "dsp_feature.h"
#include "echo_ring.h"
#include "fastmath.h"

namespace carter {

namespace {

using shared::BLOCK;

constexpr float STEPS = 127, FEEDBACK_MOST = 0.95f;
constexpr int DELAY_LEAST = BLOCK + 1, DELAY_MOST = echo::RING - 2 * BLOCK;
constexpr int GROUP = 4;			/* samples with one gain */
constexpr float GAIN_ONE = 8192;		/* four taps at full level stay in 32 bits */
constexpr float GAIN_STEP = 0.1f;		/* of the way in a block, twice in a row: 7 ms to a half */
constexpr float SILENT = 0.004f;
const float across_steps[2] = {0, 1 / (0.02f * shared::SAMPLE_RATE)};	/* the loop takes 20 ms to another length */
constexpr float OUTPUT = 2;
constexpr float ALL_LEVEL = 0.41f;		/* twelve echoes at once are about as loud as the walk */
constexpr float WALK_FULL = 1.0f / 20;		/* the first steps of the knob lead from all taps to the walk */
constexpr float STEP_FIRST = BLOCK / (1.1f * shared::SAMPLE_RATE), STEP_OCTAVE = 5.0f / 127;

/* The random places of the taps, in 1/256 of the way to the last one, by column and row. */
constexpr uint8_t places[TAPS] = {37, 149, 82, 211, 21, 176, 62, 230, 127, 104, 48, 255};

/* A block of the ring that starts so many samples before the place where the next one goes. */
inline void block_read(uint32_t write, uint32_t delay, const int16_t *&from, int16_t *copy)
{
	const uint32_t place = write >= delay ? write - delay : write + echo::RING - delay;
	const echo::Stretch line = echo::stretch_at(place);

	from = line.words + place;
	if ((int)place + BLOCK <= line.end)
		return;
	for (int i = 0, at = place; i < BLOCK; i++, at++)
		copy[i] = (at < line.end ? line.words : line.more)[at];
	from = copy;
}

inline uint32_t packed(int low, int high)
{
	return (uint32_t)(low & 0xffff) | (uint32_t)high << 16;
}

/* Four taps for a block, over GAIN_ONE. gain: at its start, step: from one group of samples to the next. */
void four_taps(const int16_t *const word[ROWS], const int gain[ROWS], const int step[ROWS], float *to)
{
	const int16_t *a = word[0], *b = word[1], *c = word[2], *d = word[3];
	uint32_t ab = packed(gain[0], gain[1]), cd = packed(gain[2], gain[3]);
	const uint32_t ab_step = packed(step[0], step[1]), cd_step = packed(step[2], step[3]);

	for (int i = 0; i < BLOCK / GROUP; i++) {
		_Pragma("GCC unroll 2")
		for (int pair = 0; pair < GROUP / 2; pair++) {
			const uint32_t va = echo::two_words(a), vb = echo::two_words(b), vc = echo::two_words(c), vd = echo::two_words(d);

			to[0] = (float)(int32_t)add_products(packed_low(vc, vd), cd, add_products(packed_low(va, vb), ab, 0));
			to[1] = (float)(int32_t)add_products(packed_high(vc, vd), cd, add_products(packed_high(va, vb), ab, 0));
			a += 2, b += 2, c += 2, d += 2, to += 2;
		}
		ab = add_halves(ab, ab_step);
		cd = add_halves(cd, cd_step);
	}
}

/* How loud the pointers make a tap. */
inline float walked(const State &s, int x, int y)
{
	if (y == s.y)
		return x == s.x ? 1 : 0;
	return x == (s.x + 1) % COLUMNS && y == (s.y + 1) % ROWS ? 0.6f : 0;
}

}

void clear(State &s)
{
	echo::ring_clear();
	memset(&s, 0, sizeof s);
}

void run(State &s, const float *in, shared::Sides out, const Settings &to)
{
	const float f = to.feedback, square = f * f;
	const float input_step = s.input.step((4194304 - 84 * square - 3.0f / 512 * square * square) * (0.5f / 8388608));
	const float loop_step = s.loop.step(f * (FEEDBACK_MOST / STEPS));
	const float damping_step = s.damping.step(to.damping * shared::DAMPING_STEP);
	const float walk = fminf(to.walk * WALK_FULL, 1), spread = to.spread * (1 / STEPS);
	int16_t copy[BLOCK];
	const int16_t *word;

	float column[COLUMNS][BLOCK];

	/* The columns go one on with every step, the rows after four. */
	s.clock += STEP_FIRST * fastpow2(to.walk * STEP_OCTAVE);
	if (s.clock >= 1) {
		s.clock -= 1;
		s.x = (s.x + 1) % COLUMNS;
		if (++s.count == ROWS) {
			s.count = 0;
			s.y = (s.y + 1) % ROWS;
		}
	}
	/* One column after the other looks where its taps belong and how loud they are to be. */
	const float all = ALL_LEVEL - walk * ALL_LEVEL;

	s.turn = (s.turn + 1) % COLUMNS;
	for (int y = 0; y < ROWS; y++) {
		const int n = y * COLUMNS + s.turn;
		State::Tap &t = s.tap[n];
		const int wanted = (int)fminf(fmaxf(to.time * (float)(places[n] + 1) * (1.0f / 256), DELAY_LEAST), DELAY_MOST);

		/* A tap fades out before it goes to another place, one after the other: all at once would chop the sound. */
		if (t.delay != wanted && t.level < SILENT)
			t.delay = wanted;
		const bool moves = n == s.mover && t.delay != wanted;
		if (n == s.mover && !moves)
			s.mover = (n + 1) % TAPS;
		t.to = moves ? 0 : all + walk * walked(s, s.turn, y);
		if (n == TAPS - 1 && s.across == 0) {
			s.loop_next = wanted;
			if (s.loop_at == 0)
				s.loop_at = wanted;
		}
	}
	for (int x = 0; x < COLUMNS; x++) {
		const int16_t *from[ROWS];
		int16_t copies[ROWS][BLOCK];
		int gain[ROWS], step[ROWS], sounds = 0;

		for (int y = 0; y < ROWS; y++) {
			State::Tap &t = s.tap[y * COLUMNS + x];
			const float before = t.level;

			t.aim += (t.to - t.aim) * GAIN_STEP;
			t.level += (t.aim - before) * GAIN_STEP;
			gain[y] = (int)(before * GAIN_ONE);
			step[y] = (int)((t.level - before) * (GAIN_ONE * GROUP / BLOCK));
			sounds |= gain[y] | step[y];
			if ((gain[y] | step[y]) != 0)
				block_read(s.write, t.delay, from[y], copies[y]);
			else
				from[y] = echo::ring_word(0);
		}
		if (sounds != 0)
			four_taps(from, gain, step, column[x]);
		else
			for (float &v : column[x])
				v = 0;
	}
	constexpr float SCALE = OUTPUT / (GAIN_ONE * echo::RING_ONE);
	const float outer = SCALE * (1 - spread);

	_Pragma("GCC unroll 4")
	for (int i = 0; i < BLOCK; i++) {
		const float a = column[0][i], c = column[2][i], middle = SCALE * column[1][i];

		out[0][i] = middle + SCALE * a + outer * c;
		out[1][i] = middle + SCALE * c + outer * a;
	}

	/* What the last tap hears goes back into the line, whether it plays or not. In registers: the compiler cannot tell the
	   state from the input. */
	int16_t next_copy[BLOCK];
	const int16_t *next;
	const float across_step = across_steps[s.loop_next != s.loop_at];
	block_read(s.write, s.loop_at, word, copy);
	block_read(s.write, s.loop_next, next, next_copy);
	int16_t *line = echo::ring_word(s.write);
	float input = s.input.now, loop = s.loop.now, damping = s.damping.now, across = s.across, echo = s.echo, lost = s.lost;

	_Pragma("GCC unroll 4")
	for (int i = 0; i < BLOCK; i++) {
		input += input_step;
		loop += loop_step;
		damping += damping_step;
		across += across_step;
		const float from = (float)word[i], v = (from + across * ((float)next[i] - from)) * (1 / echo::RING_ONE);

		echo = v + damping * (echo - v);
		line[i] = echo::ring_value(in[i] * input + loop * echo, lost);
	}
	s.input.now = input;
	s.loop.now = loop;
	s.damping.now = damping;
	s.across = across;
	if (across >= 1) {
		s.loop_at = s.loop_next;
		s.across = 0;
	}
	s.echo = echo;
	s.lost = lost;
	s.write += BLOCK;
	if (s.write == echo::RING)
		s.write = 0;
}

}
