/* The player for the recorded wave of a Transition. It moves the position fields that 1.11's player moves, by the
 * same rules, so a warp can come and go while a note sounds. */
#include "warp_sample.h"
#include "ram.h"

namespace warp {

namespace {

constexpr int LENGTH = 1 << 15;			/* samples in the recording of a part */
constexpr float LAST = LENGTH - 2;		/* the last position with a sample after it */
constexpr int OCTAVES_DOWN = 5;

/* How a Transition loops. */
enum Loop { LOOP_OFF, LOOP_FORWARD, LOOP_BACKWARD, LOOP_START_FORWARD, LOOP_START_BACKWARD };

/* Two neighbouring samples begin at number; the value lies this part of the way to the second. */
struct Place {
	uint32_t number;
	float part;
};

inline Place place_at(float position)
{
	uint32_t number = (uint32_t)position % LENGTH;
	return { number, position - (float)(int)number };
}

struct Range {
	int start, end;
	Range(const MDualOsc *o) : start(o->sample_start), end(o->sample_end) {}
	/* A position behind the end goes to the same distance before the start. */
	float forward(float position) const { return position >= (float)end ? (float)start + (float)end - position : position; }
	/* Backward the position counts from the end. first: where the next round begins. */
	float backward(float position, float first) const
	{
		int length = end - start, at = (int)position, beyond = at - length;
		/* No loop when the start is not before the end: the player runs on through the memory. */
		if (length <= 0 ? at > end : beyond < 0)
			return position;
		return (float)(length <= 0 || beyond < length ? beyond : 0) + first;
	}
	Place before_end(float position) const
	{
		uint32_t number = (uint32_t)(end - (int)(position + 1)) % LENGTH;
		return { number, (float)end - position - (float)(int)number };
	}
};

/* place() gives where to read and corrects the position. */
template <class F>
inline __attribute__((always_inline)) float play(const int16_t *wave, float position, float step, float *out, F place)
{
	for (int i = 0; i < OUT; i++) {
		Place at = place(position);
		float a = wave[at.number], b = wave[at.number + 1];
		out[i] = a + at.part * (b - a);
		position += step;
	}
	return position;
}

}

void play_sample(MDualOsc *o, int part, float *out)
{
	const int16_t *wave = (const int16_t *)capture_buf + part * LENGTH;
	float step = o->freq_out_2 / ((float)(OCTAVES_DOWN - o->octave_shift2) * o->sample_base_freq);
	const Range range(o);
	float position = o->sample_pos;
	switch (o->sample_mode) {
	case LOOP_OFF:
		position = play(wave, position, step, out, [](float &p) {
			p = fminf(p, LAST);
			return place_at(p);
		});
		break;
	case LOOP_FORWARD:
		position = play(wave, position, step, out, [&](float &p) {
			p = p < (float)range.start ? (float)range.start : range.forward(p);
			return place_at(p);
		});
		break;
	case LOOP_BACKWARD:
		position = play(wave, position, step, out, [&](float &p) {
			p = range.backward(p, 1);
			return range.before_end(p);
		});
		break;
	case LOOP_START_FORWARD:
		position = play(wave, position, step, out, [&](float &p) {
			if (o->sample_looped)
				p = range.forward(p);
			else
				o->sample_looped = p >= (float)range.start;
			return place_at(p);
		});
		break;
	case LOOP_START_BACKWARD:
		/* 1.11 plays this type without interpolation. */
		position = play(wave, position, step, out, [&](float &p) {
			Place at;
			if (o->sample_looped) {
				p = range.backward(p, 0);
				at = range.before_end(p);
			} else {
				at = place_at(p);
				o->sample_looped = p >= (float)range.start;
			}
			return Place { at.number, 0 };
		});
		break;
	default:
		position += OUT * step;
		for (int i = 0; i < OUT; i++)
			out[i] = 0;
	}
	o->sample_pos = position;
}

}
