/* To open a file littlefs reads the directory from its start, with a sum over all of it. 1.11 called two functions for each
   byte of it, for each byte of a name and for each one it checked after a write: 4.5 ms to open a file. Here they take
   what is in the cache at once. */
#include "directory.h"
#include "file_change.h"
#include "storage.h"

enum {
	PAGE_BYTES = 256,	/* the cache has one page of the flash */
	TAG_SIZE = 0x3FF,	/* the size in a tag */
	DELETED = 0x3FF,	/* in place of the size, when the entry has no data */
	EQUAL = 0, LESS = 1, GREATER = 2,
};

extern "C" uint32_t lfs_crc(uint32_t sum, const void *bytes, size_t size);

/* The bytes at that place, at most SIZE of them, which becomes how many there are up to the end of the page. */
static const uint8_t *cached(lfs_cache_t &cache, lfs_block_t block, lfs_off_t at, lfs_size_t &size)
{
	const lfs_off_t offset = at % PAGE_BYTES;

	if (cache.block != block || cache.off != at - offset) {
		cache.block = block;
		cache.off = at - offset;
		cache.size = PAGE_BYTES;
		lfs_qspi_read(&lfs_main.config, block, cache.off, cache.buffer, PAGE_BYTES);
	}
	if (size > PAGE_BYTES - offset)
		size = PAGE_BYTES - offset;
	return cache.buffer + offset;
}

int directory_sum(lfs_block_t block, lfs_off_t at, uint32_t tag, uint32_t *sum)
{
	const lfs_size_t size_of_tag = tag & TAG_SIZE;

	at += sizeof tag;
	for (lfs_size_t left = size_of_tag == DELETED ? 0 : size_of_tag; left != 0;) {
		lfs_size_t size = left;
		const uint8_t *bytes = cached(lfs_main.lfs.rcache, block, at, size);

		*sum = lfs_crc(*sum, bytes, size);
		at += size;
		left -= size;
	}
	return 1;
}

int lfs_bd_cmp(lfs_t *, lfs_cache_t *cache, lfs_size_t, lfs_block_t block, lfs_off_t at, const void *bytes, lfs_size_t size)
{
	const uint8_t *wanted = static_cast<const uint8_t *>(bytes);

	while (size != 0) {
		lfs_size_t part = size;
		const uint8_t *is = cached(*cache, block, at, part);

		for (unsigned i = 0; i < part; i++)
			if (is[i] != wanted[i])
				return is[i] < wanted[i] ? LESS : GREATER;
		at += part;
		wanted += part;
		size -= part;
	}
	return EQUAL;
}
