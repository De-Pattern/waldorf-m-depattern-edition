/* The wavetables of the Modern engine: 64 waves in nine octaves, each octave half as long as the one before it and without
   the harmonics that are too high for it. 1.11 builds a whole wavetable at once, and no voice plays for 61 ms. Here the main
   loop builds two waves at a time between the blocks of sound.
   1.11 stretches a wave of 128 or 256 samples to 512 with straight lines and transforms that. The spectrum is the one of
   the short wave, repeated and weighted, so a short transform is enough. The first octave needs none: it is the stretched
   wave itself. The samples are those of 1.11, give or take the last bit.
   A note waits only for the pair with its start wave. A voice whose wave is not there yet plays the nearest one, and the
   pair of its own is the next. What is there already is not built again, for a sequencer can send the same Program Change
   in each round, and a pair that the other oscillator has is copied.
   A note that keeps its sound takes its two waves with it to a pair far from the new start wave, and stays on them. The
   Transitions lie in the same RAM: a slot of 16 pairs for each part. */
#include <math.h>
#include "wave_build.h"
#include "host_command.h"
#include "kept_notes.h"
#include "link.h"
#include "part_params.h"
#include "ram.h"
#include "sample_files.h"
#include "voice.h"
#include "wavetable.h"
#include "dual_osc.h"

namespace {

constexpr int OSCS = 2, VOICES = 8, BLOCK = 16;
constexpr int PAIRS = WT_WAVES / 2;
constexpr int STRETCHED = 512;			/* samples of the first octave */
constexpr int WAVE_ROOM = 2 * STRETCHED;	/* for all octaves of a wave */
constexpr int LONGEST = STRETCHED / 2;		/* transform: the second octave */
constexpr int SHORTEST = 4;			/* the octave of two samples is silent */
constexpr int POWERS_OF_FOUR = 0x55555555;
constexpr int FACTORY_SAMPLES = 128, USER_SAMPLES = 256;
constexpr int FORMAT_USER = 0;			/* besides those of the directory */
/* The numbers of the wavetables: the Classic set, the Modern set, and the one from the host. */
constexpr int MODERN_FIRST = 64, USER = MODERN_FIRST + WT_FACTORY_SLOTS;
constexpr uint32_t ALL_PAIRS = 0xFFFFFFFF, SLOT_PAIRS = 0xFFFF;
constexpr int PAIRS_OF_SLOT = PAIRS / 2, SLOTS_OF_OSC = 2;
constexpr int NEAR_START = 3;			/* pairs on both sides of the start wave that a kept note leaves free */
/* 1.11's range of a sample and its two factors, one for the way in and one for the way out. */
constexpr float SAMPLE_MAX = 32704;
constexpr double GAIN = 0x1.0001p-24 * 32737;

struct Table {
	const void *source;	/* 0: a wavetable of the Classic set that is not put together yet */
	uint32_t there;		/* a bit for each pair of waves that can be played, of this wavetable or of the one before it */
	uint32_t todo;		/* those still to build */
	uint32_t wanted;	/* those that a voice needs now */
	uint16_t contents;	/* of a user wavetable (sample_files.h) */
	uint8_t number, format;
	uint8_t part;		/* the last one that chose it */
};
FEATURE_RAM Table tables[OSCS];
FEATURE_RAM uint8_t choosing;		/* the part whose parameter arrives */
/* The kept notes with waves of their own, and the position of each: its waves are the pair of that place. */
FEATURE_RAM uint8_t own_waves[OSCS];
FEATURE_RAM float own_position[OSCS][VOICES];

struct Complex {
	float re, im;
};
inline Complex operator+(Complex a, Complex b) { return {a.re + b.re, a.im + b.im}; }
inline Complex operator-(Complex a, Complex b) { return {a.re - b.re, a.im - b.im}; }
inline Complex operator*(Complex a, Complex b) { return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
inline Complex back_quarter(Complex a) { return {a.im, -a.re}; }

constexpr double TURN = 6.283185307179586;

constexpr int reversed(int v, int bits)
{
	int r = 0;

	for (int i = 0; i < bits; i++)
		r |= (v >> i & 1) << (bits - 1 - i);
	return r;
}

/* The order of a transform goes by groups of four: this is the first place of each. */
constexpr int GROUPS = LONGEST / 4, GROUP_BITS = 6;
struct Order {
	uint8_t first[GROUPS];

	constexpr Order() : first()
	{
		for (int i = 0; i < GROUPS; i++)
			first[i] = reversed(i, GROUP_BITS);
	}
};
constexpr Order order;

/* For each length 2, 4 ... 64 that a pass joins: the factors of the second, third and fourth part. */
constexpr int SHORTEST_PART = 2, LONGEST_PART = LONGEST / 4;
struct Twiddles {
	Complex of[2 * LONGEST_PART - SHORTEST_PART][3];

	constexpr Twiddles() : of()
	{
		for (int length = SHORTEST_PART; length <= LONGEST_PART; length *= 2)
			for (int i = 0; i < length; i++)
				for (int part = 1; part < 4; part++) {
					const double angle = TURN * i * part / (4 * length);
					of[length - SHORTEST_PART + i][part - 1] = {(float)__builtin_cos(angle), (float)-__builtin_sin(angle)};
				}
	}
};
constexpr Twiddles twiddles;

/* What stretching does to each bin of the longest transform, in its order. The constant level and the bin between the two
   halves stay out. */
struct Weights {
	Complex of[LONGEST];

	constexpr Weights(bool user) : of()
	{
		for (int i = 0; i < LONGEST; i++) {
			const int place = reversed(i, GROUP_BITS + 2);
			const double angle = TURN * (place < LONGEST / 2 ? place : place - LONGEST) / STRETCHED;

			if (place == 0 || place == LONGEST / 2) {
				of[i] = {0, 0};
			} else if (user) {	/* a sample at every second place */
				of[i] = {(float)(GAIN * (1 + __builtin_cos(angle))), 0};
			} else {	/* one at every fourth, from the third on */
				const double line = __builtin_sin(2 * angle) / __builtin_sin(angle / 2), weight = GAIN * line * line / 4;
				of[i] = {(float)(weight * __builtin_cos(2 * angle)), (float)(weight * __builtin_sin(2 * angle))};
			}
		}
	}
};
constexpr Weights factory_weights(false), user_weights(true);

inline void join_four(Complex a, Complex b, Complex c, Complex d, Complex *to, int length)
{
	const Complex sum = a + b, difference = a - b, sum2 = c + d, difference2 = back_quarter(c - d);

	to[0] = sum + sum2;
	to[length] = difference + difference2;
	to[2 * length] = sum - sum2;
	to[3 * length] = difference - difference2;
}

/* The passes after the first one, which left spectra of `length` places. */
void transform(Complex *work, int n, int length)
{
	for (; length < n; length *= 4) {
		const Complex(*w)[3] = twiddles.of + length - SHORTEST_PART;

		for (int i = 0; i < length; i++, w++) {
			const Complex w1 = (*w)[0], w2 = (*w)[1], w3 = (*w)[2];

			for (Complex *p = work + i; p < work + n; p += 4 * length)
				join_four(p[0], p[length] * w2, p[2 * length] * w1, p[3 * length] * w3, p, length);
		}
	}
}

/* A pair of waves from its samples to the spectrum of the longest transform. */
void analyse(const Complex *wave, bool user, Complex *work, Complex *spectrum)
{
	const Complex *weight = (user ? user_weights : factory_weights).of;
	const int samples = user ? USER_SAMPLES : FACTORY_SAMPLES;

	for (int i = 0; i < GROUPS; i++) {
		const Complex *from = wave + order.first[i];

		if (user) {
			join_four(from[0], from[128], from[64], from[192], work + 4 * i, 1);
		} else {
			work[2 * i] = from[0] + from[64];
			work[2 * i + 1] = from[0] - from[64];
		}
	}
	transform(work, samples, user ? 4 : 2);
	/* The transforms go round one way, so this one leaves its bins in reverse. */
	for (int i = 0; i < GROUPS; i++, weight += 4, spectrum += 4) {
		const int place = LONGEST - order.first[i];

		spectrum[0] = work[place & (samples - 1)] * weight[0];
		spectrum[1] = work[(place + 128) & (samples - 1)] * weight[1];
		spectrum[2] = work[(place + 192) & (samples - 1)] * weight[2];
		spectrum[3] = work[(place + 64) & (samples - 1)] * weight[3];
	}
}

/* The samples of an octave from its spectrum, in whose place the spectrum of the next octave stays: the lower half of the
   bins, in the order for half the length. */
void synthesise(Complex *spectrum, Complex *work, int n)
{
	const bool fours = n & POWERS_OF_FOUR;

	for (int i = 0; i < n; i += 4) {
		const Complex a = spectrum[i], b = spectrum[i + 1], c = spectrum[i + 2], d = spectrum[i + 3];

		if (fours) {
			join_four(a, b, c, d, work + i, 1);
		} else {
			work[i] = a + b;
			work[i + 1] = a - b;
			work[i + 2] = c + d;
			work[i + 3] = c - d;
		}
		spectrum[i / 2] = a;
		spectrum[i / 2 + 1] = d;
	}
	spectrum[1] = {0, 0};
	transform(work, n, fours ? 4 : 2);
}

inline uint32_t two_samples(float a, float b)
{
	const int first = (int)fminf(fmaxf(a, -SAMPLE_MAX), SAMPLE_MAX), second = (int)fminf(fmaxf(b, -SAMPLE_MAX), SAMPLE_MAX);

	return (uint16_t)first | (uint32_t)second << 16;
}

/* An octave of both waves: the second one lies behind all octaves of the first. */
void store(const Complex *from, int n, int16_t *to)
{
	uint32_t *first = reinterpret_cast<uint32_t *>(to), *second = reinterpret_cast<uint32_t *>(to + WAVE_ROOM);

	for (const Complex *end = from + n; from != end; from += 2) {
		*first++ = two_samples(from[0].re, from[1].re);
		*second++ = two_samples(from[0].im, from[1].im);
	}
}

/* The first octave. A factory wave loses its constant level, a user wave keeps it, as in 1.11. */
void store_stretched(const Complex *wave, bool user, int16_t *to)
{
	constexpr float SCALE = (float)(GAIN * STRETCHED);
	constexpr int WORDS = STRETCHED / 2;
	uint32_t *first = reinterpret_cast<uint32_t *>(to), *second = reinterpret_cast<uint32_t *>(to + WAVE_ROOM);

	if (user) {
		for (int i = 0; i < USER_SAMPLES; i++) {
			const Complex a = wave[i], b = wave[(i + 1) & (USER_SAMPLES - 1)];

			first[i] = two_samples(a.re * SCALE, (a.re + b.re) * (SCALE / 2));
			second[i] = two_samples(a.im * SCALE, (a.im + b.im) * (SCALE / 2));
		}
		return;
	}
	Complex level = {0, 0};

	for (int i = 0; i < FACTORY_SAMPLES; i++)
		level = level + wave[i];
	level = {level.re * (1.0f / FACTORY_SAMPLES), level.im * (1.0f / FACTORY_SAMPLES)};
	for (int i = 0; i < FACTORY_SAMPLES; i++) {
		const Complex a = wave[i], step = wave[(i + 1) & (FACTORY_SAMPLES - 1)] - a, from = a - level;
		const int word = 2 * i + 1, next = (word + 1) & (WORDS - 1);

		first[word] = two_samples(from.re * SCALE, (from.re + step.re * 0.25f) * SCALE);
		first[next] = two_samples((from.re + step.re * 0.5f) * SCALE, (from.re + step.re * 0.75f) * SCALE);
		second[word] = two_samples(from.im * SCALE, (from.im + step.im * 0.25f) * SCALE);
		second[next] = two_samples((from.im + step.im * 0.5f) * SCALE, (from.im + step.im * 0.75f) * SCALE);
	}
}

/* A wave as numbers of 16 bits, into every second float. */
void load(const Table &table, int wave, float *to)
{
	constexpr int BYTE = 256, BYTE_CENTRE = 128, BYTE_MAX = 127, WORD_CENTRE = 0x8000;
	constexpr int HALF_WAVE = FACTORY_SAMPLES / 2;

	if (table.format == WT_FORMAT_S8X64) {
		const int8_t *from = static_cast<const int8_t *>(table.source) + wave * HALF_WAVE;

		/* The second half is the first one from its end, upside down. */
		for (int i = 0; i < HALF_WAVE; i++) {
			const int v = from[i], mirrored = v < -BYTE_MAX ? BYTE_MAX : -v;

			to[2 * i] = v * BYTE;
			to[2 * (FACTORY_SAMPLES - 1 - i)] = mirrored * BYTE;
		}
	} else if (table.format == WT_FORMAT_U8X128) {
		const uint8_t *from = static_cast<const uint8_t *>(table.source) + wave * FACTORY_SAMPLES;

		for (int i = 0; i < FACTORY_SAMPLES; i++)
			to[2 * i] = (from[i] - BYTE_CENTRE) * BYTE;
	} else if (table.format == WT_FORMAT_U16X128) {
		const uint16_t *from = static_cast<const uint16_t *>(table.source) + wave * FACTORY_SAMPLES;

		for (int i = 0; i < FACTORY_SAMPLES; i++)
			to[2 * i] = from[i] - WORD_CENTRE;
	} else {
		const int16_t *from = static_cast<const int16_t *>(table.source) + wave * USER_SAMPLES;

		for (int i = 0; i < USER_SAMPLES; i++)
			to[2 * i] = from[i];
	}
}

/* Two waves, as the two halves of one transform. */
void build_pair(const Table &table, int wave, int16_t *to)
{
	const bool user = table.format == FORMAT_USER;
	Complex spectrum[LONGEST], work[LONGEST];

	load(table, wave, &spectrum->re);
	load(table, wave + 1, &spectrum->im);
	store_stretched(spectrum, user, to);
	to += STRETCHED;
	analyse(spectrum, user, work, spectrum);
	for (int n = LONGEST; n >= SHORTEST; n /= 2) {
		synthesise(spectrum, work, n);
		store(work, n, to);
		to += n;
	}
	for (int i = 0; i < SHORTEST; i++)
		to[i] = to[i + WAVE_ROOM] = 0;
}

int16_t *waves_of(int osc, int wave)
{
	return reinterpret_cast<int16_t *>(capture_buf) + (osc * WT_WAVES + wave) * WAVE_ROOM;
}

int start_pair(unsigned part, int osc)
{
	const PartParams &p = part_params[part];

	return ((osc == 0 ? p.wave1_startwave : p.wave2_startwave) & (WT_WAVES - 1)) / 2;
}

/* ---- the kept notes ---- */

inline uint32_t pair_bit(int wave) { return 1u << (wave & (WT_WAVES - 1)) / 2; }

/* The pairs with the two waves that a voice plays now. */
uint32_t pairs_played(int osc, int voice)
{
	const MDualOsc &o = mdual_osc_voice[voice];
	const int wave = osc == 0 ? o.wave_idx_1 : o.wave_idx_2;

	return pair_bit(wave) | pair_bit(wave + 1);
}

bool keeps_waves(int voice)
{
	return note_kept(voice) && voice_state[voice].render_path == MDualOsc::ENGINE_MODERN;
}

/* The pairs that a wavetable cannot have while those notes play. */
uint32_t pairs_kept(int osc)
{
	uint32_t pairs = 0;

	for (int slot = 0; slot < SLOTS_OF_OSC; slot++)
		if (kept_transition(osc * SLOTS_OF_OSC + slot))
			pairs |= SLOT_PAIRS << slot * PAIRS_OF_SLOT;
	for (int voice = 0; voice < VOICES; voice++)
		if (own_waves[osc] >> voice & 1)
			pairs |= pair_bit((int)own_position[osc][voice]);
	return pairs;
}

uint32_t pairs_of_transitions(int osc)
{
	uint32_t pairs = 0;

	for (int slot = 0; slot < SLOTS_OF_OSC; slot++)
		if (needs_transition(osc * SLOTS_OF_OSC + slot))
			pairs |= SLOT_PAIRS << slot * PAIRS_OF_SLOT;
	return pairs;
}

void waves_move(int osc, int voice, int pair)
{
	MDualOsc &o = mdual_osc_voice[voice];
	int16_t &wave = osc == 0 ? o.wave_idx_1 : o.wave_idx_2, &next = osc == 0 ? o.wave_next_1 : o.wave_next_2;
	const float fraction = osc == 0 ? o.wave_frac_1 : o.wave_frac_2;
	const int first = 2 * pair;

	for (int i = 0; i < 2; i++)
		words_copy(reinterpret_cast<uint32_t *>(waves_of(osc, first + i)),
			reinterpret_cast<uint32_t *>(waves_of(osc, (wave + i) & (WT_WAVES - 1))), WAVE_ROOM * sizeof(int16_t));
	wave = first;
	next = first + 1;
	own_waves[osc] |= 1 << voice;
	own_position[osc][voice] = first + fraction;
	transition_pair_lost(osc * SLOTS_OF_OSC + pair / PAIRS_OF_SLOT, pair % PAIRS_OF_SLOT);
}

/* Those pairs get something else: each kept note takes its waves to a free pair, the farthest from `start`. */
void notes_make_room(int osc, uint32_t taken, int start)
{
	uint32_t used = taken | pairs_of_transitions(osc);

	for (int voice = 0; voice < VOICES; voice++)
		if (keeps_waves(voice))
			used |= pairs_played(osc, voice);
	for (int voice = 0; voice < VOICES; voice++) {
		if (!keeps_waves(voice) || ((own_waves[osc] >> voice & 1) && !(pairs_played(osc, voice) & taken)))
			continue;
		if (used == ALL_PAIRS) {
			voice_stop(voice);
			continue;
		}
		const int low = __builtin_ctz(~used), high = PAIRS - 1 - __builtin_clz(~used), pair = start - low > high - start ? low : high;

		waves_move(osc, voice, pair);
		used |= 1u << pair;
	}
}

/* ---- the builder ---- */

void begin(int osc, int number, const void *source, uint8_t format, uint16_t contents)
{
	Table &table = tables[osc];
	const int start = start_pair(choosing, osc), first = start < NEAR_START ? 0 : start - NEAR_START;
	const int last = start > PAIRS - 1 - NEAR_START ? PAIRS - 1 : start + NEAR_START;

	kept_transitions_leave(1u << (start_pair(choosing, 0) / PAIRS_OF_SLOT) |
		1u << (SLOTS_OF_OSC + start_pair(choosing, 1) / PAIRS_OF_SLOT));
	notes_make_room(osc, ALL_PAIRS << first & ALL_PAIRS >> (PAIRS - 1 - last), start);
	table = {source, table.there & ~pairs_kept(osc), ALL_PAIRS, 0, contents, static_cast<uint8_t>(number), format, choosing};
}

/* The place of the oscillator is for a wavetable from now on. */
void slots_take(int osc)
{
	for (int slot = 0; slot < SLOTS_OF_OSC; slot++)
		transition_end(osc * SLOTS_OF_OSC + slot);
}

/* The pairs that can be built now. */
uint32_t pairs_ready(int osc)
{
	const Table &table = tables[osc];
	uint32_t pairs = table.todo;

	if (pairs != 0 && table.format == FORMAT_USER)
		pairs &= wavetable_pairs(osc, table.contents);
	return pairs != 0 ? pairs & ~pairs_kept(osc) : 0;
}

/* The other oscillator has the same wavetable, and that pair of it is built. */
bool pair_elsewhere(int osc, uint32_t pair)
{
	const Table &table = tables[osc], &other = tables[1 - osc];

	return table.number == other.number && table.contents == other.contents && (other.there & ~other.todo & pair);
}

void build_next(int osc, uint32_t ready)
{
	Table &table = tables[osc];
	const uint32_t wanted = table.wanted & ready;
	const int pair = wanted ? __builtin_ctz(wanted) : nearest_bit(ready, start_pair(table.part, osc)), wave = 2 * pair;
	const uint32_t bit = 1u << pair;

	if (pair_elsewhere(osc, bit)) {
		words_copy(reinterpret_cast<uint32_t *>(waves_of(osc, wave)), reinterpret_cast<uint32_t *>(waves_of(1 - osc, wave)),
			2 * WAVE_ROOM * sizeof(int16_t));
	} else if (table.source) {
		build_pair(table, wave, waves_of(osc, wave));
	} else {
		wave_expand_lost();
		table.source = wavetable_expand(table.number);
		return;
	}
	table.there |= bit;
	table.todo &= ~bit;
	table.wanted &= ~bit;
	transition_pair_lost(osc * SLOTS_OF_OSC + pair / PAIRS_OF_SLOT, pair % PAIRS_OF_SLOT);
}

bool host_frame_ready()
{
	return host_msg_ring[HOST_MSG_RING_HEAD] != host_msg_ring[HOST_MSG_RING_TAIL] && !host_frame_waits();
}

/* The position that a voice can play. False: there are no waves at all. */
bool modern_position(int osc, int voice, float &position)
{
	Table &table = tables[osc];

	if (own_waves[osc] >> voice & 1) {
		position = own_position[osc][voice];
		return true;
	}
	/* Waves of the wavetable before this one play until the first pair is built. */
	const uint32_t built = table.there & ~table.todo, playable = built ? built : table.there;
	const int wave = (int)position, pair = wave / 2;

	if (playable == ALL_PAIRS)
		return true;
	if (playable >> pair & 1) {
		const uint32_t next = pair_bit(wave + 1);

		if (!(playable & next)) {
			table.wanted |= next;
			position = wave;
		}
		return true;
	}
	table.wanted |= 1u << pair;
	if (playable == 0)
		return false;
	const int near = nearest_bit(playable, pair);

	position = near > pair ? 2 * near : 2 * near + 1;
	return true;
}

}

/* mode 0: the Classic set. The order of the oscillators in the RAM is that of 1.11, and so is the bank of each. */
void wavetable_build_mips(int mode, int slot, int first_wave, int16_t *, int)
{
	const int osc = first_wave != 0, number = mode == 0 ? slot : MODERN_FIRST + slot;
	const uint16_t contents = number == USER ? wavetable_contents(osc) : 0;
	Table &table = tables[osc];

	if (table.number == number && table.contents == contents && (table.there | table.todo)) {
		table.part = choosing;
		if (table.there != ALL_PAIRS)
			slots_take(osc);
		table.todo |= ~table.there;
		return;
	}
	slots_take(osc);
	if (mode == 0)
		begin(osc, number, nullptr, WT_FORMAT_S8X64, 0);
	else if (number == USER)
		begin(osc, number, osc == 0 ? wt_user_ram_b : wt_user_ram_a, FORMAT_USER, contents);
	else
		begin(osc, number, wt_directory_modern[slot].table, wt_directory_modern[slot].format, 0);
}

bool wave_expand_lost()
{
	for (Table &table : tables)
		if (table.source == dsp_wave_expand_buf)
			table.source = nullptr;
	return false;
}

void wave_build_run()
{
	while (sai_a_block_ready != 1 && !host_frame_ready()) {
		sample_files_run();
		const uint32_t ready[OSCS] = {pairs_ready(0), pairs_ready(1)};
		const bool wanted[OSCS] = {(ready[0] & tables[0].wanted) != 0, (ready[1] & tables[1].wanted) != 0};

		if ((ready[0] | ready[1]) == 0)
			return;
		const int osc = wanted[0] != wanted[1] ? wanted[1] : __builtin_popcount(ready[1]) > __builtin_popcount(ready[0]);

		build_next(osc, ready[osc]);
	}
}

void wavetable_chosen_by(unsigned part)
{
	choosing = part;
}

bool wave_start_waits(unsigned part)
{
	for (int osc = 0; osc < OSCS; osc++) {
		const uint32_t start = 1u << start_pair(part, osc);

		if (pairs_ready(osc) & start) {
			tables[osc].wanted |= start;
			return true;
		}
	}
	return false;
}

bool wave_build_reads(unsigned osc, unsigned part)
{
	return tables[osc].part != part && tables[osc].format == FORMAT_USER && pairs_ready(osc) != 0;
}

void wavetables_outdated(uint16_t mark)
{
	for (Table &table : tables)
		if (table.contents != 0)
			table.contents |= mark;
}

void wave_pairs_take(unsigned slot)
{
	const int osc = slot / SLOTS_OF_OSC, half = slot % SLOTS_OF_OSC;
	const uint32_t pairs = SLOT_PAIRS << half * PAIRS_OF_SLOT;
	Table &table = tables[osc];

	notes_make_room(osc, pairs, half == 0 ? 0 : PAIRS - 1);
	const uint32_t kept = pairs_kept(osc) & ~pairs;

	table.there &= ~(pairs | kept);
	table.todo = (table.todo | kept) & ~pairs;
}

void own_waves_end(unsigned voice)
{
	for (uint8_t &voices : own_waves)
		voices &= ~(1 << voice);
}

void wave_tables_lost()
{
	for (Table &table : tables)
		table.there = table.todo = 0;
	transitions_lost();
}

bool wave_there(unsigned osc, unsigned wave)
{
	return tables[osc].there & ~tables[osc].todo & 1u << wave / 2;
}

bool waves_aim(int voice)
{
	const VoiceState &v = voice_state[voice];
	MDualOsc &o = mdual_osc_voice[voice];

	if (v.render_path == MDualOsc::ENGINE_MODERN)
		return modern_position(0, voice, o.wave_pos_1) & modern_position(1, voice, o.wave_pos_2);
	if (v.render_path == MDualOsc::ENGINE_CLASSIC)
		return classic_wave(0, v.part, o.pending_wave_1) && (plays_transition(v.part) || classic_wave(1, v.part, o.pending_wave_2));
	return true;
}
