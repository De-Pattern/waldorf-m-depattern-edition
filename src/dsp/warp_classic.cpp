/* The Classic engine with warps: 8-bit waves of 128 samples, read at 240 kHz without interpolation. The coarse
 * steps are the sound of this engine: only the phase is warped, and nothing is done against aliasing beyond the
 * rate and its three-point filter.
 *
 * All of it is integer: a law gives the number of a sample from the top bits of its phase. */
#include "warp_wave.h"
#include "warp_sample.h"
#include "warp_cloud.h"
#include "filter.h"
#include "part_params.h"
#include "ram.h"

namespace warp {

namespace {

constexpr int POINTS_IN_SAMPLE = 6;
constexpr int GLIDE_STEPS = 6;			/* of a block, as in 1.11 */
constexpr float NOISE_GAIN = 0.33f;
constexpr int NUMBER_BITS = 7;			/* 128 samples in a wave */
constexpr int NUMBER_SHIFT = 32 - NUMBER_BITS;
constexpr int VALUE_BITS = 6;			/* places of a point: 8-bit samples, up to three times as loud with AM */
constexpr int LEVEL_BITS = 12;			/* places of the levels of the windows, AM and RM */
constexpr int OTHER_BITS = 7 + VALUE_BITS;	/* a point of full level */
/* Levels of the mix as in 1.11, without and with the ASIC Bug. */
constexpr float MIX_GAIN = 1.942852f / 32768, MIX_GAIN_OVERFLOWING = 1.5000458f / 32768;
constexpr float MIX_GAIN_TRANSITION = 1.5000458f / 65536;	/* of both oscillators */

/* One oscillator during a block. */
struct Line {
	Osc osc;
	uint32_t start, inc;
	const int8_t *wave[2];		/* before and after the start of the cycle in this block */
	float amp[2];
	int split;			/* the first point of the second, even */
	int16_t *out;
	const int16_t *other;		/* the points of the modulating oscillator */
	Cloud *cloud;
	uint32_t *generator;
	int wave_number;
};

inline uint32_t ramp_points(uint32_t from, uint32_t to) { return (uint32_t)((int32_t)(to - from) / POINTS); }
inline int32_t slope_number(uint32_t x, uint32_t slope) { return (int32_t)(mul_high(x, slope) >> (SLOPE_BITS - NUMBER_BITS)); }

/* ---- laws: the number of the sample for a phase ---- */

struct PlainPoint {
	int32_t operator()(const int8_t *w, uint32_t p) { return w[p >> NUMBER_SHIFT] << VALUE_BITS; }
};

struct SyncPoint {
	uint32_t ratio, step;
	SyncPoint(const Osc &o) : ratio(o.from->ratio), step(ramp_points(o.from->ratio, o.to->ratio)) {}
	uint32_t number(uint32_t p) { return sync_phase(p, ratio += step) >> NUMBER_SHIFT; }
	int32_t operator()(const int8_t *w, uint32_t p) { return w[number(p)] << VALUE_BITS; }
};

struct WindowPoint {
	SyncPoint sync;
	const int16_t *levels;
	WindowPoint(const Osc &o) : sync(o), levels(ram.window[o.mode == WARP_SYNC_HALF]) {}
	int32_t operator()(const int8_t *w, uint32_t p)
	{
		return w[sync.number(p)] * levels[p >> NUMBER_SHIFT] >> (LEVEL_BITS - VALUE_BITS);
	}
};

/* a + b * c, b with 16 places more than the result and c the upper half of a register. */
inline int32_t add_mul_upper(int32_t a, int32_t b, uint32_t c)
{
	int32_t r;
	__asm__("smlawt %0, %1, %2, %3" : "=r"(r) : "r"(b), "r"(c), "r"(a));
	return r;
}

/* The phase s of a half cycle goes to s / (k + s (1 - k)). An integer division with so few places in the result
   takes a quarter of the time of one in floating point. */
struct BendPoint {
	static constexpr int K_BITS = 16;
	int32_t k, rest, step;		/* k; 1 - k with one place more */
	static int32_t fixed(float bend) { return (int32_t)(bend * (1 << K_BITS)); }
	BendPoint(const Osc &o) : k(fixed(o.from->bend)), rest(2 * ((1 << K_BITS) - k)), step((fixed(o.to->bend) - k) / POINTS) {}
	int32_t operator()(const int8_t *w, uint32_t p)
	{
		uint32_t half = second_half(p), s = p ^ half;
		k += step;
		rest -= 2 * step;
		uint32_t t = (s >> (31 - K_BITS - (NUMBER_BITS - 1))) / (uint32_t)add_mul_upper(k, rest, s);
		return w[t ^ (half >> NUMBER_SHIFT)] << VALUE_BITS;
	}
};

struct PwmPoint {
	uint32_t width, width_step, slope, slope_step;
	PwmPoint(const Osc &o)
		: width(o.from->knee), width_step(ramp_points(o.from->knee, o.to->knee)), slope(o.from->slope), slope_step(ramp_points(o.from->slope, o.to->slope)) {}
	int32_t operator()(const int8_t *w, uint32_t p)
	{
		width += width_step;
		slope += slope_step;
		int32_t n = slope_number(p, slope);
		return w[p < width ? n : 0] << VALUE_BITS;
	}
};

/* Asym, and Mirror with FOLD. */
template <bool FOLD>
struct KneePoint {
	uint32_t knee, knee_step, slope, slope_step, after, after_step;
	KneePoint(const Osc &o)
		: knee(o.from->knee), knee_step(ramp_points(o.from->knee, o.to->knee)), slope(o.from->slope), slope_step(ramp_points(o.from->slope, o.to->slope)),
		  after(o.from->slope_after), after_step(ramp_points(o.from->slope_after, o.to->slope_after)) {}
	int32_t operator()(const int8_t *w, uint32_t p)
	{
		uint32_t x = FOLD ? fold_phase(p) : p;
		knee += knee_step;
		slope += slope_step;
		after += after_step;
		int32_t n = x < knee ? slope_number(x, slope) : (1 << (NUMBER_BITS - 1)) + slope_number(x - knee, after);
		return w[n & ((1 << NUMBER_BITS) - 1)] << VALUE_BITS;
	}
};

struct FlipPoint {
	uint32_t edge, step;
	FlipPoint(const Osc &o) : edge(o.from->edge), step(ramp_points(o.from->edge, o.to->edge)) {}
	int32_t operator()(const int8_t *w, uint32_t p)
	{
		int32_t y = w[p >> NUMBER_SHIFT] << VALUE_BITS;
		return is_negated(p, edge += step) ? -y : y;
	}
};

struct QuantizePoint {
	uint32_t steps, steps_step, width, width_step;
	QuantizePoint(const Osc &o)
		: steps(o.from->steps), steps_step(ramp_points(o.from->steps, o.to->steps)), width(o.from->step_width), width_step(ramp_points(o.from->step_width, o.to->step_width)) {}
	int32_t operator()(const int8_t *w, uint32_t p)
	{
		steps += steps_step;
		width += width_step;
		return w[(quantize_position(p, steps) >> STEPS_BITS) * width >> NUMBER_SHIFT] << VALUE_BITS;
	}
};

struct PdPoint {
	uint32_t slope, step;
	PdPoint(const Osc &o) : slope(o.from->slope), step(ramp_points(o.from->slope, o.to->slope)) {}
	int32_t operator()(const int8_t *w, uint32_t p) { return w[distort_phase(p, slope += step) >> NUMBER_SHIFT] << VALUE_BITS; }
};

struct MaskPoint {
	uint32_t flips;
	MaskPoint(const Osc &o) : flips(o.to->flips) {}
	int32_t operator()(const int8_t *w, uint32_t p) { return w[(p ^ flips) >> NUMBER_SHIFT] << VALUE_BITS; }
};

/* The FM index as a factor for a point of the other oscillator. */
inline int32_t fm_factor(float index) { return (int32_t)(index * (CYCLE / (1 << OTHER_BITS))); }

struct FmPoint {
	int32_t factor, step;
	const int16_t *other;
	FmPoint(const Osc &o, const int16_t *by) : factor(fm_factor(o.from->index)), step((fm_factor(o.to->index) - factor) / POINTS), other(by) {}
	int32_t operator()(const int8_t *w, uint32_t p)
	{
		factor += step;
		return w[(p + (uint32_t)(*other++ * factor)) >> NUMBER_SHIFT] << VALUE_BITS;
	}
};

/* ---- one oscillator ---- */

/* The points go in pairs: the processor works on one while the other is on its way. */
template <class K>
inline __attribute__((always_inline)) void read_points(const Line &l, K point)
{
	uint32_t p = l.start, inc = l.inc;
	int16_t *out = l.out, *end = out + l.split;
	const int8_t *w = l.wave[0];
	for (int part = 0; part < 2; part++) {
		while (out < end) {
			int32_t a = point(w, p), b = point(w, p + inc);
			out[0] = (int16_t)a;
			out[1] = (int16_t)b;
			p += 2 * inc;
			out += 2;
		}
		w = l.wave[1];
		end = l.out + POINTS;
	}
}

__attribute__((noinline)) void render_cloud(const Line &l)
{
	Cloud &c = *l.cloud;
	uint32_t p = l.start, step = cloud_step(c, 3 * l.inc, FINE, l.osc.state->step == 0, l.osc.to->index, *l.generator);
	const float a = l.osc.to->index, FULL = 1 << VALUE_BITS << 12;
	const uint32_t after = c.clock + FINE * step;
	int32_t level0 = (int32_t)(grain_level(c.clock, a) * FULL), slope0 = ((int32_t)(grain_level(after, a) * FULL) - level0) / POINTS;
	int32_t level1 = (int32_t)(grain_level(c.clock + HALF_CYCLE, a) * FULL), slope1 = ((int32_t)(grain_level(after + HALF_CYCLE, a) * FULL) - level1) / POINTS;
	const Cloud::Grain g0 = c.grain[0], g1 = c.grain[1];
	const int8_t *w0 = l.wave[1] + (near_wave(l.wave_number, g0.waves) - l.wave_number) * (1 << NUMBER_BITS);
	const int8_t *w1 = l.wave[1] + (near_wave(l.wave_number, g1.waves) - l.wave_number) * (1 << NUMBER_BITS);
	for (int i = 0; i < POINTS; i++) {
		int32_t x = w0[(p * g0.ratio + g0.shift) >> NUMBER_SHIFT], y = w1[(p * g1.ratio + g1.shift) >> NUMBER_SHIFT];
		l.out[i] = (int16_t)((x * level0 + y * level1) >> 12);
		level0 += slope0;
		level1 += slope1;
		p += l.inc;
	}
	c.clock += FINE * step;
	l.osc.state->step = 1;
}

__attribute__((noinline)) void render_wave(const Line &l)
{
	const Osc &o = l.osc;
	switch (o.plain ? (int)WARP_OFF : o.mode) {
	case WARP_SYNC:
		return read_points(l, SyncPoint(o));
	case WARP_SYNC_HALF:
	case WARP_SYNC_WINDOW:
		return read_points(l, WindowPoint(o));
	case WARP_BEND_PLUS:
	case WARP_BEND_MINUS:
	case WARP_BEND_BOTH:
		return read_points(l, BendPoint(o));
	case WARP_PWM:
		return read_points(l, PwmPoint(o));
	case WARP_ASYM_PLUS:
	case WARP_ASYM_MINUS:
	case WARP_ASYM_BOTH:
		return read_points(l, KneePoint<false>(o));
	case WARP_MIRROR:
		return read_points(l, KneePoint<true>(o));
	case WARP_FLIP:
		return read_points(l, FlipPoint(o));
	case WARP_QUANTIZE:
		return read_points(l, QuantizePoint(o));
	case WARP_FM:
	case WARP_FM_NOISE:
		return read_points(l, FmPoint(o, l.other));
	case WARP_MASK:
		return read_points(l, MaskPoint(o));
	case WARP_PD:
		return read_points(l, PdPoint(o));
	case WARP_CLOUD:
		return render_cloud(l);
	}
	read_points(l, PlainPoint());
}

inline bool is_level_mode(const Line &l) { return !l.osc.plain && (l.osc.mode == WARP_AM || l.osc.mode == WARP_RM); }
inline bool is_phase_mode(const Line &l) { return !l.osc.plain && l.osc.mode == WARP_FM; }

inline int32_t fixed_level(float level) { return (int32_t)(level * (1 << LEVEL_BITS)); }

/* AM and RM. */
__attribute__((noinline)) void apply_other(const Line &l)
{
	/* The places below LEVEL_BITS keep a slow ramp from standing still. */
	constexpr int MORE_BITS = 12;
	int32_t base = fixed_level(l.osc.from->base) << MORE_BITS, base_step = ((fixed_level(l.osc.to->base) << MORE_BITS) - base) / POINTS;
	int32_t depth = fixed_level(l.osc.from->depth) << MORE_BITS, depth_step = ((fixed_level(l.osc.to->depth) << MORE_BITS) - depth) / POINTS;
	for (int i = 0; i < POINTS; i++) {
		base += base_step;
		depth += depth_step;
		int32_t level = (base >> MORE_BITS) + ((depth >> MORE_BITS) * l.other[i] >> OTHER_BITS);
		l.out[i] = (int16_t)(l.out[i] * level >> LEVEL_BITS);
	}
}

/* FM both ways: each point hears the last one of the other oscillator. */
__attribute__((noinline)) void render_feedback(const Line &l1, const Line &l2)
{
	int32_t g1 = fm_factor(l1.osc.from->index), d1 = (fm_factor(l1.osc.to->index) - g1) / POINTS;
	int32_t g2 = fm_factor(l2.osc.from->index), d2 = (fm_factor(l2.osc.to->index) - g2) / POINTS;
	uint32_t p1 = l1.start, p2 = l2.start;
	int32_t y2 = (int32_t)l2.osc.state->held;
	for (int i = 0; i < POINTS;) {
		int end = POINTS;
		if (i < l1.split)
			end = l1.split;
		if (i < l2.split && l2.split < end)
			end = l2.split;
		const int8_t *w1 = l1.wave[i >= l1.split], *w2 = l2.wave[i >= l2.split];
		for (; i < end; i++) {
			g1 += d1;
			g2 += d2;
			int32_t y1 = w1[(p1 + (uint32_t)(y2 * g1)) >> NUMBER_SHIFT] << VALUE_BITS;
			y2 = w2[(p2 + (uint32_t)(y1 * g2)) >> NUMBER_SHIFT] << VALUE_BITS;
			l1.out[i] = (int16_t)y1;
			l2.out[i] = (int16_t)y2;
			p1 += l1.inc;
			p2 += l2.inc;
		}
	}
	l2.osc.state->held = (float)y2;
}

/* ---- the block ---- */

/* The first pair of points of a new cycle; POINTS if there is none in this block. */
inline int cycle_start(uint32_t phase, uint32_t inc)
{
	if (inc == 0)
		return POINTS;
	if (phase < inc)
		return 0;
	uint32_t n = (0 - phase - 1) / inc + 1;
	return n < (uint32_t)POINTS ? (int)(n + 1) & ~1 : POINTS;
}

inline const int8_t *wave_at(const uint8_t *base, int wave) { return (const int8_t *)base + ((uint32_t)(uint16_t)wave << NUMBER_BITS); }

/* Sets up a line and moves its phase to the next block. A new cycle takes the wave and the level that wait. */
inline void begin_line(Line &l, int n, uint32_t &phase, uint32_t inc, const uint8_t *base, int16_t &wave, int pending, int16_t &amp, int16_t amp_pending)
{
	l.start = phase;
	l.inc = inc;
	l.out = ram.points[n];
	l.other = ram.points[1 - n];
	l.wave[0] = wave_at(base, wave);
	l.amp[0] = amp;
	l.split = cycle_start(phase, inc);
	if (l.split < POINTS) {
		wave = (int16_t)pending;
		amp = amp_pending;
	}
	l.wave[1] = wave_at(base, wave);
	l.wave_number = wave;
	l.amp[1] = amp;
	phase += POINTS * inc;
}

/* The noise changes at 80 kHz, as in the Modern engine. */
void noise_points(uint32_t &generator, int16_t *out)
{
	fill_noise(ram.noise, FINE, 1, generator);
	for (int i = 0; i < FINE; i++, out += POINTS / FINE)
		out[0] = out[1] = out[2] = (int16_t)(ram.noise[i] * (1 << OTHER_BITS));
}

/* The points of a sample by the weights 1 2 1 1 2 1. */
constexpr uint32_t WEIGHTS_1_2 = 2 << 16 | 1, WEIGHTS_1_1 = 1 << 16 | 1, WEIGHTS_2_1 = 1 << 16 | 2;

inline int32_t add_products(uint32_t a, uint32_t b, int32_t sum)
{
	int32_t r;
	__asm__("smlad %0, %1, %2, %3" : "=r"(r) : "r"(a), "r"(b), "r"(sum));
	return r;
}

inline float weighted_sum(const int16_t *p)
{
	int32_t sum = (int32_t)sum_products(two_samples(p), WEIGHTS_1_2);
	sum = add_products(two_samples(p + 2), WEIGHTS_1_1, sum);
	return (float)add_products(two_samples(p + 4), WEIGHTS_2_1, sum);
}

constexpr float WEIGHTS_SUM = 8;

/* Points to samples at 40 kHz. The level changes with the first sample after the new cycle begins. */
inline void mix_points(const Line &l1, const Line &l2, const float *noise)
{
	constexpr float GAIN = MIX_GAIN / WEIGHTS_SUM / (1 << VALUE_BITS);
	int split1 = l1.split / POINTS_IN_SAMPLE, split2 = l2.split / POINTS_IN_SAMPLE;
	for (int i = 0; i < OUT; i++) {
		float a = weighted_sum(l1.out + i * POINTS_IN_SAMPLE), b = weighted_sum(l2.out + i * POINTS_IN_SAMPLE);
		ram.mix[i] = noise[i] + GAIN * (a * l1.amp[i >= split1] + b * l2.amp[i >= split2]);
	}
}

/* The same with the ASIC Bug: twice as loud, and each point overflows as in the chip of the Microwave. */
__attribute__((noinline)) void mix_overflowing(const Line &l1, const Line &l2, const float *noise)
{
	constexpr float GAIN = MIX_GAIN_OVERFLOWING / WEIGHTS_SUM;
	const int16_t *a = l1.out, *b = l2.out;
	for (int i = 0; i < OUT; i++) {
		int32_t amp1 = (int32_t)l1.amp[i >= l1.split / POINTS_IN_SAMPLE], amp2 = (int32_t)l2.amp[i >= l2.split / POINTS_IN_SAMPLE];
		int16_t point[POINTS_IN_SAMPLE];
		for (int k = 0; k < POINTS_IN_SAMPLE; k++)
			point[k] = (int16_t)((*a++ * amp1 + *b++ * amp2) >> (VALUE_BITS - 1));
		ram.mix[i] = noise[i] + GAIN * weighted_sum(point);
	}
}

/* The recording of a Transition as the points that oscillator 1 hears, in straight lines from the sample before.
   Its level in the mix does not count. */
void sample_points(const float *sample, float before, int16_t *out)
{
	constexpr float PER_POINT = (float)(1 << OTHER_BITS) / (1 << RECORDING_BITS) / POINTS_IN_SAMPLE;
	for (int i = 0; i < OUT; i++) {
		float value = before * (PER_POINT * POINTS_IN_SAMPLE), step = (sample[i] - before) * PER_POINT;
		for (int k = 0; k < POINTS_IN_SAMPLE; k++)
			*out++ = (int16_t)(value += step);
		before = sample[i];
	}
}

/* Transitions in 1.11 round oscillator 1 to whole 8-bit steps twice on the way to 40 kHz. With a digital filter and
   a loop they take only every third point. */
void mix_transition(const Line &l, bool every_third, float sample_level, const float *sample, const float *noise)
{
	const int16_t *p = l.out;
	const float level = MIX_GAIN_TRANSITION * l.amp[1];
	for (int i = 0; i < OUT; i++, p += POINTS_IN_SAMPLE) {
		int32_t a, b;
		if (every_third) {
			a = p[1] >> VALUE_BITS;
			b = p[4] >> VALUE_BITS;
		} else {
			a = (p[0] + 2 * p[1] + p[2]) >> (VALUE_BITS + 2);
			b = (p[3] + 2 * p[4] + p[5]) >> (VALUE_BITS + 2);
		}
		ram.mix[i] = noise[i] + level * (float)((a + b) >> 1) + sample_level * sample[i];
	}
}

inline void begin_line_1(Line &l, MDualOsc *o)
{
	begin_line(l, 0, o->phase_1, o->phase_inc_1, o->wave_base, o->wave_idx_1, o->pending_wave_1, o->amp_current, o->amp_pending);
}

}

/* A Transition: oscillator 1 as ever, the recording in the place of oscillator 2. */
void render_transition(int voice, int part, MDualOsc *o, uint16_t *out, float *extra_noise, int mode1)
{
	bool start = o->wave_pos_changed;
	if (start) {
		o->wave_idx_1 = (int16_t)o->pending_wave_1;
		o->wave_pos_changed = 0;
	}
	step_glides(o, GLIDE_STEPS);

	Line l1;
	begin_osc(l1.osc, voice, part, 0, mode1, start);
	begin_line_1(l1, o);

	VoiceState &vs = ram.voice[voice];
	l1.cloud = &vs.cloud[0];
	l1.generator = &vs.noise;
	float sample[OUT];
	play_sample(o, part, sample);
	if (mode1 == WARP_FM_NOISE)
		noise_points(vs.noise, ram.points[1]);
	else if (is_phase_mode(l1) || is_level_mode(l1))
		sample_points(sample, start ? sample[0] : vs.osc[1].last, ram.points[1]);
	vs.osc[1].last = sample[OUT - 1];
	render_wave(l1);
	if (is_level_mode(l1))
		apply_other(l1);

	float noise[OUT];
	mix_noise(noise, extra_noise, o->mix_noise * NOISE_GAIN, vs.noise);
	mix_transition(l1, o->digivcf_enable && o->sample_mode != 0, MIX_GAIN_TRANSITION * o->mix_osc2, sample, noise);
	if (o->digivcf_enable && o->digivcf_type <= DIGIVCF_HP12)
		digivcf_block_basic(o, ram.mix);
	store_block(out, ram.mix, 1);
}

void render_classic(int voice, int part, MDualOsc *o, uint16_t *out, float *extra_noise, int mode1, int mode2)
{
	bool start = o->wave_pos_changed;
	if (start) {
		o->wave_idx_1 = (int16_t)o->pending_wave_1;
		o->wave_idx_2 = (int16_t)o->pending_wave_2;
		o->wave_pos_changed = 0;
	}
	step_glides(o, GLIDE_STEPS);

	Line l1, l2;
	begin_osc(l1.osc, voice, part, 0, mode1, start);
	begin_osc(l2.osc, voice, part, 1, mode2, start);
	begin_line_1(l1, o);
	begin_line(l2, 1, o->phase_2, o->phase_inc_2, o->wave_base_2, o->wave_idx_2, o->pending_wave_2, o->amp_current_2, o->amp_pending_2);

	uint32_t &generator = ram.voice[voice].noise;
	l1.cloud = &ram.voice[voice].cloud[0];
	l2.cloud = &ram.voice[voice].cloud[1];
	l1.generator = l2.generator = &generator;
	int16_t noise_modulation[POINTS];
	if (mode1 == WARP_FM_NOISE || mode2 == WARP_FM_NOISE) {
		noise_points(generator, noise_modulation);
		if (mode1 == WARP_FM_NOISE)
			l1.other = noise_modulation;
		if (mode2 == WARP_FM_NOISE)
			l2.other = noise_modulation;
	}

	/* First the oscillator that the other one hears. */
	if (is_phase_mode(l1) && is_phase_mode(l2)) {
		render_feedback(l1, l2);
	} else {
		bool second_first = is_phase_mode(l1);
		render_wave(second_first ? l2 : l1);
		render_wave(second_first ? l1 : l2);
	}
	if (is_level_mode(l2))
		apply_other(l2);
	if (is_level_mode(l1))
		apply_other(l1);

	float noise[OUT];
	mix_noise(noise, extra_noise, o->mix_noise * NOISE_GAIN, generator);
	if ((uint8_t)part_params[part].osc_asicbug)
		mix_overflowing(l1, l2, noise);
	else
		mix_points(l1, l2, noise);
	if (o->digivcf_enable) {
		o->digivcf_mix = o->digivcf_extra * (1.0f / 128);
		digivcf_block_basic(o, ram.mix);
	}
	store_block(out, ram.mix, 1);
}

}
