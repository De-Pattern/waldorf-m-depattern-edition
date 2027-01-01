/* A meter of the load. */
#pragma once

/* Before app_main. */
void load_meter_on();
/* A block of 128 frames begins; 16 of its frames are done. */
void load_block_begin();
void load_mark();
/* What the host gets for its question: the mean and the longest block since the last time, in percent of the time that there
   is, and how many were too long. */
void load_print();
