/* A sum over words: a changed word changes it. */
#pragma once
#include <stdint.h>

static const uint32_t HASH_START = 0x811c9dc5;

static inline uint32_t hash_word(uint32_t hash, uint32_t word)
{
	const uint32_t prime = 0x9e3779b1;

	return (word ^ (hash >> 17 | hash << 15)) * prime;
}
