/* What src/ uses of firmware 1.11. */
#pragma once
#include <stdint.h>
#include "label.h"
static const int HOST_FRAME_SIZE = 4;

// 256 four-byte frames, then the head and tail indices.
static const int HOST_MSG_RING_HEAD = 1024;

static const int HOST_MSG_RING_TAIL = 1025;
extern uint8_t host_msg_dma_buf[HOST_FRAME_SIZE];
extern uint32_t host_msg_word;
extern uint8_t host_msg_ring[1026];
extern const char dbg_msg_overrun[];
void host_link_receive_start() LABEL(host_link_receive_start);
