/* The times and curves of the envelopes. The DSP moves them 2500 times a second. An attack, a decay or a release takes a fixed
   part of the distance that is left with each tick; the segments of the Wave and the Free envelope are straight lines. */
#include "envelope_stages.h"
#include "effect_slot.h"
#include "host_constants.h"
#include "sound.h"

enum {
	STEP_BITS = 8, STEPS = 16,	/* a halving counts 4096: 16 steps of 256 */
	HALVING_BITS = 12,
	ATTACK_HALVINGS = 27213,	/* to 1/100 from the top, where the DSP ends an attack */
	SILENCE_HALVINGS = 40820,	/* to -60 dB, where the picture ends a decay to 0 */
	AMP_RELEASE_HALVINGS = 81640,	/* from level 1 to 1/1000000, where the DSP ends a release */
	FILTER_RELEASE_HALVINGS = 68033,	/* to 1/100000 */
	FULL_VALUE = 127,		/* as a sustain it is level 1 */
	VALUE_SHIFT = LEVEL_BITS - 7,
	FAST = 1,			/* Envelope Range: 0 is Slow, 2 is Normal */
	WAVE_POINTS = 8, FREE_POINTS = 4, FREE_HELD = 3,
};

/* 1 halved, by 1/4096 of a halving. */
static int halved(uint32_t halvings)
{
	static const uint16_t steps[STEPS + 1] = {32768, 31379, 30048, 28774, 27554, 26386, 25268, 24197, 23170,
						  22188, 21247, 20347, 19484, 18658, 17867, 17109, 16384};
	const uint16_t *step = &steps[halvings >> STEP_BITS & (STEPS - 1)];
	int part = halvings & ((1 << STEP_BITS) - 1);

	return (step[0] - ((step[0] - step[1]) * part >> STEP_BITS)) >> (halvings >> HALVING_BITS);
}

/* How often 1 halves down to a level. */
static int halvings_to(int level)
{
	int halvings = 0;

	for (int bit = 1 << 14; bit != 0; bit >>= 1)
		if (halved(halvings + bit) >= level)
			halvings += bit;
	return halvings;
}

/* Normal has the times of the Microwave: the part of the distance that a tick takes, in 2^-24, at some values. Between them
   it goes along a straight line. */
struct Rate {
	uint8_t value;
	uint16_t rate;		/* 12 digits and the zeros behind them */

	constexpr Rate(int value, uint32_t rate, int zeros = 0)
		: value(value), rate(0)
	{
		while (rate >> zeros >= 1 << 12)
			zeros++;
		this->rate = rate >> zeros << 4 | zeros;
	}
	uint32_t get() const { return rate >> 4 << (rate & 15); }
} __attribute__((packed));

static constexpr Rate normal_attack[] = {
	{0, 15033563}, {1, 8177044}, {2, 1659880}, {3, 1084945}, {8, 434822}, {11, 326174}, {16, 159700}, {24, 74255},
	{35, 40798}, {42, 21189}, {50, 10988}, {58, 6358}, {68, 4680}, {76, 2432}, {127, 2161}};
static constexpr Rate normal_decay[] = {
	{0, 10594864}, {1, 2715487}, {2, 1948848}, {3, 1475290}, {5, 336937}, {16, 122422}, {25, 60632}, {33, 30433},
	{38, 23756}, {45, 16888}, {46, 15743}, {47, 13454}, {55, 7129}, {61, 5303}, {66, 3338}, {74, 2079}, {82, 1274},
	{86, 1073}, {87, 922}, {93, 663}, {106, 251}, {127, 11}};

/* The ticks for a halving, times 256. */
static uint32_t half_life(int range, int value, bool attack)
{
	enum { FEWEST_STEPS = 9457862 };	/* the last value of Slow stands apart */

	if (range > FAST) {
		const Rate *r = attack ? normal_attack : normal_decay;

		while (r[1].value < value)
			r++;
		return 2977044471u / (r->get() - (r->get() - r[1].get()) * (value - r->value) / (r[1].value - r->value)) - 89;
	}
	/* The ticks down to 0.011: with Fast the seconds are value / 128, and 1 ms. */
	uint32_t ticks = range == FAST ? (2500 * value + 320) >> 7 : value == FULL_VALUE ? FEWEST_STEPS : 256 * value * (value + 1) + 128;

	return ticks * 315 >> 3;
}

/* The product of the ticks for a halving, or for a whole level, and their number, which counts 4096 for 1. */
static uint32_t ticks_for(uint32_t ticks, uint32_t number)
{
	return 1 + (static_cast<uint64_t>(ticks) * number >> (8 + HALVING_BITS));
}

/* A segment moves at the speed of its time, so it lasts as long as its way. */
static void add_segment(Stages &s, const int16_t *time_and_level, int curve)
{
	int time = time_and_level[0], to = time_and_level[1] << VALUE_SHIFT, way = to - s.level;
	uint32_t whole;		/* the ticks for the way from 0 to 1, times 256 */

	if (time < 9)
		whole = 12851 >> (8 - time);
	else if (time < 95)
		whole = (time + 7) * (time + 7) * (time + 7) * 1569 >> 8;
	else
		whole = 832660000 / (time < FULL_VALUE ? 4 * (FULL_VALUE - time) : 1);
	s.add(to, ticks_for(whole, (way < 0 ? -way : way) >> (LEVEL_BITS - HALVING_BITS)), 0, curve);
}

void Stages::add(int to, uint32_t ticks, int halvings, int curve)
{
	Stage &s = stage[count++];
	uint32_t root = 0;

	for (uint32_t bit = 1 << 15; bit != 0; bit >>= 1)
		if ((root + bit) * (root + bit) <= ticks * 64)
			root += bit;
	s = {to, halvings, curve, root};
	level = to;
	weight += root;
}

/* The setting of PUNCH or a curve. */
static int shape(const int16_t *params, int which)
{
	return params[SP_EFFECT + which];
}

static void read_adsr(const int16_t *params, bool filter, Envelope &e)
{
	const int16_t *p = &params[filter ? SP_FENV_ATTACK : SP_AENV_ATTACK];
	Stages &s = e.stages;
	int sustain = p[2] == FULL_VALUE ? LEVEL_ONE : p[2] << VALUE_SHIFT;
	int fall = halvings_to(sustain != 0 ? sustain : 1 << VALUE_SHIFT);
	const int bends = filter ? SHAPE_FILTER_ATTACK : SHAPE_AMP_ATTACK, fall_bend = shape(params, bends + 1);
	auto curve = [&](int value, int to, int halvings, int bend) {
		s.add(to, ticks_for(half_life(params[SP_ENV_TIMERESOLUTION], value, s.level < to), halvings), halvings, bend);
	};

	if (filter)
		s.add(0, 2 + (p[-1] * p[-1] * p[-1] * 1181u >> 16));
	curve(p[0], LEVEL_ONE, ATTACK_HALVINGS, shape(params, bends));
	const int punch = shape(params, SHAPE_PUNCH);

	if (punch != 0)
		s.add(LEVEL_ONE, punch * punch >> 7);	/* 125 ticks at the end */
	curve(p[1], sustain, sustain != 0 ? fall : SILENCE_HALVINGS, fall_bend);
	e.held = s.count;
	s.add(sustain, 0);
	curve(p[3], 0, (filter ? FILTER_RELEASE_HALVINGS : AMP_RELEASE_HALVINGS) - fall, fall_bend);
}

static void read_segments(const int16_t *p, int points, Envelope &e, int curve)
{
	for (int i = 0; i < points; i++) {
		add_segment(e.stages, &p[2 * i], curve);
		if (i + 1 == e.held)
			e.stages.add(e.stages.level, 0);
	}
}

void envelope_read(const int16_t *params, int kind, Envelope &e)
{
	e = {};
	e.loop = NO_LOOP;
	if (kind == k::GRAPH_WAVE_ENV) {
		int off = params[SP_WENV_KEYOFF_POINT], loop = params[SP_WENV_LOOP_BEGIN];

		e.held = off + 1;
		if (params[SP_WENV_LOOP_MODE] && loop < off)
			e.loop = loop;
		read_segments(&params[SP_WENV_P1_TIME], WAVE_POINTS, e, shape(params, SHAPE_WAVE));
	} else if (kind == k::GRAPH_FREE_ENV) {
		e.held = FREE_HELD;
		if (params[SP_FREEENV_LOOP])
			e.loop = 0;
		read_segments(&params[SP_FREEENV_TIME1], FREE_POINTS, e, shape(params, SHAPE_FREE));
	} else {
		read_adsr(params, kind == k::GRAPH_FILTER_ENV, e);
	}
}

/* The way of a stage, 0 to LEVEL_ONE, with its bend: x / (x + (1 - x) k), an octave of k for 10.5 steps of the curve. */
static int bent(int way, int curve)
{
	enum { STEP_HALVINGS = (2 << HALVING_BITS) / 21 };
	const int k = halved((curve < 0 ? -curve : curve) * STEP_HALVINGS), left = LEVEL_ONE - way;

	if (curve < 0)
		way = way * k >> LEVEL_BITS;
	return (way << LEVEL_BITS) / (way + (curve < 0 ? left : left * k >> LEVEL_BITS));
}

int stage_level(int from, const Stage &s, int part, int whole)
{
	const int way = s.to - from;

	if (part >= whole || way == 0)
		return s.to;
	int level = from + way * part / whole;

	if (s.halvings != 0) {
		const int left = halved(s.halvings * part / whole);

		level = way > 0 ? LEVEL_ONE - left : from * left >> LEVEL_BITS;
	}
	if (s.curve == 0)
		return level;
	int gone = ((level - from) << LEVEL_BITS) / way;

	if (s.halvings == ATTACK_HALVINGS)	/* a bent attack is at the top where the DSP ends it */
		gone += gone / 99;

	return gone <= 0 ? from : gone >= LEVEL_ONE ? s.to : from + (way * bent(gone, s.curve) >> LEVEL_BITS);
}
