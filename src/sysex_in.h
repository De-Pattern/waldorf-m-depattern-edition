/* The SysEx messages that differ from 1.11, or that 1.11 does not have. */
#pragma once
#include "feature.h"
#include "part_record.h"

/* Messages are {u16 length, bytes from F0}. A dump for a slot that changes nothing of what plays. */
bool sysex_only_stores(const uint8_t *message);
/* Sees every SysEx message before sysex_dispatch. True when it is dealt with. */
bool sysex_message(uint8_t *ui_context, const uint8_t *message) LABEL(sysex_message);
