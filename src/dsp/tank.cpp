/* Two halves in a ring, each six allpass filters and a delay. A pass moves the whole ring on by one sample; the clock says
   how many passes a sample of the output has, so Size bends the pitch of the tail. */
#include "tank.h"
#include <math.h>
#include <string.h>
#include "dsp_feature.h"
#include "fastmath.h"
#include "m7.h"

namespace tank {

using shared::BLOCK;

const Plan hall = {{{223, 587, 71, 167, 953, 409}, {353, 197, 293, 107, 467, 991}}, {5039, 4057}, 1};
const Plan room = {{{89, 137, 557, 167, 43, 127}, {31, 149, 419, 37, 47, 151}}, {1543, 1151}, 5.0f / 8};

namespace {

constexpr float ALLPASS = 0.70710678f;
constexpr float CROSS = 0.6015625f;		/* of the end of the other half in each output */
constexpr float SEND = 0.4f;
constexpr float DIRECT = 1.4f;			/* from half 1 to half 2; the way back has 1 / 1.4 */
constexpr float OCTAVE = DIRECT * 1.7320508f;	/* the head fades in and out: a third of the power */
constexpr float OCTAVE_MOST = 1.429f;
constexpr float HIGH_PASS = 1.0f / 64, LEVEL_PART = 1.0f / 512;
constexpr float LEVEL_GAIN = 1.0f / 100000;	/* a tail without end settles at two full voices, as on the XT */
constexpr float LIMIT = 32;
constexpr float RATE = 0.66f, RATE_STEPS = 1.0f / 60, RATE_GLIDE = 1.0f / 256;	/* of the way in a pass */
constexpr float OPEN_STEPS = 32, ENDLESS = 112, STEPS = 127, GAIN_OVER = 0.4f;	/* of Decay */
constexpr float CLEAN_FROM = 72, CLEAN_STEPS = 32, CLEAN_MOST = 0.5f;		/* of Size */
constexpr float TONE_STEPS = 64, TONE_LEAST = 0.05f, TONE_MIDDLE = 0.703125f, TONE_CLEAN = 0.5f;
constexpr float CUT_LEAST = 0.0025685f, CUT_OCTAVES = 85.0f / 128 / 12;	/* of the way that Low Cut goes in a sample */
constexpr int DRIFT_PASSES = 32768;
constexpr int HEAD = 2048;			/* samples: a round of the octave head */

inline int back(int place, int by, int ring)
{
	place -= by;
	return place < 0 ? place + ring : place;
}

inline float limited(float v, float low, float high) { return fminf(fmaxf(v, low), high); }

/* The sine from 0 at 0 to 1 at 1. */
inline float quarter_sine(float v)
{
	const float square = v * v;

	return v * (1.5706268f + square * (0.0727102f * square - 0.6432292f));
}

inline uint32_t pair_at(const uint16_t *p)
{
	uint32_t v;
	memcpy(&v, p, sizeof v);
	return v;
}

/* out = d + g v, v = in - g d goes into the ring; d is what went in LENGTH passes before. The filters hold up to three
   times what goes in, and a filter that clips gives back more than it got: a loud tail would never end. Hence floats. */
__attribute__((noinline)) void allpass(uint16_t *ring, int size, int write, int length, float *x, int count)
{
	int read = back(write, length, size), i = 0;

	if (write + count <= size && read + count <= size) {
		const uint16_t *from = ring + read;
		uint16_t *to = ring + write;

		for (; i + 4 <= count; i += 4) {
			float a, b, c, d;
			from_halves(pair_at(from + i), a, b);
			from_halves(pair_at(from + i + 2), c, d);
			const float va = x[i] - ALLPASS * a, vb = x[i + 1] - ALLPASS * b;
			const float vc = x[i + 2] - ALLPASS * c, vd = x[i + 3] - ALLPASS * d;
			x[i] = a + ALLPASS * va;
			x[i + 1] = b + ALLPASS * vb;
			x[i + 2] = c + ALLPASS * vc;
			x[i + 3] = d + ALLPASS * vd;
			const uint32_t first = to_halves(va, vb), second = to_halves(vc, vd);
			memcpy(to + i, &first, sizeof first);
			memcpy(to + i + 2, &second, sizeof second);
		}
		read += i;
		write += i;
	}
	for (; i < count; i++) {
		if (read >= size)
			read -= size;
		if (write >= size)
			write -= size;
		const float d = from_half(ring[read++]), v = x[i] - ALLPASS * d;
		ring[write++] = to_half(v);
		x[i] = d + ALLPASS * v;
	}
}

/* A half: the allpass filters, then into its delay. Returns the place in the ring where the delay starts. */
int half(uint16_t *ring, const Plan &plan, int n, int write, float *x, int count)
{
	const int size = RINGS[n];

	for (int length : plan.length[n]) {
		allpass(ring, size, write, length, x, count);
		write = back(write, length + BLOCK, size);
	}
	for (int i = 0, to = write; i < count; i++) {
		ring[to] = to_half(x[i]);
		if (++to == size)
			to = 0;
	}
	return write;
}

int delay_place(const Plan &plan, int n, int write)
{
	for (int length : plan.length[n])
		write = back(write, length + BLOCK, RINGS[n]);
	return back(write, plan.delay[n], RINGS[n]);
}

inline void glide(float &value, float to)
{
	value += (to - value) * shared::GAIN_GLIDE;
}

/* A new end of the curve of a side: near a straight line for a fast clock, and rounder with `clean`. */
inline void side_next(State::Side &side, float value, float clean)
{
	const float way = value - side.last, bend = clean * (way - side.slope);

	side.slope = way + bend;
	side.bend = bend;
	side.last = value;
}

}

void clear(State &s, uint16_t *const *ring)
{
	memset(&s, 0, sizeof s);
	for (int n = 0; n < HALVES; n++)
		halves_clear(ring[n], RINGS[n]);
}

void run(State &s, uint16_t *const *ring, const Plan &plan, const float *in, shared::Sides out, const Settings &to)
{
	const float size = to.size * plan.size;
	const float rate_to = RATE * fastpow2(-size * RATE_STEPS), clean = limited((size - CLEAN_FROM) * (1 / CLEAN_STEPS), 0, 1) * CLEAN_MOST;
	const float middle = TONE_MIDDLE + TONE_CLEAN * clean;
	const float open_to = middle + ((to.tone < 0 ? TONE_LEAST : 1) - middle) * fabsf(to.tone) * (1 / TONE_STEPS);
	const float way_in = fminf(to.decay * (1 / OPEN_STEPS), 1), octave = quarter_sine(to.shimmer * (1 / STEPS));
	const float loop_to = to.decay < ENDLESS ? fmaxf(to.decay - OPEN_STEPS, 0) * (1 / (ENDLESS - OPEN_STEPS)) :
		1 + (to.decay - ENDLESS) * (GAIN_OVER / (STEPS - ENDLESS));

	if (s.rate == 0) {
		s.rate = rate_to;
		s.open = open_to;
	}
	glide(s.loop, loop_to);
	glide(s.open, open_to);
	glide(s.clean, clean);
	glide(s.direct, DIRECT * way_in * quarter_sine(1 - to.shimmer * (1 / STEPS)));
	glide(s.octave, fminf(OCTAVE * octave, OCTAVE_MOST) * way_in);

	/* Each pass takes the input by the time that its samples cover. */
	float passes[BLOCK], input = s.input, input_place = s.input_place, position = s.position, rate = s.rate;
	float place[BLOCK];
	uint8_t passes_before[BLOCK];
	int count = 0;
	const float cut_part = to.low_cut > 0 ? CUT_LEAST * fastpow2(to.low_cut * CUT_OCTAVES) : 0;
	const float cut_pass = cut_part / (cut_part + rate);
	for (int i = 0; i < BLOCK; i++) {
		const float before = position;

		position += rate;
		if (position >= 1) {
			const float part = 1 - before, x = in[i] * part;
			const float whole = input + x, first = s.clean * (whole + input_place - 0.5f * part * x) - s.before, v = whole - first;

			position -= 1;
			rate += (rate_to - rate) * RATE_GLIDE;
			s.before = s.clean * (whole + input_place - 0.5f * part * x + first);
			s.cut += cut_pass * (v - s.cut);
			passes[count++] = SEND * (cut_part > 0 ? v - s.cut : v);
			input = position * in[i];
			input_place = input * (0.5f * position - 1);
		} else {
			const float x = rate * in[i];

			input += x;
			input_place += x * (position - 0.5f * rate - 1);
		}
		place[i] = position - 1;
		passes_before[i] = count;
	}
	s.rate = rate;
	s.position = position;
	s.input = input;
	s.input_place = input_place;

	float ends[HALVES][BLOCK];
	if (count != 0) {
		float x[BLOCK], back_in[BLOCK], first_end[BLOCK];

		/* The end of half 2, read at a place that moves, without the lowest frequencies. The gain falls with the level, so
		   that a decay above 1 settles. */
		const int length = RINGS[1];
		const float drift = fabsf(s.drift - 0.5f) * (2 * to.late);
		const int whole = (int)drift;
		const float part = drift - (float)whole;
		int read = back(delay_place(plan, 1, s.write[1]), whole + 1, length);
		float older = from_half(ring[1][read]), high = s.high, level = s.level;

		for (int i = 0; i < count; i++) {
			if (++read == length)
				read = 0;
			const float now = from_half(ring[1][read]), v = now + part * (older - now) - high;
			older = now;
			high += v * HIGH_PASS;
			back_in[i] = v;
			x[i] = limited(passes[i] + s.loop * (1 / DIRECT) * (1 - level) * v, -LIMIT, LIMIT);
			const float square = v * v;
			level = fminf(level + LEVEL_GAIN * square * square - level * LEVEL_PART, 1);
		}
		s.high = high;
		s.level = level;
		s.drift += (float)count * (1.0f / DRIFT_PASSES);
		if (s.drift >= 1)
			s.drift -= 1;

		read = delay_place(plan, 0, s.write[0]);
		const int newest = half(ring[0], plan, 0, s.write[0], x, count);
		for (int i = 0; i < count; i++) {
			first_end[i] = from_half(ring[0][read]);
			if (++read == RINGS[0])
				read = 0;
			ends[0][i] = x[i] + CROSS * back_in[i];
		}

		/* The head of the octave runs through the delay at twice the speed and fades out where it starts again. */
		const float direct = s.direct * s.open, up = s.octave * s.open, keep = 1 - s.open;
		float low = s.low, head = s.head;
		for (int i = 0; i < count; i++) {
			head -= 1;
			if (head < 0)
				head += HEAD;
			int at = newest + i - (int)head;
			at = at < 0 ? at + RINGS[0] : at >= RINGS[0] ? at - RINGS[0] : at;
			const float weight = 1 - fabsf(head * (2.0f / HEAD) - 1);
			low = low * keep + direct * first_end[i] + up * weight * from_half(ring[0][at]);
			x[i] = low - passes[i];
		}
		s.low = low;
		s.head = head;
		half(ring[1], plan, 1, s.write[1], x, count);
		for (int i = 0; i < count; i++)
			ends[1][i] = x[i] + CROSS * first_end[i];
		for (int n = 0; n < HALVES; n++) {
			s.write[n] += count;
			if (s.write[n] >= RINGS[n])
				s.write[n] -= RINGS[n];
		}
	}

	for (int n = 0; n < HALVES; n++) {
		State::Side side = s.side[n];

		for (int i = 0, pass = 0; i < BLOCK; i++) {
			if (pass < passes_before[i])
				side_next(side, ends[n][pass++], s.clean);
			out[n][i] = side.last + place[i] * (side.slope + place[i] * side.bend);
		}
		s.side[n] = side;
	}
}

}
