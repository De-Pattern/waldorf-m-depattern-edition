/* The code of 1.11 that runs once for each voice in each block, 10 KB of envelopes, LFOs and modulation, runs from the ITCM RAM. From
   the flash it pushed the rest out of the instruction cache, and the processor waited for a third of the time. */
#include <string.h>
#include "moved_code.h"

/* A range of the flash, and the first bytes of a function with the place where it runs: the flash has a jump there (tools/make_patch.py,
   which also makes moved_code). */
struct Range { const char *from; uint32_t bytes; };
struct Entry { const char *bytes; uint32_t place; };
extern "C" const Range moved_ranges[];
extern "C" const Entry moved_entries[], moved_end[];
extern "C" char moved_code[];

enum { ENTRY_BYTES = 8 };

static uint16_t *in_itcm(uint32_t address)
{
	uint32_t at = 0;

	for (const Range *r = moved_ranges; static_cast<const void *>(r) != moved_entries; at += r++->bytes)
		if (address - reinterpret_cast<uint32_t>(r->from) < r->bytes)
			return reinterpret_cast<uint16_t *>(moved_code + at + (address - reinterpret_cast<uint32_t>(r->from)));
	return nullptr;
}

/* Sends the branch of 1.11 at an address (BL or B.W) to another place within 16 MB. */
static void send(uint32_t address, uint32_t to)
{
	uint16_t *at = in_itcm(address);
	const uint32_t way = (to & ~1u) - (reinterpret_cast<uint32_t>(at) + 4), sign = way >> 31;

	at[0] = 0xf000 | sign << 10 | (way >> 12 & 0x3ff);
	at[1] = (at[1] & 0xd000) | ((way >> 23 & 1) ^ sign ^ 1) << 13 | ((way >> 22 & 1) ^ sign ^ 1) << 11 | (way >> 1 & 0x7ff);
}

void moved_code_init()
{
	char *to = moved_code;

	for (const Range *r = moved_ranges; static_cast<const void *>(r) != moved_entries; to += r++->bytes)
		memcpy(to, r->from, r->bytes);
	for (const Entry *e = moved_entries; e != moved_end; e++)
		memcpy(reinterpret_cast<void *>(e->place & ~1u), e->bytes, ENTRY_BYTES);
	/* The branches that leave a range. */
	send(0x0800838c, reinterpret_cast<uint32_t>(veneer_0800838c));
	send(0x08008ea4, reinterpret_cast<uint32_t>(veneer_08008ea4));
	send(0x0800972a, reinterpret_cast<uint32_t>(veneer_0800972a));
	send(0x080088b2, reinterpret_cast<uint32_t>(in_itcm(0x0800d52c)));
	send(0x08008ba6, reinterpret_cast<uint32_t>(in_itcm(0x0800d52c)));
	send(0x08008924, reinterpret_cast<uint32_t>(in_itcm(0x0800d264)));
	send(0x08008c18, reinterpret_cast<uint32_t>(in_itcm(0x0800d264)));
}
