/* The Modern engine with warps: 16-bit band-limited waves, rendered at 80 kHz and decimated once after the
 * mixer.
 *
 * Aliasing is kept down in three ways: every sample takes the band that fits the slope of the warped phase,
 * the jumps of Sync, Flip, Quantize and the hard sync are rounded over the two samples around them (polyBLEP),
 * and the mix, ring modulation included, goes through a half-band filter. */
#include "warp_kernels.h"
#include "warp_cloud.h"
#include "wave_build.h"
#include "filter.h"
#include "ram.h"
#include "part_float_params.h"
#include "part_params.h"

namespace warp {

namespace {

constexpr float NOISE_GAIN = 0.33f;		/* as 1.11 mixes the noise */
constexpr float RESOCOMP_GAIN = 0.333f;
constexpr int MAX_RESTARTS = 8;
constexpr uint32_t ALL_BITS = 0xFFFFFFFFu;
constexpr uint32_t EDGE_STEP_MAX = 1u << 28;	/* no correction above 5 kHz: too many jumps in a block */

struct Restart {
	int at;			/* first sample of the new cycle */
	float since;		/* time from the jump to it, in samples */
};

/* One oscillator during a block. */
struct Line {
	Osc osc;
	Work *work;
	uint32_t start, inc;	/* phase at the first sample, step per 40 kHz sample */
	uint32_t step;		/* step per sample of the block */
	uint32_t end;		/* phase after the block */
	Wave wave[2];		/* before and after the start of the cycle in this block */
	int split;		/* the first sample of the second, even */
	const float *other;	/* the modulating oscillator */
	Cloud *cloud;
	uint32_t *generator;
	const int16_t *table;	/* the wavetable, and where in it */
	int wave_number, number;	/* of the wave; of the oscillator */
	bool straight;		/* the phase runs on without restarts or FM */
	int restarts;
	Restart restart[MAX_RESTARTS];
};

/* ---- phases ---- */

/* Samples from now until the phase has passed a distance. */
inline uint32_t samples_to(uint32_t distance, uint32_t step) { return (distance - 1) / step + 1; }

/* Calls f(sample, time since) for each time the straight phase passes a point. The point may move: point is its
   place at the first sample, drift its step. A point as fast as the phase is never passed. */
template <class F>
inline void passes(const Line &l, uint32_t point, F f, uint32_t drift = 0)
{
	uint32_t step = l.step - drift, last_step = l.osc.state->step - drift, since = l.start - point;
	if (step == 0 || step >= HALF_CYCLE)
		return;
	if (since < last_step && last_step < HALF_CYCLE)
		f(0, (float)since / (float)last_step);
	uint32_t i = 0;
	for (;;) {
		i += samples_to(0 - since, step);
		if (i >= (uint32_t)FINE)
			return;
		since = l.start - point + i * step;
		f((int)i, (float)since / (float)step);
	}
}

/* The same for any phase. */
template <class F>
inline void passes_any(const Line &l, uint32_t point, F f, uint32_t drift = 0)
{
	uint32_t step = l.osc.state->step - drift;
	for (int i = 0; i < FINE; i++, point += drift) {
		uint32_t since = l.work->phase[i] - point;
		if (i)
			step = l.work->phase[i] - l.work->phase[i - 1] - drift;
		if (since < step && step < HALF_CYCLE)
			f(i, (float)since / (float)step);
	}
}

__attribute__((noinline)) void fill_straight(Line &l)
{
	uint32_t step = l.step, p0 = l.start, p1 = p0 + step, p2 = p1 + step, p3 = p2 + step;
	uint32_t *out = l.work->phase, *end = out + FINE;
	do {
		out[0] = p0;
		p0 += 4 * step;
		out[1] = p1;
		p1 += 4 * step;
		out[2] = p2;
		p2 += 4 * step;
		out[3] = p3;
		p3 += 4 * step;
		out += 4;
	} while (out < end);
	l.end = l.start + OUT * l.inc;
}

/* ---- reading ---- */

/* Rounds a jump that came since (0 to 1) samples before the sample. */
inline void round_jump(float *sample, float since, float jump)
{
	float left = 1 - since;
	sample[-1] += 0.5f * jump * since * since;
	sample[0] -= 0.5f * jump * left * left;
}


/* Runs a kernel over the block, with the wave that changes at the split. */
template <bool SMOOTH, bool KEEP, class K>
inline __attribute__((always_inline)) void read_block(const Line &l, K &&kernel)
{
	int from = 0, to = l.split;
	const Wave *w = l.wave;
	if (to == 0) {
		to = FINE;
		w++;
	}
	for (; from < FINE; from = to, to = FINE, w++)
		read_samples<SMOOTH, KEEP>(*l.work, from, to, *w, kernel);
}

/* Quantize: reads a step once and holds it, and rounds the jumps between steps. The jump at the end of the cycle
   follows the last step, which can be shorter than a sample. */
__attribute__((noinline)) void read_quantized(const Line &l)
{
	uint32_t steps = l.osc.from->steps, ds = ramp(steps, l.osc.to->steps);
	uint32_t width = l.osc.from->step_width, dw = ramp(width, l.osc.to->step_width);
	uint32_t shift = warped_shift(l.step), number = ~0u;
	constexpr uint32_t PLACES = (1u << STEPS_BITS) - 1;
	uint32_t cycle_end = quantize_position(~0u, l.osc.to->steps), last = cycle_end >> STEPS_BITS;
	float per_place = 1 / ((float)mul_high(l.step, l.osc.to->steps) + 1), per_phase = 1 / ((float)l.step + 1);
	float last_step = (float)(cycle_end & PLACES) * per_place;	/* its length in samples */
	float held = l.osc.state->held, now = held;
	float *out = l.work->out;
	for (int i = 0; i < FINE; i++) {
		steps += ds;
		width += dw;
		uint32_t p = l.work->phase[i], position = quantize_position(p, steps);
		if (position >> STEPS_BITS != number) {
			number = position >> STEPS_BITS;
			now = read_wave(l.wave[i >= l.split], number * width, shift);
		}
		out[i] = now;
		if (now != held) {
			float since = (float)(position & PLACES) * per_place;
			if (number == 0) {
				since = (float)p * per_phase;
				if (since + last_step < 1) {
					float value = read_wave(l.wave[i > l.split], last * width, shift);
					round_jump(out + i, since + last_step, value - held);
					held = value;
				}
			}
			if (since < 1)
				round_jump(out + i, since, now - held);
			held = now;
		}
	}
	l.osc.state->held = held;
}

/* ---- levels ---- */

/* Keeps the compiler from working on one of the four before the others have come as far. */
inline void in_step(float &a, float &b, float &c, float &d) { __asm__("" : "+t"(a), "+t"(b), "+t"(c), "+t"(d)); }

/* 1.11's memcpy is five times slower on so few words. */
inline void copy_block(float *to, const float *from)
{
	for (int i = 0; i < FINE; i += 4) {
		float a = from[i], b = from[i + 1], c = from[i + 2], d = from[i + 3];
		in_step(a, b, c, d);
		to[i] = a;
		to[i + 1] = b;
		to[i + 2] = c;
		to[i + 3] = d;
	}
}

/* Four samples at a time: each instruction then has the results of the one before ready. */
template <bool HALF>
inline void multiply_window(const uint32_t *phase, float *out)
{
	const float c0 = WINDOW[0], c1 = WINDOW[1], c2 = WINDOW[2], c3 = WINDOW[3];
	for (int i = 0; i < FINE; i += 4) {
		float a = from_middle<HALF>(phase[i]), b = from_middle<HALF>(phase[i + 1]);
		float c = from_middle<HALF>(phase[i + 2]), d = from_middle<HALF>(phase[i + 3]);
		in_step(a, b, c, d);
		a = from_fixed<32>(a), b = from_fixed<32>(b), c = from_fixed<32>(c), d = from_fixed<32>(d);
		in_step(a, b, c, d);
		a *= a, b *= b, c *= c, d *= d;
		in_step(a, b, c, d);
		float wa = c2 + a * c3, wb = c2 + b * c3, wc = c2 + c * c3, wd = c2 + d * c3;
		in_step(wa, wb, wc, wd);
		wa = c1 + a * wa, wb = c1 + b * wb, wc = c1 + c * wc, wd = c1 + d * wd;
		in_step(wa, wb, wc, wd);
		wa = c0 + a * wa, wb = c0 + b * wb, wc = c0 + c * wc, wd = c0 + d * wd;
		in_step(wa, wb, wc, wd);
		wa *= out[i], wb *= out[i + 1], wc *= out[i + 2], wd *= out[i + 3];
		in_step(wa, wb, wc, wd);
		out[i] = wa, out[i + 1] = wb, out[i + 2] = wc, out[i + 3] = wd;
	}
}

__attribute__((noinline)) void apply_window(const Line &l)
{
	if (l.osc.mode == WARP_SYNC_HALF)
		multiply_window<true>(l.work->phase, l.work->out);
	else
		multiply_window<false>(l.work->phase, l.work->out);
}

void apply_flip(const Line &l)
{
	uint32_t edge = l.osc.from->edge, step = ramp(edge, l.osc.to->edge);
	for (int i = 0; i < FINE; i++)
		if (is_negated(l.work->phase[i], edge += step))
			l.work->out[i] = -l.work->out[i];
}

/* AM and RM. */
__attribute__((noinline)) void apply_other(const Line &l)
{
	float base = l.osc.from->base, db = ramp(base, l.osc.to->base);
	float depth = l.osc.from->depth, dd = ramp(depth, l.osc.to->depth);
	for (int i = 0; i < FINE; i++) {
		base += db;
		depth += dd;
		l.work->out[i] *= base + depth * l.other[i];
	}
}

/* ---- jumps ---- */

/* The oscillator's value at a phase, by the law at the end of the block. */
__attribute__((noinline)) float value_at(const Line &l, const Wave &w, uint32_t p, int sample)
{
	const Law &law = *l.osc.to;
	uint32_t t = p, shift = plain_shift(l.step);
	float level = 1;
	switch (l.osc.plain ? (int)WARP_OFF : l.osc.mode) {
	case WARP_SYNC_HALF:
	case WARP_SYNC_WINDOW:
		level = window(l.osc.mode, p);
		/* fall through */
	case WARP_SYNC:
		t = sync_phase(p, law.ratio);
		shift = warped_shift(l.step, law.ratio, RATIO_BITS);
		break;
	case WARP_BEND_PLUS:
	case WARP_BEND_MINUS:
	case WARP_BEND_BOTH:
		t = bend_phase(p, law.bend);
		break;
	case WARP_PWM:
		t = p < law.knee ? mul_slope(p, law.slope) : 0;
		break;
	case WARP_ASYM_PLUS:
	case WARP_ASYM_MINUS:
	case WARP_ASYM_BOTH:
		t = knee_phase(p, law);
		break;
	case WARP_MIRROR:
		t = knee_phase(fold_phase(p), law);
		break;
	case WARP_FLIP:
		level = is_negated(p, law.edge) ? -1 : 1;
		break;
	case WARP_QUANTIZE:
		t = (quantize_position(p, law.steps) >> STEPS_BITS) * law.step_width;
		break;
	case WARP_FM:
	case WARP_FM_NOISE:
		t = p + offset_phase(law.index * l.other[sample]);
		break;
	case WARP_MASK:
		t = p ^ mask_flips(law.flips, l.step);
		break;
	case WARP_PD:
		t = distort_phase(p, pd_slope(law.slope, l.step));
		shift = warped_shift(l.step, pd_slope(law.slope, l.step), SLOPE_BITS);
		break;
	}
	return level * read_wave(w, t, shift);
}

inline void jump_between(const Line &l, int sample, float since, uint32_t before, uint32_t after)
{
	float from = value_at(l, l.wave[sample > l.split], before, sample);
	float to = value_at(l, l.wave[sample >= l.split], after, sample);
	round_jump(l.work->out + sample, since, to - from);
}

/* Calls f(sample, time since) for each time the phase of the oscillator passes a point. */
template <class F>
inline void each_pass(const Line &l, uint32_t point, F f, uint32_t drift = 0)
{
	if (l.straight)
		passes(l, point, f, drift);
	else
		passes_any(l, point, f, drift);
}

/* Sync: the jump at the start of the cycle. */
__attribute__((noinline)) void round_sync(const Line &l)
{
	each_pass(l, 0, [&](int i, float since) { jump_between(l, i, since, ~0u, 0); });
}

/* Flip: the sign changes at the start of the cycle and at the edge, and with it the value. */
__attribute__((noinline)) void round_flip(const Line &l)
{
	auto round = [&](uint32_t point) {
		return [&l, point](int i, float since) {
			round_jump(l.work->out + i, since, 2 * value_at(l, l.wave[i >= l.split], point, i));
		};
	};
	uint32_t drift = edge_phase(ramp(l.osc.from->edge, l.osc.to->edge));
	each_pass(l, 0, round(0));
	each_pass(l, edge_phase(l.osc.from->edge) + drift, round(edge_phase(l.osc.to->edge)), drift);
}

/* Mask: the jumps between the parts that changed places. The shortest part that does is the grid. The samples on both sides of a
   jump stand for its ends: the wave itself moves little in one. Of the highest notes it does,
   and the ends are read. */
__attribute__((noinline)) void round_mask(const Line &l)
{
	const uint32_t flips = mask_flips(l.osc.to->flips, l.step), in_part = (flips & (0 - flips)) - 1, step = l.step, shift = plain_shift(step);
	constexpr uint32_t MOVES_MUCH = (uint32_t)(1300.0 / 80000 * 4294967296.0);	/* E6 */
	if (!flips)
		return;
	uint32_t before = l.start - l.osc.state->step;
	const float per_phase = 1 / ((float)step + 1);
	const uint32_t *phase = l.work->phase;
	float *out = l.work->out, last = l.osc.state->held;
	for (int i = 0; i < FINE; i++) {
		const uint32_t p = phase[i], since = p & in_part;
		const float now = out[i];
		if (since < step && (p ^ before) > in_part) {
			float jump = now - last;
			if (step > MOVES_MUCH) {
				const Wave &w = l.wave[i >= l.split];
				jump = read_wave(w, (p - since) ^ flips, shift) - read_wave(w, (p - since - 1) ^ flips, shift);
			}
			round_jump(out + i, (float)since * per_phase, jump);
		}
		before = p;
		last = now;
	}
}

/* The jumps where oscillator 1 restarts oscillator 2. */
void round_restarts(const Line &l)
{
	uint32_t step = l.step;
	for (int k = 0; k < l.restarts; k++) {
		int i = l.restart[k].at;
		uint32_t before = i ? l.work->phase[i - 1] : l.start - step;
		before += (uint32_t)((float)step * (1 - l.restart[k].since));
		jump_between(l, i, l.restart[k].since, before, 0);
	}
}

/* ---- one oscillator ---- */

/* The steps of Quantize are too short to hear one by one: the exact wave without aliases is the plain one. */
inline bool steps_vanish(const Line &l)
{
	return mul_high(l.step, l.osc.to->steps) >= (1u << (STEPS_BITS - 1));
}

/* The instruction RAM is full: these run from the flash. */
template <bool SMOOTH, bool KEEP>
__attribute__((noinline)) void read_masked(const Line &l) { read_block<SMOOTH, KEEP>(l, MaskKernel(l.osc, l.step)); }
template <bool SMOOTH, bool KEEP>
__attribute__((noinline)) void read_distorted(const Line &l) { read_block<SMOOTH, KEEP>(l, PdKernel(l.osc, l.step)); }

inline Wave wave_at(const int16_t *table, int wave, int next, float fraction, bool smooth, int resolution);

/* One grain over the block. Its own wave is one of the table and needs no crossfade. */
template <bool SMOOTH, bool SECOND>
__attribute__((noinline)) void read_grain(Work &work, const Wave &wave, uint32_t shift, const Cloud::Grain &grain, float level, float slope)
{
	const Wave w = wave;
	const Band band(w, shift);
	const uint32_t ratio = grain.ratio, from = grain.shift, *phase = work.phase;
	float *out = work.out;

	/* Two samples side by side, for neither then waits for itself. */
	for (int i = 0; i < FINE; i += 2) {
		const float a = float_register(read_sample<SMOOTH, true>(band, w, phase[i] * ratio + from));
		const float b = float_register(read_sample<SMOOTH, true>(band, w, phase[i + 1] * ratio + from));
		const float next = level + slope, x = level * from_fixed<SAMPLE_BITS>(a), y = next * from_fixed<SAMPLE_BITS>(b);

		level = next + slope;
		out[i] = SECOND ? out[i] + x : x;
		out[i + 1] = SECOND ? out[i + 1] + y : y;
	}
}

__attribute__((noinline)) void render_cloud(const Line &l)
{
	Cloud &c = *l.cloud;
	float a = l.osc.to->index;
	const bool start = l.osc.state->step == 0;
	const uint32_t step = cloud_step(c, l.step, FINE, start, a, *l.generator), after = c.clock + FINE * step;
	const Wave &here = l.wave[1];
	int resolution = __builtin_ctz(here.keep | 1u << 15);
	Wave w[2];
	uint32_t shift[2];
	for (int n = 0; n < 2; n++) {
		int wave = near_wave(l.wave_number, c.grain[n].waves);
		w[n] = wave == l.wave_number || !wave_there(l.number, wave) ? here : wave_at(l.table, wave, wave, 0, here.smooth, resolution);
		shift[n] = warped_shift(l.step, c.grain[n].ratio, 0);
	}
	if (start) {
		c.level[0] = grain_level(c.clock, a);
		c.level[1] = grain_level(c.clock + HALF_CYCLE, a);
	}
	const float level0 = c.level[0], level1 = c.level[1], next0 = grain_level(after, a), next1 = grain_level(after + HALF_CYCLE, a);
	const float slope0 = (next0 - level0) * (1.0f / FINE), slope1 = (next1 - level1) * (1.0f / FINE);
	(w[0].fraction != 0 && w[0].smooth ? read_grain<true, false> : read_grain<false, false>)(*l.work, w[0], shift[0], c.grain[0], level0, slope0);
	(w[1].fraction != 0 && w[1].smooth ? read_grain<true, true> : read_grain<false, true>)(*l.work, w[1], shift[1], c.grain[1], level1, slope1);
	c.clock = after;
	c.level[0] = next0;
	c.level[1] = next1;
}

/* The wave through its warp, without AM and RM. */
template <bool SMOOTH, bool KEEP>
inline __attribute__((always_inline)) void render_warped(Line &l)
{
	int mode = l.osc.plain ? (int)WARP_OFF : l.osc.mode;
	if (mode == WARP_QUANTIZE && steps_vanish(l))
		mode = WARP_OFF;
	switch (mode) {
	case WARP_SYNC:
	case WARP_SYNC_HALF:
	case WARP_SYNC_WINDOW:
		read_block<SMOOTH, KEEP>(l, SyncKernel(l.osc, l.step));
		break;
	case WARP_BEND_PLUS:
	case WARP_BEND_MINUS:
	case WARP_BEND_BOTH:
		read_block<SMOOTH, KEEP>(l, BendKernel(l.osc, l.work->phase));
		break;
	case WARP_PWM:
		read_block<SMOOTH, KEEP>(l, PwmKernel(l.osc, l.step));
		break;
	case WARP_ASYM_PLUS:
	case WARP_ASYM_MINUS:
	case WARP_ASYM_BOTH:
		read_block<SMOOTH, KEEP>(l, KneeKernel<false>(l.osc, l.step));
		break;
	case WARP_MIRROR:
		read_block<SMOOTH, KEEP>(l, KneeKernel<true>(l.osc, l.step));
		break;
	case WARP_QUANTIZE:
		read_quantized(l);
		break;
	case WARP_FM:
	case WARP_FM_NOISE:
		read_block<SMOOTH, KEEP>(l, FmKernel(l.osc, l.other));
		break;
	case WARP_MASK:
		read_masked<SMOOTH, KEEP>(l);
		break;
	case WARP_PD:
		read_distorted<SMOOTH, KEEP>(l);
		break;
	case WARP_CLOUD:
		render_cloud(l);
		break;
	default:
		read_block<SMOOTH, KEEP>(l, PlainKernel(plain_shift(l.step)));
	}

	const float unrounded = l.work->out[FINE - 1];

	if (mode == WARP_SYNC_HALF || mode == WARP_SYNC_WINDOW)
		apply_window(l);
	if (mode == WARP_FLIP)
		apply_flip(l);
	if (l.step < EDGE_STEP_MAX) {
		if (mode == WARP_SYNC)
			round_sync(l);
		if (mode == WARP_FLIP)
			round_flip(l);
		if (mode == WARP_MASK)
			round_mask(l);
		if (l.restarts && mode != WARP_CLOUD)
			round_restarts(l);
	}
	if (mode != WARP_QUANTIZE)
		l.osc.state->held = mode == WARP_MASK ? unrounded : l.work->out[FINE - 1];
}

/* Only the slowest variant has its place in the instruction RAM. */
__attribute__((noinline)) void render_smooth(Line &l) { render_warped<true, false>(l); }
__attribute__((noinline)) void render_steps(Line &l) { render_warped<false, true>(l); }
__attribute__((noinline)) void render_smooth_reduced(Line &l) { render_warped<true, true>(l); }

inline void render_wave(Line &l)
{
	if (!l.wave[0].smooth)
		render_steps(l);
	else if (l.wave[0].keep == ALL_BITS)
		render_smooth(l);
	else
		render_smooth_reduced(l);
}

inline bool is_level_mode(const Line &l) { return !l.osc.plain && (l.osc.mode == WARP_AM || l.osc.mode == WARP_RM); }
inline bool is_phase_mode(const Line &l) { return !l.osc.plain && l.osc.mode == WARP_FM; }

/* Reads two samples of a line where the other oscillator moves the phase. */
template <bool SMOOTH>
inline __attribute__((always_inline)) void read_fm_pair(const Line &l, int i, float &index, float step, float *y)
{
	const Wave &w = l.wave[i >= l.split];
	float x0 = (index + step) * y[0], x1 = (index += 2 * step) * y[1];
	uint32_t t0 = l.work->phase[i] + offset_phase(x0), t1 = l.work->phase[i + 1] + offset_phase(x1);
	Band band(w, shift_between(t0, t1));
	float r0 = float_register(read_sample<SMOOTH, true>(band, w, t0)), r1 = float_register(read_sample<SMOOTH, true>(band, w, t1));
	l.work->out[i] = y[0] = from_fixed<SAMPLE_BITS>(r0);
	l.work->out[i + 1] = y[1] = from_fixed<SAMPLE_BITS>(r1);
}

template <bool SMOOTH>
inline __attribute__((always_inline)) void read_feedback(Line &l1, Line &l2)
{
	float x1 = l1.osc.from->index, d1 = ramp(x1, l1.osc.to->index);
	float x2 = l2.osc.from->index, d2 = ramp(x2, l2.osc.to->index);
	float y[2] = { l2.osc.state->before, l2.osc.state->held };
	for (int i = 0; i < FINE; i += 2) {
		read_fm_pair<SMOOTH>(l1, i, x1, d1, y);
		read_fm_pair<SMOOTH>(l2, i, x2, d2, y);
	}
	l2.osc.state->before = y[0];
	l2.osc.state->held = y[1];
}

/* FM both ways: two samples of oscillator 1 hear the two samples of oscillator 2 before them. */
__attribute__((noinline)) void render_feedback(Line &l1, Line &l2)
{
	if (l1.wave[0].smooth)
		read_feedback<true>(l1, l2);
	else
		read_feedback<false>(l1, l2);
	l1.osc.state->held = l1.work->out[FINE - 1];
}

/* ---- the block ---- */

inline Wave wave_at(const int16_t *table, int wave, int next, float fraction, bool smooth, int resolution)
{
	Wave w;
	/* Without Smooth the fraction is not used. */
	bool far = smooth && fraction > 0.5f;
	if (far)
		fraction = 1 - fraction;
	w.a = table + ((far ? next : wave) + 1) * FRAME;
	w.b = table + ((far ? wave : next) + 1) * FRAME;
	w.fraction = (int32_t)(fraction * CYCLE);
	w.keep = (0xFFFFu << resolution & 0xFFFFu) * 0x10001u;
	w.smooth = smooth;
	return w;
}

constexpr int WAVES = 64;	/* waves of a table; oscillator 2 has the 64 after those of oscillator 1 */

/* The fields of MDualOsc of one oscillator. */
struct Fields {
	uint32_t &phase;
	uint32_t inc;
	uint8_t &band;
	int16_t &wave, &next;
	float &fraction, position;
	int &pending;
	float &amp, mix;
	const int16_t *table;
};

inline Fields fields(MDualOsc *o, int n, const int16_t *waves)
{
	if (n == 0)
		return { o->phase_1, o->phase_inc_1, o->band_1, o->wave_idx_1, o->wave_next_1, o->wave_frac_1, o->wave_pos_1,
			o->pending_wave_1_valid, o->amp_f1, o->mix_osc1, waves };
	return { o->phase_2, o->phase_inc_2, o->band_2, o->wave_idx_2, o->wave_next_2, o->wave_frac_2, o->wave_pos_2,
		o->pending_wave_2_valid, o->amp_f2, o->mix_osc2, waves + WAVES * FRAME };
}

inline void take_position(const Fields &f)
{
	int wave;

	static_assert(WAVES == 1 << 6, "six bits");
	/* Inside the table, whatever the parameters say. */
	__asm__("usat %0, #6, %1" : "=r"(wave) : "r"((int)f.position) : "cc");
	f.wave = wave;
	f.next = (wave + 1) & (WAVES - 1);
	f.fraction = f.position - (float)wave;
}

inline void begin_line(Line &l, const Fields &f, int n, bool start, bool smooth, int resolution)
{
	if (start)
		take_position(f);
	l.work = &ram.work[n];
	l.table = f.table;
	l.wave_number = f.wave;
	l.number = n;
	l.work->before = l.osc.state->last;
	l.start = f.phase;
	l.inc = f.inc;
	l.step = f.inc >> 1;
	l.other = 0;
	l.restarts = 0;
	l.straight = true;
	l.split = FINE;
	l.wave[0] = wave_at(f.table, f.wave, (f.wave + 1) & (WAVES - 1), f.fraction, smooth, resolution);
	l.wave[1] = l.wave[0];
	f.band = plain_shift(l.step) - SHIFT_FIRST;
}

inline void end_line(const Line &l)
{
	l.osc.state->last = l.work->out[FINE - 1];
	l.osc.state->step = l.step;
}

/* A new cycle takes the wave position and the level that wait for it. */
inline void new_cycle(Line &l, const Fields &f, int sample, bool smooth, int resolution)
{
	if (!f.pending)
		return;
	f.pending = 0;
	f.amp = f.mix;
	take_position(f);
	l.split = (sample + 1) & ~1;
	l.wave[1] = wave_at(f.table, f.wave, f.next, f.fraction, smooth, resolution);
}

/* The steps after each sample under the FM of the Modern engine. 1.11 keeps a step between 0 and half a cycle of a
   40 kHz sample. */
inline void modulated_steps(const Line &l, const float *by, float depth, uint32_t *steps)
{
	const float base = (float)l.inc * 0.5f, gain = (float)l.inc * depth, most = CYCLE / 4;
	for (int i = 0; i < FINE; i += 4) {
		float a = base + gain * by[i], b = base + gain * by[i + 1], c = base + gain * by[i + 2], d = base + gain * by[i + 3];
		in_step(a, b, c, d);
		a = fminf(a, most);
		b = fminf(b, most);
		c = fminf(c, most);
		d = fminf(d, most);
		in_step(a, b, c, d);
		steps[i] = to_unsigned(a);
		steps[i + 1] = to_unsigned(b);
		steps[i + 2] = to_unsigned(c);
		steps[i + 3] = to_unsigned(d);
	}
}

/* The phase of oscillator 2 under hard sync and the FM of the Modern engine (by, 0: none). */
__attribute__((noinline)) void fill_driven(Line &l, const float *by, float depth)
{
	uint32_t steps[FINE];
	if (by)
		modulated_steps(l, by, depth, steps);
	uint32_t p = l.start, *out = l.work->phase;
	int i = 0;
	for (int k = 0;; k++) {
		int end = k < l.restarts ? l.restart[k].at : FINE;
		if (by) {
			for (; i < end; i++) {
				out[i] = p;
				p += steps[i];
			}
		} else {
			for (; i < end; i++) {
				out[i] = p;
				p += l.step;
			}
		}
		if (k == l.restarts)
			break;
		uint32_t last_step = by && i ? steps[i - 1] : l.step;
		p = (uint32_t)((float)last_step * l.restart[k].since);
	}
	l.end = p;
	l.straight = false;
}

/* The waiting wave of a driven oscillator starts with the first new cycle. */
void find_new_cycle(Line &l, const Fields &f, bool smooth, int resolution)
{
	if (!f.pending)
		return;
	const uint32_t *p = l.work->phase;
	int i = 0;
	if (p[0] >= l.osc.state->step)
		for (i = 1; i < FINE && p[i] >= p[i - 1]; i++) {}
	if (i < FINE)
		new_cycle(l, f, i, smooth, resolution);
}

constexpr float DECIMATOR[4] = { 0.12073212f, 0.39036219f, 0.66320202f, 0.89078683f };

/* The mix of the block at the fine rate, over the samples of oscillator 1. */
inline void mix_block(const MDualOsc *o)
{
	const float *__restrict y2 = &ram.work[1].before;
	float *__restrict y = &ram.work[0].before;
	float ring = o->mix_ringmod, amp1 = 0.5f * o->amp_f1, amp2 = 0.5f * o->amp_f2;
	for (int i = 0; i < FINE; i += 4) {
		float a = y2[i], b = y2[i + 1], c = y2[i + 2], d = y2[i + 3];
		float ga = amp1 + ring * a, gb = amp1 + ring * b, gc = amp1 + ring * c, gd = amp1 + ring * d;
		a *= amp2;
		b *= amp2;
		c *= amp2;
		d *= amp2;
		y[i] = a + ga * y[i];
		y[i + 1] = b + gb * y[i + 1];
		y[i + 2] = c + gc * y[i + 2];
		y[i + 3] = d + gd * y[i + 3];
	}
}

/* Two chains of two allpass filters, one for the even and one for the odd samples: half the sum is the block at
   40 kHz. Flat to 18 kHz, 54 dB down from 22 kHz. The second filter of a chain works on the last output of the
   first one, so that the four run side by side. */
inline void decimate_block(VoiceState &vs, const float *noise)
{
	const float *y = &ram.work[0].before;
	Decimator d = vs.decimator;
#pragma GCC unroll 4
	for (int i = 0; i < OUT; i++) {
		float odd = y[2 * i + 1], even = y[2 * i];
		float da = odd - d.a.out1, db = even - d.b.out1;
		float ea = d.a.out1 - d.a.out2, eb = d.b.out1 - d.b.out2;
		float sum = d.a.out2 + d.b.out2;
		d.a.out2 = d.a.in2 + DECIMATOR[2] * ea;
		d.b.out2 = d.b.in2 + DECIMATOR[3] * eb;
		d.a.in2 = d.a.out1;
		d.b.in2 = d.b.out1;
		d.a.out1 = d.a.in1 + DECIMATOR[0] * da;
		d.b.out1 = d.b.in1 + DECIMATOR[1] * db;
		d.a.in1 = odd;
		d.b.in1 = even;
		ram.mix[i] = sum + noise[i];
	}
	vs.decimator = d;
}

/* Oscillator 2 at 40 kHz, as late as the mix. */
void delay_osc2(VoiceState &vs)
{
	const float *y2 = &ram.work[1].before;
	float *out = ram.osc2;
	for (int i = 0; i < MIX_DELAY; i++)
		*out++ = vs.late[i];
	for (int i = 0; i < OUT; i++, y2 += 2) {
		float mean = 0.5f * (y2[0] + y2[1]);
		if (i < OUT - MIX_DELAY)
			*out++ = mean;
		else
			vs.late[i - (OUT - MIX_DELAY)] = mean;
	}
}

/* The digital filter of the voice, and its output gain. */
float filter_block(MDualOsc *o, VoiceState &vs, const int16_t *waves)
{
	o->digivcf_mix = o->digivcf_extra * (1.0f / 128);
	if (!o->digivcf_enable)
		return 1;
	if (o->digivcf_type == DIGIVCF_FM_LP || o->digivcf_type == DIGIVCF_FM_HP)
		delay_osc2(vs);
	digivcf_block(o, ram.mix, ram.osc2, waves);
	if (o->digivcf_type != DIGIVCF_RESOCOMP)
		return 1;
	return 1 + o->digivcf_mix * RESOCOMP_GAIN * fminf(fmaxf(o->digivcf_mod, 0.0f), 1.0f);
}

/* Renders the two oscillators in the order their modulation asks for. drive() makes the phase of oscillator 2
   from the output of oscillator 1, for the FM of the Modern engine. */
template <class F>
inline void render_pair(Line &l1, Line &l2, VoiceState &vs, bool fm, F drive)
{
	bool hears2 = is_phase_mode(l1), hears1 = is_phase_mode(l2);
	if (l1.osc.mode != WARP_FM_NOISE)
		l1.other = l2.work->out;
	if (l2.osc.mode != WARP_FM_NOISE)
		l2.other = l1.work->out;
	if (fm) {
		/* Oscillator 1 hears the last block of oscillator 2. */
		if (hears2)
			l1.other = vs.osc2;
		render_wave(l1);
		drive();
		render_wave(l2);
		if (hears2)
			copy_block(vs.osc2, l2.work->out);
	} else if (hears2 && hears1) {
		render_feedback(l1, l2);
	} else if (hears2) {
		render_wave(l2);
		render_wave(l1);
	} else {
		render_wave(l1);
		render_wave(l2);
	}
	if (is_level_mode(l2))
		apply_other(l2);
	if (is_level_mode(l1))
		apply_other(l1);
}

}

__attribute__((noinline)) void render_modern(int voice, int part, MDualOsc *o, uint16_t *out, float *extra_noise, int mode1, int mode2)
{
	const PartParams &pp = part_params[part];
	VoiceState &vs = ram.voice[voice];
	const int16_t *waves = (const int16_t *)capture_buf;
	bool start = o->wave_pos_changed, smooth = pp.smooth_scan_wt != 0, fm = pp.fm_enable_mm == 1;
	int resolution = o->resolution_shift;
	if (fm && mode1 == WARP_FM && mode2 == WARP_CLOUD)
		mode2 = WARP_OFF;	/* its memory is taken */
	if (start) {
		o->wave_pos_changed = 0;
		vs.decimator = {};
	}
	step_glides(o, 1);

	Line l1, l2;
	Fields f1 = fields(o, 0, waves), f2 = fields(o, 1, waves);
	begin_osc(l1.osc, voice, part, 0, mode1, start);
	begin_osc(l2.osc, voice, part, 1, mode2, start);
	begin_line(l1, f1, 0, start, smooth, resolution);
	begin_line(l2, f2, 1, start, smooth, resolution);

	l1.cloud = &vs.cloud[0];
	l2.cloud = &vs.cloud[1];
	l1.generator = l2.generator = &vs.noise;

	/* Cycles of oscillator 1: a waiting wave, and the restart of oscillator 2. */
	fill_straight(l1);
	passes(l1, 0, [&](int i, float since) {
		new_cycle(l1, f1, i, smooth, resolution);
		if (o->osc2_sync && l2.restarts < MAX_RESTARTS)
			l2.restart[l2.restarts++] = { i, since };
	});
	if (!fm && l2.restarts) {
		fill_driven(l2, 0, 0);
		find_new_cycle(l2, f2, smooth, resolution);
	} else if (!fm) {
		fill_straight(l2);
		passes(l2, 0, [&](int i, float) { new_cycle(l2, f2, i, smooth, resolution); });
	}

	if (mode1 == WARP_FM_NOISE || mode2 == WARP_FM_NOISE) {
		fill_noise(ram.noise, FINE, 1, vs.noise);
		if (mode1 == WARP_FM_NOISE)
			l1.other = ram.noise;
		if (mode2 == WARP_FM_NOISE)
			l2.other = ram.noise;
	}
	render_pair(l1, l2, vs, fm, [&] {
		fill_driven(l2, l1.work->out, part_float_params[part][SF_FM_DEPTH_MM]);
		find_new_cycle(l2, f2, smooth, resolution);
	});

	f1.phase = l1.end;
	f2.phase = l2.end;
	end_line(l1);
	end_line(l2);

	float noise[OUT];
	mix_noise(noise, extra_noise, o->mix_noise * NOISE_GAIN, vs.noise);
	o->amp_f2 = o->mix_osc2;
	mix_block(o);
	decimate_block(vs, noise);
	store_block(out, ram.mix, filter_block(o, vs, waves));
}

}
