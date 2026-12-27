/* littlefs reads a directory a page at a time. */
#pragma once
#include "label.h"
#include "lfs.h"

#ifdef __cplusplus
extern "C" {
#endif
/* Goes on with the sum of a directory over what follows the tag at that place. Not 0: done. */
int directory_sum(lfs_block_t block, lfs_off_t at, uint32_t tag, uint32_t *sum);
/* 0: these bytes are at that place of the flash. 1: the first other one is less there, 2: it is greater. */
int lfs_bd_cmp(lfs_t *lfs, lfs_cache_t *cache, lfs_size_t hint, lfs_block_t block, lfs_off_t at, const void *bytes,
	       lfs_size_t size);
#ifdef __cplusplus
}
#endif
