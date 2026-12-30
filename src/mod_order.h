/* The order in which a dial goes through the controls of the modulations: MAX, which lets the whole modulation through, comes
   right after Off. The numbers in the sounds are those of 1.11. */
#pragma once

enum { MOD_SOURCE_MAX = 30 };

/* The value of a parameter so many detents on. */
int mod_step(int param, int value, int step);
