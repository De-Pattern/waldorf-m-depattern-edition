/* Code of 1.11 in the ITCM RAM (moved_code.cpp). */
#pragma once
#include <stdint.h>

/* Copies it there. Before app_main: from then on the flash only has jumps to it. */
void moved_code_init();

/* The veneers of the hooks in it; itcm.txt has them, for a branch does not reach the flash. */
extern "C" void veneer_0800838c(), veneer_08008ea4(), veneer_0800972a();
